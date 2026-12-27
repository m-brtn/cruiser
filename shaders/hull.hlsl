// The finishes of a boat that need no more than the engine's standard surface, with the water that lies on them
// (BoatWater.hlsli). MaterialDesc::params[1].x: what water does on the finish, params[2]: the boat, as in sprayReach.
// InstanceDesc::custom: y how wet the spray has left her, z the clock of the drops.
#define QUENCH_SOLID_SURFACE 1
#define QUENCH_SURFACE_LOCAL
#define QUENCH_SURFACE_SUN_FILTER hullSun
#define QUENCH_SURFACE_TRACED_SUN hullRays
#define QUENCH_SURFACE_ENVIRONMENT hullEnvironment
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
#include "BoatWater.hlsli"
#include "WorkshopLight.hlsli"

float hullSun(QuenchSurfaceInput i,float outside) {
    return onStands(i.world) ? outside*roomSun(roomPoint(i.world,assembly),assembly) : outside;
}

float3 hullRays(QuenchSurfaceInput i,float3 outside) {
    return outside*hullSun(i,1.);
}

float4 hullEnvironment(QuenchSurfaceInput i,QuenchSurface s,float3 R,float roughness,
                       float3 sun,inout float3 ambient) {
    [branch] if (!onStands(i.world)) return 0.;
    return workshopLight(roomPoint(i.world,assembly),assembly,s.normal,R,roughness,sun,ambient);
}

QuenchSurface hull(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
    if (quenchMaterial.params[1].x == WATER_PANE) glassWater(s,i,quenchMaterial.params[2],i.custom.yz);
    else boatWater(s,i,quenchMaterial.params[1].x,quenchMaterial.params[2],i.custom.yz);
    return s;
}
#endif

#define QUENCH_SURFACE hull
#include "quench/SurfaceEntries.hlsli"
