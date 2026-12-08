#pragma once

class WiFiManager;

namespace services::portal_params {

/**
 * The setup portal's custom fields (location, units, runway overlay): attaches
 * them to WiFiManager, prefills them from the saved settings, and persists
 * them on portal save (screens on the default location follow immediately).
 */

/** Add the custom fields + save callback to the portal. Call once. */
void attach(WiFiManager& wm);

/** Re-prefill field values from the current saved settings. */
void refreshValues();

}  // namespace services::portal_params
