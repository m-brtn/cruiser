// The finishes of a boat that need no more than the engine's standard surface, with the water that lies on them
// (BoatWater.hlsli). MaterialDesc::params[1].x: what water does on the finish, params[2]: the boat, as in sprayReach.
// params[1].yzw: her wheelhouse (boatwater::Cabin). On a pane y asks for the dotted print.
// InstanceDesc::custom: y how wet the spray has left her, z the clock of the drops, x and w the seas over her. With z below 0,
// -1 less the clock, WetGlass.h draws the water on the panes. The frames around them get wet here all the same.
#define QUENCH_SOLID_SURFACE 1
#define QUENCH_SURFACE_LOCAL
#define QUENCH_SURFACE_SUN_FILTER hullSun
#define QUENCH_SURFACE_TRACED_SUN hullRays
#define QUENCH_SURFACE_ENVIRONMENT hullEnvironment
#include "WaveLight.hlsli"
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
#define BOAT_CABIN
#include "BoatWater.hlsli"
#include "Livery.hlsli"
#include "WorkshopLight.hlsli"

// Behind closed clouds there is no disc of the sun to mirror. The little of it that comes through them lights a matt finish,
// but on a pane and on the lacquer of a boat that seas run over it stood as a white glare.
static float hullGloss = 0.0;
float hullSun(QuenchSurfaceInput i,float outside) {
    const float mirror = quenchMaterial.params[1].x == WATER_PANE ? 1.0 : hullGloss;
    outside *= 1.0-mirror*smoothstep(0.5,0.9,quenchFrame.overcast.w);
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

// The ceramic print around the windscreen of Squall 33 ends in two staggered rows of dots. As on ceramicPrint() in
// sand.hlsl U runs in metres from its clean edge into the clear glass, V along that edge.
void dottedPrint(inout QuenchSurface s, QuenchSurfaceInput i) {
    static const float pitch = .0037;
#if QUENCH_SURFACE_HIT
    const float pixel = .004;
#else
    const float pixel = max(fwidth(i.uv.x),fwidth(i.uv.y));
#endif
    if (i.uv.x > min(.0050+.5*pixel,.0195)) return;
    // From afar the dots cover as much as a band 1.8 mm wide.
    const float2 span = i.uv.x + float2(-.5,.5)*max(pixel,.0002);
    float cover = (min(span.y,.0018)-min(span.x,.0018))/(span.y-span.x);
    const float near = 1.0-smoothstep(.32,.80,pixel/pitch);
    [branch] if (near > 0.0) {
        const float2 along = i.uv.y/pitch + float2(0,.5);
        const float2 off = (along-round(along))*pitch;
        const float2 gap = float2(length(float2(i.uv.x-.0017,off.x))-.00125,length(float2(i.uv.x-.0040,off.y))-.00075);
        const float dots = 1.0-smoothstep(-.5*pixel,.5*pixel,min(i.uv.x,min(gap.x,gap.y)));
        cover = lerp(cover,dots,near);
    }
    const float whole = lerp(s.opacity,1.0,cover);
    s.albedo = (s.albedo*s.opacity*(1.0-cover)+float3(.0024,.0027,.0033)*cover)/max(whole,.001);
    s.opacity = whole;
}

QuenchSurface hull(QuenchSurfaceInput i) {
    const bool live = i.custom.z < 0.0;
    if (live) i.custom.z = -1.0-i.custom.z;
    QuenchSurface s = quenchStandardSurface(i);
    livery(s,i);
#if !QUENCH_SURFACE_HIT
    [branch] if (quenchMaterial.coat.w > 0.5) seaLit = waveReach(i.local,i.localNormal,quenchMaterial.params[2],quenchFrame.sunDir.xyz);
#endif
    boatExpress = quenchMaterial.params[1].y == -1.0;
    boatOpen = quenchMaterial.params[1].y < -1.5 ? int(-0.5-quenchMaterial.params[1].y) : 0;
    if (quenchMaterial.params[1].x == WATER_PANE && quenchMaterial.params[1].y > .5) dottedPrint(s,i);
    if (quenchMaterial.params[1].x == WATER_PANE) {
        if (!live) glassWater(s,i,quenchMaterial.params[2],i.custom);
    } else {
        boatSea(s,i,quenchMaterial.params[1].x,quenchMaterial.params[2],i.custom);
        boatWater(s,i,quenchMaterial.params[1].x,quenchMaterial.params[2],i.custom.yz);
        hullGloss = boatGloss(s);
    }
    return s;
}
#endif

#define QUENCH_SURFACE hull
#include "SolidEntries.hlsli"
