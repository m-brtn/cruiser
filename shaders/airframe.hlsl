// The outside of the Cay 172 with the water on it (BoatWater.hlsli, CayWet.hlsli). MaterialDesc::params[1].x: what water does
// on the finish, y: 1 where the same finish is used in the cabin too. params[2]: as in sprayReach.
#define QUENCH_SOLID_SURFACE 1
#define QUENCH_SURFACE_LOCAL
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
#include "BoatWater.hlsli"
#include "CayWet.hlsli"

QuenchSurface airframe(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
#if !QUENCH_SURFACE_HIT
    const CayWet wet = cayWet(i.custom);
    // Her model looks along +z. The water knows the frame of a boat: starboard +x, the bow to -z.
    const float3 turn = float3(-1,1,-1);
    i.local *= turn;
    i.localNormal *= turn;
    i.axes = float3x3(-i.axes[0],i.axes[1],-i.axes[2]);
    const float kind = quenchMaterial.params[1].x;
    const float3 p = i.local;
    // The steel, the rubber and the enamel of her cabin.
    const bool within = quenchMaterial.params[1].y > 0.5 && abs(p.x) < 0.515 && p.y > 1.02 && p.y < 2.37 && p.z > -1.22 && p.z < 1.45;
    rainAloft = wet.aloft ? 1.0 : 0.0;
    float soaked = within ? 0.0 : wet.soaked;
    // What faces aft or down gets little of the rain that she flies into.
    if (wet.aloft) soaked *= lerp(0.35,1.0,saturate(0.55+0.45*i.localNormal.y-0.55*i.localNormal.z));
    const float2 state = float2(2.0*(1.0+round(255.0*soaked))+(within ? 0.0 : 0.999*wet.spray),wet.clock);
    if (kind == WATER_PANE) {
        // Here the drops of WetGlass.h lie. The call keeps the rain of the ground off the pane.
        if (wet.live) boatWater(s,i,kind,quenchMaterial.params[2],float2(2.0,0.0));
        else glassWater(s,i,quenchMaterial.params[2],float4(0.0,state,0.0));
    } else {
        boatAir = wet.aloft ? 45.0 : 2.0;
        boatWater(s,i,kind,quenchMaterial.params[2],state);
    }
#endif
    return s;
}
#endif

#define QUENCH_SURFACE airframe
#include "SolidEntries.hlsli"
