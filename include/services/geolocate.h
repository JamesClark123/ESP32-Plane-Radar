#pragma once

#include <cstddef>

namespace services::geo {

/** The device's approximate location, by IP. `city` may be empty. */
struct GeoResult {
  double lat;
  double lon;
  char city[20];
};

enum class LookupStatus {
  kIdle,
  /** Lookup running; keep polling. */
  kPending,
  /** Finished; pollLookup() filled the result (reported once). */
  kDone,
  /** Finished without a location (network, HTTP, or bad response). */
  kFailed,
};

/**
 * Start an IP geolocation lookup (ip-api.com) on a background task; never
 * blocks the caller. Joins a lookup that is still running instead of starting
 * a second. False only if the task couldn't be created.
 */
bool startLookup();

/** Lookup progress; kDone/kFailed are reported once, then it's kIdle again. */
LookupStatus pollLookup(GeoResult* out);

/**
 * Stop waiting (e.g. the UI's deadline passed or the user backed out). A
 * lookup still running finishes in the background and its answer is dropped.
 */
void abandonLookup();

}  // namespace services::geo
