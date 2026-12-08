#pragma once

#include <driver/gpio.h>

/**
 * ESP32-S3 N16R8 (DevKitC-1 layout) pin map per the JAM-5 ERD.
 * All displays share one SPI bus (SCLK/MOSI/DC, manually-managed RST);
 * each display has its own CS. Touch (FT6336U) is on I²C.
 * Reserved: GPIO 33–37 (octal PSRAM: SPIIO4–7 + DQS — never wire to them),
 * 19/20 (USB), 43/44 (UART0); strapping pins 0/3/45/46 are avoided for
 * peripherals (GPIO 0 stays the BOOT button, input-only after boot).
 */
namespace config {

// --- BOOT button (DevKitC BOOT switch, active LOW) ---
constexpr gpio_num_t kBootPin = GPIO_NUM_0;

// --- Shared SPI bus for all three displays ---
constexpr gpio_num_t kDisplayPinSclk = GPIO_NUM_12;
constexpr gpio_num_t kDisplayPinMosi = GPIO_NUM_11;
constexpr gpio_num_t kDisplayPinDc = GPIO_NUM_9;
/** One RST line wired to every display; pulsed once at boot (see displayInit). */
constexpr gpio_num_t kDisplayPinRst = GPIO_NUM_10;

// --- Per-display chip selects ---
constexpr gpio_num_t kDisplayPinCsRound1 = GPIO_NUM_4;
constexpr gpio_num_t kDisplayPinCsRound2 = GPIO_NUM_5;
constexpr gpio_num_t kDisplayPinCsLarge = GPIO_NUM_6;

// --- Large display backlight (PWM-capable; driven full on) ---
constexpr gpio_num_t kDisplayPinLargeBacklight = GPIO_NUM_16;

// --- FT6336U capacitive touch (I²C) on the large display ---
constexpr gpio_num_t kTouchPinSda = GPIO_NUM_7;
constexpr gpio_num_t kTouchPinScl = GPIO_NUM_8;
constexpr gpio_num_t kTouchPinInt = GPIO_NUM_15;
constexpr gpio_num_t kTouchPinRst = GPIO_NUM_17;

}  // namespace config
