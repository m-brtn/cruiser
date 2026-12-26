// The finishes of a boat that need no more than the engine's standard surface, with the water that lies on them
// (BoatWater.hlsli). MaterialDesc::params[1].x: what water does on the finish, params[2]: the boat, as in sprayReach.
// InstanceDesc::custom: y how wet the spray has left her, z the clock of the drops.
#define QUENCH_SOLID_SURFACE 1
#define QUENCH_SURFACE_LOCAL
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
#include "BoatWater.hlsli"

QuenchSurface hull(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
    if (quenchMaterial.params[1].x == WATER_PANE) glassWater(s,i,quenchMaterial.params[2],i.custom.yz);
    else boatWater(s,i,quenchMaterial.params[1].x,quenchMaterial.params[2],i.custom.yz);
    return s;
}
#endif

#define QUENCH_SURFACE hull
#include "quench/SurfaceEntries.hlsli"
