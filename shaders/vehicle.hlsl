// Cars, lorries and machines of the built places: lacquer with its flakes, glass over a cabin, lamps, tyres and what the road
// throws at them. Kinds in Port::finish. Everything lies in the frame of the model, so it stays where it is when she drives.
//
// params[0], [1] and [2]: as in PortFinish.hlsli and PortNight.hlsli. InstanceDesc::custom as for the other parts of a place.
#define QUENCH_SURFACE_LOCAL
#define QUENCH_SURFACE_ENVIRONMENT vehicleSurroundings
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
#include "SurfaceRelief.hlsli"
#include "PortFinish.hlsli"
#include "BayLamps.hlsli"
#include "PortNight.hlsli"
#include "VehicleFinish.hlsli"

QuenchSurface vehicleSurface(QuenchSurfaceInput i) {
    QuenchSurface s = vehicleFinish(i, quenchMaterial.params[0].x);
    quenchApplyRain(s, i);
#if !defined(QUENCH_ENTRY_surface_gbuffer_fs)
    portNight(s, i);
#endif
    return s;
}
#endif
#define QUENCH_SURFACE_NO_RAIN
#define QUENCH_SURFACE vehicleSurface
#include "quench/SurfaceEntries.hlsli"
