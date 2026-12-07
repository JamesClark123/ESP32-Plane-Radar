#pragma once

#include <cstddef>
#include <cstdint>

#include "services/adsb_client.h"

namespace services::adsb {

/**
 * Publish freshly parsed aircraft atomically into the buffer of the area with
 * `generation`, whichever slot remapAreas() has since moved it to. Dropped
 * (returns false) when that area left the plan while the request was in
 * flight. Used by fetchArea().
 */
bool publishArea(uint32_t generation, const Aircraft* src, size_t count);

}  // namespace services::adsb
