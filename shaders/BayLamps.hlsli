// The lamps of the port on the land and the plants around it: the third channel of the map of the plants
// (GreatBay::lamplight), coded like the light field of the port (PortNight.h). Include after quench/Surface.hlsli, once in a shader:
// without a guard, because each surface of the ray hits needs its own copy.

// How much the lamps count beside the daylight (PortNight::dusk): all of it by night, next to nothing from sunset on. The engine
// says whether the moon is up. Under clouds the picture is exposed longer, and the lamps give way by as much (PortNight::eye).
float bayDusk() {
    const float dusk = quenchFrame.sunGlow.w > .5 ? 1. : saturate(exp(-.8 * (degrees(quenchFrame.sunDir.y) + 6.)));
    return dusk * min(1., 1.24 / quenchFrame.options.x);
}
bool bayDark() { return bayDusk() > .001; }

// What a white surface sends back of it: PortNight::brightest at a code of one. The map has no room for colours, so this is the mean of
// sodium and white.
float3 bayLamplight(float code) { return 15. * bayDusk() * code * code * code * float3(1.31, .94, .72); }
