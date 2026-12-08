#pragma once

namespace ui::radar {

/**
 * Flat-earth projection and clipping for the active render context: 1° ≈ 111 km,
 * north = screen up, scaled so ctx().outer_km lands on the outer grid ring.
 * Shared by the aircraft layer and the runway overlay.
 */

/** East/north offset (km) of lat/lon from the context center, plus distance. */
void offsetKmFromCenter(float lat, float lon, float* dx_km, float* dy_km,
                        float* dist_km);

/** Project lat/lon to panel pixels for the active context. */
void latLonToScreen(float lat, float lon, int* out_x, int* out_y);

int distSqFromCenter(int x, int y);

/** Max distance (km) at which an aircraft symbol still fits inside the ring. */
float innerRingMaxKm();

bool isInsideOuterRingKm(float dist_km);

/** Walk (x1,y1) back toward (x0,y0) until it is inside the outer ring. */
void clipPointToOuterRing(int x0, int y0, int* x1, int* y1);

/** Project a point radially onto the outer ring when it lies outside it. */
void clipPointOntoOuterRing(int* x, int* y);

bool segmentIntersectsDisc(int x0, int y0, int x1, int y1);

/** Rim dot position for beyond-ring traffic; false when inside or at center. */
bool beyondRingEdgeDotFromLatLon(float lat, float lon, int* out_x, int* out_y);

}  // namespace ui::radar
