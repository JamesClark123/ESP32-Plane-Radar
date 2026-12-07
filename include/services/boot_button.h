#pragma once

/**
 * BOOT button handling (active LOW, interrupt + polled long-press):
 * - short tap: latched until consumed (survives blocking HTTP/display work)
 * - 3 s hold: WiFi credential reset + reboot (wifiResetCredentialsAndReboot)
 */

/** GPIO + interrupt setup; call once early in setup(). Safe to call again. */
void bootButtonInit();

/** True while the button is physically held down. */
bool bootButtonIsDown();

/** Latched short tap; true once per tap. */
bool bootButtonConsumeTap();

/** Call each loop iteration; triggers WiFi reset on long hold. */
void bootButtonPollLongPress();
