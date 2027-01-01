#ifndef CRUISER_BAY_LAMPS_HLSLI
#define CRUISER_BAY_LAMPS_HLSLI
// The lamps of the port on the land and the plants around it: the third channel of the map of the plants
// (GreatBay::lamplight), coded like the light field of the port (PortNight.h). It is empty by day, when a shader that has
// no other use for the map does not look at it. Include after quench/Surface.hlsli.

bool bayDark() { return quenchFrame.sunColor.g < 0.4 || quenchFrame.sunDir.y < 0.16; }

// What a surface sends back of it, before its colour: 400 lx at a code of one, by PortNight::gain. The map has no room for
// colours, so this is the mean of sodium and white.
float3 bayLamplight(float code) { return (400.0 * 0.12 / 3.14159265) * code * code * code * float3(1.31, 0.94, 0.72); }
#endif
