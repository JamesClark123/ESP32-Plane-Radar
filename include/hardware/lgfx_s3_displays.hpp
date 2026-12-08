#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "config.h"

/**
 * Three-display setup for the ESP32-S3 build (JAM-5 ERD):
 * - 2× GC9A01 1.28" round 240×240
 * - 1× ST7796S 3.5" 480×320 (landscape) with FT6336U capacitive touch (I²C)
 *
 * All panels share one SPI bus (SCLK/MOSI/DC) and one RST line; each panel has
 * its own CS. The shared RST means `pin_rst` stays -1 here — displayInit()
 * pulses the line once, then initializes every panel (ERD: "init all panels
 * after a single reset"). Touch runs on its own I²C pins, so it never contends
 * with the SPI bus.
 */

namespace hw_s3 {

inline void configureSharedSpiBus(lgfx::Bus_SPI& bus) {
  auto cfg = bus.config();
  cfg.spi_host = SPI2_HOST;
  cfg.freq_write = config::kDisplaySpiWriteHz;
  cfg.pin_sclk = static_cast<int>(config::kDisplayPinSclk);
  cfg.pin_mosi = static_cast<int>(config::kDisplayPinMosi);
  cfg.pin_miso = -1;
  cfg.pin_dc = static_cast<int>(config::kDisplayPinDc);
  bus.config(cfg);
}

}  // namespace hw_s3

/** One GC9A01 round display on the shared bus; CS selects the unit. */
class LGFXRound : public lgfx::LGFX_Device {
  lgfx::Bus_SPI _bus;
  lgfx::Panel_GC9A01 _panel;

public:
  explicit LGFXRound(gpio_num_t pin_cs) {
    hw_s3::configureSharedSpiBus(_bus);
    _panel.setBus(&_bus);
    {
      auto cfg = _panel.config();
      cfg.pin_cs = static_cast<int>(pin_cs);
      cfg.pin_rst = -1;  // shared RST, pulsed once in displayInit()
      cfg.invert = config::kDisplayInvert;
      cfg.rgb_order = config::kDisplayRgbOrder;
      cfg.bus_shared = true;
      _panel.config(cfg);
    }
    setPanel(&_panel);
  }
};

/** The ST7796S large display (native portrait 320×480) + FT6336U touch. */
class LGFXLarge : public lgfx::LGFX_Device {
  lgfx::Bus_SPI _bus;
  lgfx::Panel_ST7796 _panel;
  lgfx::Touch_FT5x06 _touch;  // FT6336U-compatible

public:
  LGFXLarge() {
    hw_s3::configureSharedSpiBus(_bus);
    _panel.setBus(&_bus);
    {
      auto cfg = _panel.config();
      cfg.pin_cs = static_cast<int>(config::kDisplayPinCsLarge);
      cfg.pin_rst = -1;  // shared RST, pulsed once in displayInit()
      cfg.panel_width = config::kLargeDisplayHeight;   // native portrait: 320
      cfg.panel_height = config::kLargeDisplayWidth;   // native portrait: 480
      cfg.memory_width = config::kLargeDisplayHeight;
      cfg.memory_height = config::kLargeDisplayWidth;
      cfg.invert = config::kLargeDisplayInvert;
      cfg.rgb_order = config::kLargeDisplayRgbOrder;
      cfg.bus_shared = true;
      _panel.config(cfg);
    }
    {
      auto cfg = _touch.config();
      cfg.i2c_port = 0;
      cfg.i2c_addr = 0x38;  // FT6336U
      cfg.pin_sda = static_cast<int>(config::kTouchPinSda);
      cfg.pin_scl = static_cast<int>(config::kTouchPinScl);
      cfg.pin_int = static_cast<int>(config::kTouchPinInt);
      cfg.freq = 400000;
      cfg.x_min = 0;
      cfg.x_max = config::kLargeDisplayHeight - 1;  // native portrait axes
      cfg.y_min = 0;
      cfg.y_max = config::kLargeDisplayWidth - 1;
      cfg.bus_shared = false;  // touch is on I²C, not the display SPI bus
      _touch.config(cfg);
      _panel.setTouch(&_touch);
    }
    setPanel(&_panel);
  }
};
