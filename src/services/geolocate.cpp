/**
 * IP geolocation via ip-api.com, run on a one-shot background task.
 * - startLookup() spawns the task (or joins one still running);
 *   pollLookup() hands the result to the UI once, so the render loop, BOOT
 *   button and Wi-Fi portal keep running during the 1-6 s lookup.
 * - The response is untrusted (plain HTTP): it is read into a fixed 512-byte
 *   buffer, parsed with a field filter, and range/charset checked.
 */
#include "services/geolocate.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>

#include <ArduinoJson.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <cstring>

namespace services::geo {

namespace {

/**
 * Keyless free endpoint. Its free tier is HTTP-only (an on-path attacker can
 * rewrite the answer; the impact is only where a radar points), licensed for
 * non-commercial use, and limited to 45 requests/min.
 */
constexpr char kGeoUrl[] =
    "http://ip-api.com/json/?fields=status,lat,lon,city";
constexpr unsigned long kTimeoutMs = 3000;
/** The real answer is ~70 bytes; anything near this is not ip-api. */
constexpr size_t kMaxBodyBytes = 512;
constexpr uint32_t kTaskStackBytes = 8192;

portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
bool s_task_running = false;
/** Someone is still waiting for the running lookup's answer. */
bool s_wanted = false;
LookupStatus s_status = LookupStatus::kIdle;
GeoResult s_result = {};

/**
 * Read the body into `out` (NUL-terminated), refusing anything that doesn't
 * fit: by the declared length up front, or (no length; HTTP/1.0 reads to the
 * close) by filling the buffer.
 */
bool readBoundedBody(HTTPClient& http, char* out, size_t out_len) {
  const int size = http.getSize();
  if (size == 0 || size >= static_cast<int>(out_len)) {
    Serial.printf("geo: failed (body size %d)\n", size);
    return false;
  }
  // HTTPClient already applied kTimeoutMs to the socket (setTimeout).
  WiFiClient& stream = http.getStream();
  const size_t want = size > 0 ? static_cast<size_t>(size) : out_len - 1;
  const size_t got = stream.readBytes(out, want);
  out[got] = '\0';
  if (size > 0) {
    return got == static_cast<size_t>(size);
  }
  return got > 0 && got < out_len - 1;
}

bool fetchBody(char* out, size_t out_len) {
  WiFiClient client;
  HTTPClient http;
  http.setConnectTimeout(kTimeoutMs);
  http.setTimeout(kTimeoutMs);
  http.useHTTP10(true);  // no chunked framing in the raw stream
  if (!http.begin(client, kGeoUrl)) {
    Serial.println("geo: failed (http.begin)");
    return false;
  }
  const int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("geo: failed (HTTP %d)\n", code);
    http.end();
    return false;
  }
  const bool ok = readBoundedBody(http, out, out_len);
  http.end();
  return ok;
}

/** Copy the city, keeping printable ASCII only (all the UI font has). */
void copyCity(const char* src, char* out, size_t out_len) {
  size_t n = 0;
  for (; *src != '\0' && n + 1 < out_len; ++src) {
    if (*src >= 0x20 && *src < 0x7f) {
      out[n++] = *src;
    }
  }
  out[n] = '\0';
}

bool inRange(double lat, double lon) {
  return lat >= -90.0 && lat <= 90.0 && lon >= -180.0 && lon <= 180.0;
}

bool parseResult(const char* body, GeoResult* out) {
  JsonDocument filter;
  for (const char* key : {"status", "lat", "lon", "city"}) {
    filter[key] = true;
  }
  JsonDocument doc;
  const DeserializationError err = deserializeJson(
      doc, body, DeserializationOption::Filter(filter),
      DeserializationOption::NestingLimit(2));
  if (err) {
    Serial.printf("geo: failed (JSON: %s)\n", err.c_str());
    return false;
  }
  const char* status = doc["status"] | "";
  if (strcmp(status, "success") != 0 || !doc["lat"].is<double>() ||
      !doc["lon"].is<double>()) {
    Serial.println("geo: failed (status)");
    return false;
  }
  out->lat = doc["lat"].as<double>();
  out->lon = doc["lon"].as<double>();
  if (!inRange(out->lat, out->lon)) {
    Serial.println("geo: failed (range)");
    return false;
  }
  copyCity(doc["city"] | "", out->city, sizeof(out->city));
  return true;
}

bool lookupNow(GeoResult* out) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("geo: failed (no WiFi)");
    return false;
  }
  char body[kMaxBodyBytes];
  if (!fetchBody(body, sizeof(body)) || !parseResult(body, out)) {
    return false;
  }
  Serial.printf("geo: lat=%.4f lon=%.4f city=%s\n", out->lat, out->lon,
                out->city);
  return true;
}

/** Publish the answer, unless the UI gave up on it meanwhile. */
void finishLookup(bool ok, const GeoResult& result) {
  portENTER_CRITICAL(&s_lock);
  if (s_wanted) {
    s_status = ok ? LookupStatus::kDone : LookupStatus::kFailed;
    s_result = result;
  }
  s_wanted = false;
  s_task_running = false;
  portEXIT_CRITICAL(&s_lock);
}

void lookupTask(void*) {
  GeoResult result = {};
  const bool ok = lookupNow(&result);
  finishLookup(ok, result);
  vTaskDelete(nullptr);
}

}  // namespace

bool startLookup() {
  portENTER_CRITICAL(&s_lock);
  const bool spawn = !s_task_running;
  s_wanted = true;
  s_status = LookupStatus::kPending;
  s_task_running = true;
  portEXIT_CRITICAL(&s_lock);
  if (!spawn) {
    return true;  // a lookup is already under way; wait for its answer
  }
  if (xTaskCreate(lookupTask, "geo", kTaskStackBytes, nullptr, 1, nullptr) ==
      pdPASS) {
    return true;
  }
  Serial.println("geo: failed (task)");
  portENTER_CRITICAL(&s_lock);
  s_task_running = false;
  s_wanted = false;
  s_status = LookupStatus::kIdle;
  portEXIT_CRITICAL(&s_lock);
  return false;
}

LookupStatus pollLookup(GeoResult* out) {
  portENTER_CRITICAL(&s_lock);
  const LookupStatus status = s_status;
  if (status == LookupStatus::kDone || status == LookupStatus::kFailed) {
    *out = s_result;
    s_status = LookupStatus::kIdle;
  }
  portEXIT_CRITICAL(&s_lock);
  return status;
}

void abandonLookup() {
  portENTER_CRITICAL(&s_lock);
  s_wanted = false;
  s_status = LookupStatus::kIdle;
  portEXIT_CRITICAL(&s_lock);
}

}  // namespace services::geo
