#include "services/wifi_portal_params.h"

#include <WiFiManager.h>

#include <cstdio>

#include "screens/screen_store.h"
#include "services/fetch_scheduler.h"
#include "services/radar_location.h"
#include "ui/radar_range.h"

namespace services::portal_params {

namespace {

constexpr int kCoordParamLen = 20;
constexpr char kCoordInputAttrs[] = " type=\"number\" step=\"0.000001\"";

WiFiManagerParameter s_param_lat("radar_lat", "Latitude (deg)", "0",
                                 kCoordParamLen, kCoordInputAttrs);
WiFiManagerParameter s_param_lon("radar_lon", "Longitude (deg)", "0",
                                 kCoordParamLen, kCoordInputAttrs);

char s_miles_checkbox_attrs[32] = "type=\"checkbox\"";
WiFiManagerParameter s_param_miles("use_miles", "Display distances in miles",
                                   "T", 2, s_miles_checkbox_attrs,
                                   WFM_LABEL_AFTER);

char s_runways_checkbox_attrs[32] = "type=\"checkbox\"";
WiFiManagerParameter s_param_runways("show_runways", "Show airport runways",
                                     "T", 2, s_runways_checkbox_attrs,
                                     WFM_LABEL_AFTER);

void onPortalParamsSaved() {
  if (services::location::saveFromStrings(s_param_lat.getValue(),
                                          s_param_lon.getValue())) {
    // Screens still watching the portal default follow it immediately.
    screens::refreshDefaultLocations();
    services::fetch::planAreas();
  } else {
    Serial.println("Invalid lat/lon in portal — keeping previous location");
  }
  ui::radar::saveMilesFromPortal(s_param_miles.getValue());
  ui::radar::saveRunwaysFromPortal(s_param_runways.getValue());

  refreshValues();
}

}  // namespace

void refreshValues() {
  char lat_buf[kCoordParamLen + 1];
  char lon_buf[kCoordParamLen + 1];
  snprintf(lat_buf, sizeof(lat_buf), "%.6f", services::location::lat());
  snprintf(lon_buf, sizeof(lon_buf), "%.6f", services::location::lon());
  s_param_lat.setValue(lat_buf, kCoordParamLen);
  s_param_lon.setValue(lon_buf, kCoordParamLen);
  snprintf(s_miles_checkbox_attrs, sizeof(s_miles_checkbox_attrs),
           "type=\"checkbox\"%s", ui::radar::useMiles() ? " checked" : "");
  s_param_miles.setValue("T", 2);
  snprintf(s_runways_checkbox_attrs, sizeof(s_runways_checkbox_attrs),
           "type=\"checkbox\"%s", ui::radar::showRunways() ? " checked" : "");
  s_param_runways.setValue("T", 2);
}

void attach(WiFiManager& wm) {
  refreshValues();
  wm.addParameter(&s_param_lat);
  wm.addParameter(&s_param_lon);
  wm.addParameter(&s_param_miles);
  wm.addParameter(&s_param_runways);
  wm.setSaveParamsCallback(onPortalParamsSaved);
}

}  // namespace services::portal_params
