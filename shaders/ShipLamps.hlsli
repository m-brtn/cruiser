// The circuits of a large ship, in the order of src/sections/ShipLamps.h. One number per ship says which of them burn.
#ifndef CRUISER_SHIP_LAMPS
#define CRUISER_SHIP_LAMPS

#define SHIP_SIGNAL 7u // up to this one a lamp is there to be seen, within its sector
#define SHIP_CABIN 8u
#define SHIP_SALOON 9u
#define SHIP_BRIDGE 10u
#define SHIP_PASSAGE 11u
#define SHIP_STEP 12u
#define SHIP_STATE 18u // above the circuits the number has one bit for her state

bool shipBurns(float on, uint circuit) { return ((uint(on + .5) >> circuit) & 1u) != 0u; }
bool shipIn(float on, uint states) { return ((uint(on + .5) >> SHIP_STATE) & states) != 0u; }

// The share of its light that a lamp with a sector sends to an eye `off` degrees from the middle of it. COLREGS annex I, 9: full
// to the edge, nothing some three degrees beyond it.
float shipSector(float off, float arc) { return arc > 359. ? 1. : 1. - smoothstep(.5 * arc, .5 * arc + 3., off); }

// Degrees between two directions on the water.
float shipBearing(float2 a, float2 b) { return degrees(acos(clamp(dot(normalize(a + 1e-6), normalize(b + 1e-6)), -1., 1.))); }

#endif
