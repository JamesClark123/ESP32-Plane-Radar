// Touch UI exists only on the three-screen S3 build.
#include <sdkconfig.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3)

/**
 * Touch gestures for the large screen, sampled by a small dedicated task.
 * - The task reads the FT6336U every kSampleIntervalMs and runs the gesture
 *   state machine, so a quick tap (~50 ms) registers even while the main loop
 *   is busy pushing a frame. Touch is on its own I²C bus, so sampling never
 *   contends with the displays' SPI bus.
 * - The main loop consumes the latched tap / accumulated drag under a lock.
 * - Gestures are only accepted while the UI is pumped (setAccepting). A touch
 *   on a status/portal screen is never latched, and a finger already down when
 *   accepting starts is ignored until lifted, so no stale tap is replayed later.
 */
#include "ui/touch/touch_input.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <cstdlib>

#include "hardware/display.h"

namespace ui::touch_input {

namespace {

/** Movement beyond this many px turns a press into a drag, not a tap. */
constexpr int16_t kDragThresholdPx = 8;
/** ~80 Hz: well inside the shortest deliberate tap. */
constexpr uint32_t kSampleIntervalMs = 12;
constexpr uint32_t kTaskStackBytes = 4096;

portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
TaskHandle_t s_task = nullptr;

/** Set while the touch UI is being pumped; gestures are dropped otherwise. */
bool s_accepting = false;
bool s_down = false;
bool s_drag = false;
/** The current press began while not accepting, or was down when accepting
 *  changed: ignore it until the finger lifts. */
bool s_ignore_press = false;
int16_t s_start_x = 0;
int16_t s_start_y = 0;
int16_t s_last_y = 0;
int16_t s_drag_delta_y = 0;

bool s_tap_pending = false;
int16_t s_tap_x = 0;
int16_t s_tap_y = 0;

void onPress(int16_t x, int16_t y) {
  s_down = true;
  s_drag = false;
  s_ignore_press = !s_accepting;
  s_start_x = x;
  s_start_y = y;
  s_last_y = y;
  s_drag_delta_y = 0;
}

void onMove(int16_t x, int16_t y) {
  if (!s_drag && (std::abs(y - s_start_y) > kDragThresholdPx ||
                  std::abs(x - s_start_x) > kDragThresholdPx)) {
    s_drag = true;
  }
  if (s_drag && !s_ignore_press) {
    s_drag_delta_y = static_cast<int16_t>(s_drag_delta_y + (y - s_last_y));
  }
  s_last_y = y;
}

void onRelease() {
  if (s_down && !s_drag && !s_ignore_press) {
    s_tap_pending = true;
    s_tap_x = s_start_x;
    s_tap_y = s_start_y;
  }
  s_down = false;
  s_drag = false;
  s_ignore_press = false;
}

/** Drop the latched tap and drag, and ignore a press still in progress.
 *  Call under the lock. */
void discardGestures() {
  s_ignore_press = s_down;
  s_tap_pending = false;
  s_drag_delta_y = 0;
}

/** Feed one sample into the gesture state machine. Call under the lock. */
void applySample(bool down, int16_t x, int16_t y) {
  if (down && !s_down) {
    onPress(x, y);
  } else if (down) {
    onMove(x, y);
  } else if (s_down) {
    onRelease();
  }
}

void samplerTask(void*) {
  for (;;) {
    int16_t x = 0;
    int16_t y = 0;
    const bool down = screenTouch(&x, &y);  // I²C read, outside the lock
    portENTER_CRITICAL(&s_lock);
    applySample(down, x, y);
    portEXIT_CRITICAL(&s_lock);
    vTaskDelay(pdMS_TO_TICKS(kSampleIntervalMs));
  }
}

}  // namespace

void start() {
  if (s_task != nullptr) {
    return;
  }
  // Above the Arduino loop's priority so a busy render can't starve it; it
  // sleeps between samples. Same core as the loop (core 0 runs Wi-Fi/fetch).
  xTaskCreatePinnedToCore(samplerTask, "touch", kTaskStackBytes, nullptr, 2,
                          &s_task, 1);
}

void setAccepting(bool accepting) {
  portENTER_CRITICAL(&s_lock);
  if (accepting != s_accepting) {
    discardGestures();
    s_accepting = accepting;
  }
  portEXIT_CRITICAL(&s_lock);
}

bool consumeTap(int16_t* x, int16_t* y) {
  portENTER_CRITICAL(&s_lock);
  const bool pending = s_tap_pending;
  s_tap_pending = false;
  *x = s_tap_x;
  *y = s_tap_y;
  portEXIT_CRITICAL(&s_lock);
  return pending;
}

bool dragActive() {
  portENTER_CRITICAL(&s_lock);
  const bool drag = s_drag && !s_ignore_press;
  portEXIT_CRITICAL(&s_lock);
  return drag;
}

int16_t consumeDragDeltaY() {
  portENTER_CRITICAL(&s_lock);
  const int16_t delta = s_drag_delta_y;
  s_drag_delta_y = 0;
  portEXIT_CRITICAL(&s_lock);
  return delta;
}

bool touched() {
  portENTER_CRITICAL(&s_lock);
  const bool down = s_down && !s_ignore_press;
  portEXIT_CRITICAL(&s_lock);
  return down;
}

bool pressPoint(int16_t* start_x, int16_t* start_y, int16_t* current_y) {
  portENTER_CRITICAL(&s_lock);
  const bool down = s_down && !s_ignore_press;
  *start_x = s_start_x;
  *start_y = s_start_y;
  *current_y = s_last_y;
  portEXIT_CRITICAL(&s_lock);
  return down;
}

}  // namespace ui::touch_input

#endif  // CONFIG_IDF_TARGET_ESP32S3
