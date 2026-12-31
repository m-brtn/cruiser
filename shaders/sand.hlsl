// The Water section's island (sections/WaterSection.cpp), lit by the engine's standard shading. Its colour texture
// holds what a metre of the ground looks like: sand, and under the water sand, seagrass and rock; its alpha how much
// grass grows there. This surface adds what is finer than a texel: the sand's grain and mottle, ripple marks where the
// sea reaches, the band the tide left damp with a line of wrack at its top, shells, and the grass's ragged edge.
// MaterialDesc::params[0]: xy the island's middle (xz, m), z how much longer the island is along x, w the water's
// level (m).

#if !defined(CRUISER_COAST)
#define QUENCH_SURFACE_ENVIRONMENT deckEnvironment
#endif
#define QUENCH_SURFACE_SUN_FILTER lagoonShadow
#if !defined(CRUISER_COAST) && !defined(CRUISER_CAY)
#define CRUISER_BOATS 1
#define QUENCH_SURFACE_TRACED_SUN deckRays
#define QUENCH_SURFACE_LOCAL
#include "WaveLight.hlsli"
#endif
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
#include "IslandShade.hlsli"
#include "HelmPanel.hlsli"
#if !QUENCH_SURFACE_HIT
#if defined(CRUISER_BOATS)
#include "WorkshopLight.hlsli"
#include "BoatLamps.hlsli"
// As hullSun in hull.hlsl: behind closed clouds there is no disc of the sun to mirror.
static float boatMirror = 0.0;
float3 deckRays(QuenchSurfaceInput i,float3 outside) {
    outside *= 1.0-boatMirror*smoothstep(0.5,0.9,quenchFrame.overcast.w);
    return onStands(i.world) ? outside*roomSun(roomPoint(i.world,assembly),assembly) : outside;
}
#endif
#if !defined(CRUISER_COAST)
#include "CabinLight.hlsli"
// Opaque reflections run before the ocean. Intersect the reflected view
// with the local water plane and return an estimate of incoming radiance.
// The engine still applies the gelcoat BRDF and prefers actual scene hits.
float4 seaBelowHull(QuenchSurfaceInput i, float3 R, float roughness, float3 sunlight) {
    float3 delta = quenchFrame.cameraPos.xyz - i.world;
    // Traced reflections meet the sea themselves.
    if ((uint(quenchFrame.options.w) & 8u) != 0u) return 0.;
    float coverage = (1. - smoothstep(22.*22., 55.*55., dot(delta,delta))) *
                     smoothstep(-.05,.04,i.world.y) * smoothstep(.01,.13,-R.y);
    [branch] if (coverage <= .001) return 0.;
    float travel = min(12., i.world.y / max(-R.y,.045));
    float2 water = i.world.xz + R.xz * travel;
    float2 wind = quenchFrame.windAir.zw;
    wind = dot(wind,wind) > .5 ? wind : float2(1.,0.);
    float2 crosswind = float2(-wind.y,wind.x);
    float2 p = float2(dot(water,wind),dot(water,crosswind));
    float t = quenchFrame.cameraPos.w;
    // Two crossing bands, with short waves averaged out by the footprint.
    float footprint = roughness * travel;
    float2 swell = sin(p * float2(2.4,3.8) + p.yx * float2(.84,-1.2) - t * float2(4.9,6.2));
    float2 chop = sin(p * float2(7.5,12.5) + p.yx * float2(-4.3,1.3) - t * float2(9.2,11.1));
    float2 slope = .092*swell/(1.+2.*footprint) + .043*chop/(1.+8.*footprint);
    float2 tilt = wind*slope.x + crosswind*slope.y;
    float3 n = normalize(float3(tilt.x,1.,tilt.y));
    float3 skyRay = reflect(R,n);
    skyRay.y = abs(skyRay.y);
    float3 sky = quenchSkyReflection(quenchSkyCube,quenchSkyCubeSampler,skyRay,
                                    sqrt(roughness*roughness+.009));
    float3 sun = sunlight * (quenchFrame.sunDir.w/QUENCH_PI);
    float3 sea = (quenchFrame.skyAmbient.rgb + sun*saturate(quenchFrame.sunDir.y)) *
                 float3(.041,.185,.213);
    float grazing = 1. - saturate(-dot(R,n));
    float fresnel = .021 + .979*grazing*grazing*grazing*grazing*grazing;
    float shine = pow(saturate(dot(skyRay,quenchFrame.sunDir.xyz)), 76.);
    return float4(lerp(sea,sky+sun*(shine*8.),fresnel), coverage);
}

#if defined(CRUISER_BOATS)
// tools/assets/traffic_irradiance.py stores the diffuse return into each
// hemisphere in the ship's frame. Two banks keep the ferry's rooms separate.
static float3 saloonAmbient = 0.;
static float4 saloonMirror = 0.;
float4 saloonLight(QuenchSurfaceInput i, inout QuenchSurface cabin) {
    if (!(uint(i.custom.w+.5) & LAMP_CABIN) || !quenchHasTexture(3)) return 0.;
    const bool ferry = quenchMaterial.params[1].y > .5;
    const bool port = i.local.x < 0.;
    const float3 low = ferry ? float3(port ? -7.93 : 4.342, 9.90, -21.76) : float3(-3.59, 2.15, -6.42);
    const float3 high = ferry ? float3(port ? -4.342 : 7.93, 12.138, 17.90) : float3(3.59, 4.43, 6.61);
    const float3 p = i.local + .075*i.localNormal;
    if (any(p < low) || any(p > high)) return 0.;

    // Bilinear XZ within each slice, linear between the adjacent heights.
    const float3 size = float3(ferry ? 16. : 32.,16.,128.);
    const float3 q = clamp((p-low)/(high-low)*size-.5,0.,size-1.);
    const float slice = min(floor(q.y),14.);
    const float2 a = float2(q.x+.5+32.*slice+(ferry && !port ? 16. : 0.),q.z+.5)/float2(512.,256.);
    const float2 b = a + float2(32./512.,0.);
    const float2 neg = float2(0.,.5);
    float3 pos = lerp(quenchTexture3.SampleLevel(quenchSampler3,a,0.).rgb,
                      quenchTexture3.SampleLevel(quenchSampler3,b,0.).rgb,q.y-slice);
    float3 back = lerp(quenchTexture3.SampleLevel(quenchSampler3,a+neg,0.).rgb,
                       quenchTexture3.SampleLevel(quenchSampler3,b+neg,0.).rgb,q.y-slice);
    pos = 2.*pos*pos;
    back = 2.*back*back;
    // The field stores energy, leaving the colour of the lamps and the
    // receiving material to the same lighting pass as the direct light.
    // Estimated exposure of the indirect field against the moonlit bay.
    // As the ceiling spots fade out, use the same occluded field to
    // approximate their contribution inside the room. Keep the panes clear.
    const float distant = smoothstep(117.,180.,distance(quenchFrame.cameraPos.xyz,i.world));
    const float3 lamp = lerp(5.2,12.,distant)*float3(1.,.55,.22);
    saloonAmbient = lamp*cubeLobe(mul(i.axes,cabin.normal),pos,back);
    // At close range Full replaces the ambient term with screen probes. Add
    // only the missing diffuse radiance from the field, weighted by the
    // receiving finish. The probe result already includes part of this light.
    if ((uint(quenchFrame.options.w) & 512u) != 0u) {
        const QuenchGathered seen = quenchGathered(quenchRayIndirect,i.pixel);
        const float3 missing = max(saloonAmbient-seen.front,0.) * seen.found * quenchGatherNear(i.world);
        cabin.emissive += missing*cabin.albedo*(1.-cabin.metallic)*cabin.occlusion;
    }
    const float3 R = reflect(-i.view,cabin.normal);
    return float4(lamp*cubeLobe(mul(i.axes,R),pos,back),1.);
}
#endif

// Apply only to upward facing boards at cabin height. Deck materials can
// also be present on sister ships, swim steps and exterior furniture.
float4 deckEnvironment(QuenchSurfaceInput i, QuenchSurface s, float3 R, float roughness,
                       float3 sunlight, inout float3 ambient) {
#if defined(CRUISER_BOATS)
    [branch] if (quenchMaterial.params[1].x == -14.) {
        ambient += saloonAmbient;
        return saloonMirror;
    }
    [branch] if (onStands(i.world))
        return workshopLight(roomPoint(i.world,assembly),assembly,s.normal,R,roughness,sunlight,ambient);
#endif
    const float4 deck = quenchMaterial.params[1];
    [branch] if (deck.x == -11.) return seaBelowHull(i,R,roughness,sunlight);
    [branch] if ((deck.x != -6. && deck.x != -3.) || !quenchHasTexture(3)) return 0.;
    const float4 x = quenchMaterial.params[0], z = quenchMaterial.params[3];
    if (abs(dot(x.xyz,x.xyz)-1.)>.01) return 0.;
    const float3x3 axes = float3x3(x.xyz,cross(z.xyz,x.xyz),z.xyz);
    const float3 p = mul(axes,i.world-float3(x.w,deck.w,z.w));
    const float3 n = mul(axes,s.normal);
    const float sport = deck.x == -3. ? 1. : 0.;
    const float3 f = cabinFraction(p,sport);
    const float2 edge = min(f.xz,1.-f.xz);
    [branch] if (n.y < .85 || abs(f.y)>.026 || any(edge<0.)) return 0.;
    float contact;
    Transfer field = floorTransfer(f.xz,contact);
    const float shut = quenchMaterial.params[2].y; // the sliding roof
    [branch] if (shut > 0.) ambient *= shadeUnderRoof(field,p,n,shut);
    const float3 sun = mul(axes,quenchFrame.sunDir.xyz);
    const float3 r = mul(axes,R);
    const float3 room = cabinIrradiance(field,n,sun,sunlight,ambient);
    const float weight = smoothstep(0.,.042,min(edge.x,edge.y));
    ambient = lerp(ambient,room*(1.-.86*contact),weight);
    const float aperture = cubeLobe(r,field.pos,field.neg);
    const float3 sky = quenchFrame.skyAmbient.rgb;
    const float3 down = sunlight * (quenchFrame.sunDir.w/QUENCH_PI);
    const float glint = pow(saturate(dot(r,sun)),lerp(32.,5.,roughness));
    const float3 reflected = aperture*(sky*3.1 + down*(.24+.83*glint)) + ambient*.39;
    return float4(reflected*(1.-.77*contact),weight*.85);
}
#endif
// On submerged sand the short waves spread the projected shadow. Sample the
// obstruction at the waterline so a wide filter cannot pick up the bed itself.
// Mix the sun's refracted path with the sky directly overhead under a hull.
float lagoonShadow(QuenchSurfaceInput i, float visibility) {
#if defined(CRUISER_BOATS)
    visibility *= 1.0-boatMirror*smoothstep(0.5,0.9,quenchFrame.overcast.w);
    [branch] if (onStands(i.world))
        return visibility*roomSun(roomPoint(i.world,assembly),assembly);
#endif
    const float depth = quenchMaterial.params[0].w - i.world.y;
    const float range = distance(quenchFrame.cameraPos.xyz, i.world);
    [branch] if (i.custom.x <= 0.0 || quenchMaterial.params[0].z <= 0.0 || depth < 0.08 || depth > 9.0 ||
                 range >= 105.0 || quenchFrame.shadowParams.x <= 0.0) return visibility;
    const float3 L = quenchFrame.sunDir.xyz;
    const float2 shift = L.xz * (depth * rsqrt(1.333*1.333 - dot(L.xz,L.xz)));
    const float spread = min(1.4, 0.2+0.36*depth);
    const float3 surface = i.world + float3(0,depth,0);
    QuenchShadowCoord sc;
    if (!quenchShadowCoord(surface, float3(0,1,0), sc)) return visibility;
    const float4x4 vp = quenchFrame.shadowViewProj[int(sc.layer)];
    float lit = 0.0;
    [unroll] for (int j=0;j<12;++j) {
        const float angle = 2.4*j;
        const float2 offset = shift*(j%3==0 ? 1.0 : 0.12) +
            float2(cos(angle),sin(angle))*(spread*sqrt((j+0.5)/12.0));
        const float3 delta = mul(vp,float4(offset.x,0,offset.y,0)).xyz;
        lit += quenchShadowTap(quenchShadowMap,quenchShadowSampler,
                               sc.uv+delta.xy*float2(0.5,-0.5), sc.layer, sc.z+delta.z);
    }
    const float mixIn = smoothstep(0.08,0.55,depth)*(1.0-smoothstep(6.0,9.0,depth))*
                        (1.0-smoothstep(66.0,105.0,range))*(1.0-sc.fade);
    return lerp(visibility, 0.11+0.89*lit/12.0, mixIn*0.94);
}
#endif

// 1 where a pattern of this size (m) shows at a pixel that covers w (m) of the ground, 0 where it would alias.
float sandShows(float size, float w) { return 1.0 - smoothstep(0.3 * size, 0.8 * size, w); }

// The ripple marks' height, 0..1: ridges 0.4 m apart that follow the coast, bent and in patches.
float sandRipples(float2 xz) {
    const float2 fromMiddle = (xz - quenchMaterial.params[0].xy) / float2(max(quenchMaterial.params[0].z, 1e-3), 1.0);
    const float bend = valueNoise(xz * 0.31) * 2.9 + valueNoise(xz * 1.25 + 7.0) * 0.6;
    const float ridge = 0.5 + 0.5 * sin(6.2831853 * (length(fromMiddle) / 0.4 + bend));
    return ridge * ridge * (3.0 - 2.0 * ridge);
}

// Interpolate adjacent slices of a rotated lattice. A single projection
// leaves long parallel streaks on faces seen at a grazing angle.
float stoneNoise(float3 p) {
    const float3 q = p - (2.0/3.0)*(p.x+p.y+p.z);
    const float2 a = q.xy + floor(q.z)*float2(37,71);
    return lerp(valueNoise(a),valueNoise(a+float2(37,71)),smoothstep(0.0,1.0,frac(q.z)));
}

#include "SurfaceRelief.hlsli"
#if defined(CRUISER_BOATS)
#include "BoatWater.hlsli"
#include "Livery.hlsli"
#endif
#include "BoatLamps.hlsli"

// Read the same patch of the scan for colour, crevices, gloss and slope.
// The scan is OpenGL (+V up), but row zero in the cooked image is at the top.
struct RockSample {
    float3 colour;
    float2 aoRough;
    float2 slope;
};

RockSample rockPlane(float2 uv) {
    RockSample r;
    r.colour = quenchTexture0.Sample(quenchSampler0,uv).rgb;
    r.aoRough = quenchTexture1.Sample(quenchSampler1,uv).rg;
    float3 normal = quenchTexture2.Sample(quenchSampler2,uv).rgb * 2.0 - 1.0;
    float2 grit = quenchTexture2.Sample(quenchSampler2,uv*5.31+0.38).rg * 2.0 - 1.0;
    r.slope = (normal.xy / max(normal.z,0.55) + 0.32*grit) * float2(1,-1);
    return r;
}

QuenchSurface tidalRock(QuenchSurface s, QuenchSurfaceInput i) {
    const float3 n = i.normal;
    // Keep smooth transitions across bevels but reject a projection seen
    // edge-on by the actual triangle, even when its vertex normals point up.
    float3 face = abs(cross(ddx(i.world),ddy(i.world)));
    face *= rsqrt(max(dot(face,face),1e-24));
    float3 weight = pow(abs(n),4.0) * smoothstep(0.06,0.41,face) + 0.025*face*face;
    weight /= max(dot(weight,float3(1,1,1)),1e-6);
    float3 p = i.world * 0.5;
    float weather = stoneNoise(i.world*0.68);
    p += (weather-0.5)*float3(0.16,0.09,-0.13);
    RockSample x = rockPlane(p.zy);
    RockSample y = rockPlane(p.xz+float2(0.73,0.21));
    RockSample z = rockPlane(p.xy+float2(0.34,0.62));
    float3 rock = weight.x*x.colour + weight.y*y.colour + weight.z*z.colour;
    float2 arm = weight.x*x.aoRough + weight.y*y.aoRough + weight.z*z.aoRough;
    float3 bump = weight.x*float3(0,x.slope.yx) + weight.y*float3(y.slope.x,0,y.slope.y)
                + weight.z*float3(z.slope,0);
    s.normal = normalize(n + 1.12*(bump-n*dot(n,bump)));

    // Bleached ledges above the spray line, olive staining in damp hollows.
    float luma = dot(rock,float3(0.25,0.65,0.10));
    float fleck = stoneNoise(i.world*8.6);
    if (quenchMaterial.params[1].x < -4.5) {
        // Saltwind patina holds the long stains and sheltered underside.
        // Colonies spread from the scan's cavities and break up at the grain scale.
        float grain = stoneNoise(i.world*38.0);
        float mat = smoothstep(0.39,0.68,0.57*weather + 0.43*fleck + 0.24*(grain-0.5)
                               + 0.32*(1.0-arm.x) + 0.12*n.y);
        float3 tint = lerp(float3(1.68,0.89,0.61),float3(0.71,0.83,0.54),mat);
        float3 mineral = lerp(rock,luma*tint,0.84);
        float width = max(length(ddx(i.world)),length(ddy(i.world)));
        float speck = sandShows(.017,width)*(stoneNoise(i.world*124.0)-.5);
        float pits = smoothstep(.60,.84,grain+.53*speck);
        float3 crust = lerp(i.color.rgb,i.color.ggg,.42);
        s.albedo = mineral * i.custom.rgb * (.21 + 1.43*crust) * (.69 + .71*grain + .72*speck);
        s.albedo *= lerp(float3(1,1,1),float3(1.37,1.05,.86),pits);
        s.occlusion = arm.x * lerp(0.43,1.0,saturate(0.53+0.65*n.y));
        s.roughness = 0.31 + 0.48*arm.y + 0.13*mat;
        return relief(s,i.world,.0043*grain+.0031*speck-.002*pits);
    }
    float tide = i.world.y + 0.48*(weather-0.5) + 0.23*(fleck-0.5) + 0.28*(arm.x-1.0);
    float wet = 1.0-smoothstep(0.05,0.68,tide);
    float chalk = smoothstep(0.38,0.82,weather+0.25*n.y+0.18*(fleck-0.5));
    float algae = wet*smoothstep(0.35,0.8,fleck+0.5*(1.0-arm.x));
    // Cruiser stores limestone hue and cavity shading directly in vertex colours.
    float exposure = smoothstep(0.018,0.34,i.color.g);
    float3 mineral = lerp(float3(0.76,0.77,0.76),float3(1.13,1.05,0.95),exposure);
    float3 stone = lerp(rock,luma*mineral,0.8);
    s.albedo = stone * (1.23+0.79*chalk) * lerp(float3(1,1,1),float3(0.54,0.61,0.42),algae)
             * (1.0-0.47*wet) * lerp(0.43,1.0,exposure);
    s.occlusion = lerp(0.28,1.0,arm.x) * lerp(0.18,1.0,exposure);
    s.roughness = lerp(0.35+0.59*arm.y,0.13+0.27*arm.y,wet);
    return s;
}

// Pier::Finish in vertex alpha. Timber UVs follow the cut in metres, so
// rotating a landing or turning the planks across it also turns the fibres.
QuenchSurface pierSurface(QuenchSurface s, QuenchSurfaceInput i) {
    const float finish = floor(i.color.a*8.0);
    const float3 p = i.world;
    const float w = max(length(ddx(p)),length(ddy(p)));
    const float fine = sandShows(0.021,w);
    const float2 q = p.xz + p.y*float2(0.63,-0.74);
    const float fleck = (valueNoise(q*129.0)-0.5)*fine;
    const float crust = valueNoise(q*19.0)+0.49*fleck;
    const float tide = p.y + 0.108*(crust-0.5) + 0.12*(valueNoise(q*3.2)-0.5);
    const float wet = 1.0-smoothstep(0.06,0.42,tide);
    float height = 0.00057*fleck;
    s.opacity = 1.0;
    if (finish < 4.0) {
        const float2 uv = i.uv;
        const float seed = hash12(floor(i.color.rg*502.0));
        const float2 knot = (uv-float2(seed*1.83-0.92,0.091*(frac(seed*27.0)-0.5)))*float2(0.48,1);
        const float r = length(knot);
        const float swirl = (1.0-smoothstep(0.013,0.11,r))*step(0.48,seed);
        const float warp = valueNoise(uv*float2(1.7,8.2)+seed*31.0);
        const float2 cut = float2(uv.x,uv.y + 0.014*warp + 0.82*swirl*knot.y) + seed*3.6;
        // The fibres run along the plank: across it they have to clear a pixel, along it only their length does.
        const float across = pixelAlong(uv.y);
        const float grain = (valueNoise(cut*float2(4,108))-0.5)*sandShows(0.042,across)*sandShows(0.5,w);
        const float hair = (valueNoise(cut*float2(11,427))-0.5)*sandShows(0.009,across)*sandShows(0.18,w);
        const float heart = (1.0-smoothstep(0.006,0.023,r+0.006*grain))*swirl;
        const float chalk = smoothstep(0.37,0.88,0.64*warp+0.36*crust+0.3*grain);
        s.albedo = lerp(s.albedo, float3(0.46,0.41,0.34),chalk*0.52);
        s.albedo *= 0.68+0.47*warp+0.56*grain+0.39*hair+0.18*fleck-0.48*heart;
        height += 0.0016*grain+0.0005*hair-0.002*heart;
        if (finish < 0.5) {
            // Pairs of recessed nails above the joists, checks running in from the ends.
            const float edge = 1.2-abs(uv.x);
            const float2 nail = float2(abs(frac((edge-0.14)/0.70+0.5)-0.5)*0.70,abs(uv.y)-0.047);
            const float d = length(nail);
            const float head = (1.0-smoothstep(0.005,0.009+w,d))*fine;
            const float rust = (1.0-smoothstep(0.007,0.029,d+fleck*0.01))*sandShows(0.065,w);
            const float check = abs(uv.y+0.11*(seed-0.5)+0.006*grain+0.012*edge);
            const float split = (1.0-smoothstep(0.0006,0.004+w,check))*fine*
                                (1.0-smoothstep(0.02,0.06+0.21*seed,edge));
            s.albedo *= 1.0-0.30*rust-0.58*split;
            s.albedo = lerp(s.albedo,float3(0.064,0.059,0.051),head);
            s.occlusion = 1.0-0.35*smoothstep(0.076,0.093,abs(uv.y))-0.35*head;
            height -= 0.002*head+0.003*split;
        }
        const float weed = (1.0-smoothstep(0.04,0.26,tide))*smoothstep(0.19,0.67,crust);
        s.albedo = lerp(s.albedo,float3(0.075,0.091,0.039),weed*0.81);
        s.roughness = 0.75+0.19*grain;
        height += 0.004*weed;
    } else if (finish < 5.0) {
        const float tarnish = smoothstep(0.55,0.86,crust);
        s.albedo = lerp(s.albedo,float3(0.103,0.09,0.061),tarnish*0.53);
        s.metallic = 0.88-0.46*tarnish;
        s.roughness = 0.28+0.38*tarnish;
    } else if (finish < 6.0) {
        const float strand = cos(18.84956*(i.uv.y-i.uv.x*9.0))*fine;
        s.albedo *= 0.94+0.26*strand+0.4*fleck;
        height += 0.0014*strand;
        s.roughness = 0.92;
    } else {
        s.albedo *= 0.91+0.22*crust+0.23*fleck;
        s.roughness = finish < 7.0 ? 0.77 : 0.42;
        if (i.color.a>0.78 && i.color.a<0.80) {
            // Stagger the outer rows of tread blocks. Fade the grooves
            // before they fall below a pixel on the distant landings.
            const float row=i.uv.y*5.0;
            const float2 block=float2(row, i.uv.x*38.0+0.37*floor(row)+0.26*abs(row-2.5));
            const float2 edge=abs(frac(block)-0.5);
            const float rib=(1.0-smoothstep(0.36,0.48,max(edge.x,edge.y)))*sandShows(0.048,w);
            height += rib*0.006;
            s.albedo *= 0.72+0.85*rib;
        }
    }
    s.albedo *= 1.0-0.56*wet;
    s.roughness = lerp(s.roughness,0.27,wet);
    return relief(s,p,height);
}

// The buoy stores local x + 0.76 z and height in UV, and z in vertex alpha.
QuenchSurface marker(QuenchSurface s, QuenchSurfaceInput i) {
    const float z=(i.color.a-0.5)/0.61;
    const float3 p=float3(i.uv.x-0.76*z,i.uv.y,z);
    const float3 q=p+float3(i.custom.x,0,0);
    const float w=max(length(ddx(p)),length(ddy(p)));
    const float bloom=stoneNoise(q*5.7);
    const float chip=stoneNoise(q*28.0);
    const float speck=(stoneNoise(q*142.0)-0.5)*sandShows(0.022,w);
    const float seam=min(abs(p.y-0.432),min(abs(p.y-0.235),abs(p.y-1.42)));
    const float drips=stoneNoise(q*float3(33,3,33));
    const float rust=smoothstep(0.65,0.82,0.35*bloom+0.4*chip+0.25*drips+0.42*speck+0.26*exp(-seam*22.0));
    const float salt=smoothstep(0.51,0.91,bloom+0.43*speck)*saturate(s.albedo.r*2.7);
    const float scuff=smoothstep(0.80,1.03,chip+speck+0.1*drips);
    const float tide=p.y+0.12*(chip-0.5)+0.085*speck+0.06*(bloom-0.5);
    const float fouled=1.0-smoothstep(0.047,0.119,tide);
    s.opacity=1.0;
    s.albedo=lerp(s.albedo,float3(0.66,0.44,0.27),salt*0.37);
    s.albedo=lerp(s.albedo,float3(0.116,0.049,0.021),rust);
    s.albedo=lerp(s.albedo,float3(0.23,0.21,0.18),scuff*0.73);
    s.albedo=lerp(s.albedo,float3(0.063,0.071,0.034)+0.28*scuff,fouled*0.89);
    s.albedo*=0.56+0.32*drips+0.38*bloom+0.5*speck;
    s.roughness=lerp(0.49+0.26*rust,0.27,fouled);
    s.occlusion=1.0-0.54*exp(-seam*42.0);
    return relief(s,i.world,0.0016*chip+0.0007*speck-0.0011*rust+fouled*scuff*0.003);
}

// A curtain set back from the glass. The reveal moves in the opposite
// direction to the observer and the room stays darker under the lintel.
QuenchSurface windowPane(QuenchSurface s, QuenchSurfaceInput i) {
    const float3 along=cross(float3(0,1,0),i.normal);
    const float facing = max(0.23,dot(i.normal,i.view));
    const float2 room=i.uv - float2(dot(i.view,along),-i.view.y)*0.117/facing;
    const float seed=frac(i.color.b*73.9);
    const float folded=sin(77.0*room.x+seed*3.0)*sandShows(0.12,length(fwidth(room)));
    const float gap=abs(room.x-0.44-0.18*seed);
    const float linen=smoothstep(0.15+0.29*seed,0.19+0.29*seed,gap+0.008*folded);
    const float blind=1.0-smoothstep(0.0,0.013,room.y-seed*seed*0.52);
    const float inside=step(0.0,min(room.x,room.y))*step(max(room.x,room.y),1.0);
    const float3 cloth=float3(0.37,0.321,0.244)*(0.81+0.17*folded);
    const float3 tint=lerp(s.albedo*0.32,cloth,max(linen,blind));
    s.albedo=lerp(float3(0.043,0.033,0.021),tint,inside);
    s.occlusion=0.36+0.56*smoothstep(0.0,0.68,room.y);
    s.roughness=0.15+0.044*valueNoise(i.world.xy*6.13+i.world.z);
    // Cool skylight reflected from the street side under the eaves.
    const float sky=0.017+0.041*smoothstep(-0.25,0.43,i.view.y)+0.029*seed;
    s.emissive+=quenchFrame.skyAmbient.rgb*sky*float3(0.74,0.98,1.0);
    // The parking lots use the same material for low, wide windscreens. Tag only residential panes.
    const float occupied = step(0.48,seed) * step(0.5,i.color.a) * inside;
    const float fill = (0.18+0.79*room.y) * (1.0-0.51*max(linen,blind)) * (0.91+0.09*folded);
    s.emissive += i.custom.x * occupied * fill * lerp(float3(1.49,0.71,0.25),float3(0.39,0.53,0.61),step(0.91,seed));
    s.opacity = 1.0;
    s.metallic=0.09;
    return s;
}

// Beyond the first few streets, filter whole bays down to a mean window coverage.
// The seed belongs to a room, so the illuminated windows stay put as the boat moves.
QuenchSurface apartment(QuenchSurface s, QuenchSurfaceInput i) {
    if(i.uv.y < -1.0) {
        // Fixtures and the backing behind the folded curtains share this batch.
        s.albedo = i.color.rgb;
        s.normal = i.normal;
        s.roughness = 0.62;
        s.metallic = 0.0;
        s.occlusion = 1.0;
    }
    if(i.uv.y < -7.5) {
        const float occupied = smoothstep(0.33,0.41,i.uv.x);
        s.emissive = i.custom.x*occupied*float3(0.58,0.32,0.141)*(0.37+i.uv.x);
        return s;
    }
    if(i.uv.y < -5.0) {
        const float h=saturate(-6.0-i.uv.y);
        const float groove=i.uv.x*38.0;
        const float flute=sin(6.283185*groove)*(1.0-smoothstep(0.19,0.51,fwidth(groove)));
        const float glass=0.63+0.21*flute+0.16*sin(h*QUENCH_PI);
        s.emissive=i.custom.x*s.albedo*glass*5.2;
        s.albedo=float3(0.81,0.774,0.65)*glass;
        s.roughness=0.26+0.09*flute;
        s.normal=normalize(i.normal+0.19*flute*float3(i.normal.z,0,-i.normal.x));
        return s;
    }
    if(i.uv.y < -3.0) {
        // Moulded prisms on the street lamp. Filter each set of ribs as
        // it shrinks below a pixel, including at the pole of the lens.
        const float t=saturate(-4.0-i.uv.y);
        const float2 cycles=float2(i.uv.x*96.0,t*16.0);
        const float2 ribs=cos(6.283185*cycles)*(1.0-smoothstep(0.18,0.55,fwidth(cycles)));
        const float groove=dot(ribs,float2(0.14*smoothstep(0.24,0.55,t),0.17));
        const float facing=saturate(dot(i.normal,i.view));
        const float edge=pow(1.0-facing,3.0);
        const float shell=(1.0+groove)*(1.0-0.56*smoothstep(0.61,1.0,t));
        const float3 bounce=quenchFrame.skyAmbient.rgb+
            quenchFrame.sunColor.rgb*(0.16*saturate(quenchFrame.sunDir.y)*quenchFrame.sunDir.w/QUENCH_PI);
        s.emissive=i.custom.x*s.albedo*(4.4*shell)+bounce*(0.22*shell+0.29*edge);
        s.albedo=float3(0.74,0.80,0.81)*shell;
        s.roughness=0.21+0.19*groove;
        return s;
    }
    if(i.uv.y < -1.0) {
        s.emissive=i.custom.x*6.3*s.albedo;
        s.albedo*=0.3;
        return s;
    }
    const float style = round(4.0*i.color.a);
    const float2 footprint = max(fwidth(i.uv), 0.006);
    const float2 cell = floor(i.uv);
    const float2 uv = frac(i.uv);
    // At a grazing angle several bays can fit in a pixel while individual
    // storeys still resolve. Filter the two directions independently.
    const float2 detail = 1.0-smoothstep(0.31,1.12,footprint);
    const float clear = min(detail.x,detail.y);
    const float wall = round(dot(i.world.xz,i.normal.xz)*3.0);
    const float seed = hash12(cell + float2(wall,style)*13.0 + i.normal.xz*35.1);
    const float bay = hash12(float2(cell.x,wall));
    const float2 halfWidth = style == 1.0 ? float2(0.45,0.386) :
        (style == 0.0 ? float2(0.293,0.256) : float2(0.35,0.332));
    const float2 delta = uv - float2(0.5, 0.52);
    const float2 edge = halfWidth - abs(delta);
    const float2 pane = lerp(2.0*halfWidth,saturate(edge/footprint+0.5),detail);
    const float facade = step(0.0,i.uv.y)*(1.0-abs(i.normal.y));
    const float window = facade*pane.x*pane.y;
    const float facing = max(0.28,dot(i.normal,i.view));
    const float2 along = abs(i.normal.zx);
    const float2 room = delta - float2(dot(i.view.xz,along),i.view.y)*0.064/facing;
    const float2 jamb = saturate((halfWidth-abs(room))/footprint+0.5);
    const float inside = lerp(0.85,jamb.x*jamb.y,clear);
    const float tilt = smoothstep(0.32, 0.78, seed);
    const float shade = smoothstep(0.27,0.33,room.y+0.43*seed*seed);
    const float linen = smoothstep(0.13,0.21,abs(room.x)+0.14*bay-0.31*seed);
    // A subpixel mullion only masks its own area. Multiplying the two
    // filtered edge masks used to dim bright rooms a second time.
    const float2 frame = lerp(2.0*(halfWidth-0.021),saturate((edge-0.021)/footprint+0.5),detail);
    const float mullion = min(0.028/footprint.x,saturate((0.014-abs(delta.x))/footprint.x+0.5));
    const float opening = facade*max(0.0,frame.x-lerp(0.028,mullion,detail.x))*frame.y;
    const float3 sky = float3(0.028,0.057,0.076)*(0.7+0.6*tilt);
    const float drape = sin(room.x*98.0+seed*3.0)*(1.0-smoothstep(0.012,0.049,footprint.x));
    const float3 fabric = float3(0.44,0.407,0.356)*(0.86+0.19*drape);
    // Partially closed blinds vary by bay, even when individual folds
    // have fallen below the pixel footprint.
    const float3 reflected = lerp(sky,fabric,max(linen,shade)*lerp(0.26,0.78,bay));
    const float ledge = 1.0-0.36*clear*smoothstep(0.64,1.0,uv.y);
    const float streak = valueNoise(float2(dot(i.world.xz,along)*2.1,i.world.y*0.33));
    const float cover = islandShade(i.world);
    const float3 plaster = s.albedo * (0.82+0.25*streak)*ledge;
    const float3 joinery = lerp(float3(0.39,0.374,0.337),float3(0.09,0.11,0.12),step(0.78,bay));
    s.albedo = lerp(lerp(plaster,joinery*ledge,window),reflected*(0.23+0.77*inside),opening);
    s.occlusion = lerp(0.57,0.95,smoothstep(1.46,6.1,i.world.y))*(0.46+0.54*quenchBakedShade(cover,i.world));
    const float skyView = (1.0-0.64*shade)*lerp(0.28,1.0,bay)*(1.7-facing);
    s.emissive += quenchFrame.skyAmbient.rgb * opening * float3(0.07,0.14,0.23)*skyView;
    s.normal = normalize(lerp(s.normal,i.normal,opening));
    s.roughness = lerp(s.roughness,0.24,opening);
    // Under a closed deck some rooms are lit even in daytime. Blend the
    // whole room (including blind and lamp colour) to its mean at distance.
    const float overcast = smoothstep(0.50,0.90,quenchFrame.overcast.w)*(1.0-quenchFrame.sunGlow.w);
    const float3 lamp = lerp(float3(0.73,0.35,0.123),float3(0.44,0.57,0.63),step(0.82,frac(3.0*seed+bay)));
    const float light = max(i.custom.x*step(0.61,seed),0.72*overcast*step(0.747,seed));
    const float3 roomLight = light*lamp*(0.26+2.6*tilt*seed*seed)*(1.0-0.62*shade);
    const float3 meanLight = float3(0.31,0.18,0.10)*max(i.custom.x,0.48*overcast);
    s.emissive += opening * lerp(meanLight,roomLight,clear);
    s.opacity = 1.0;
    return s;
}

#include "RoadMix.hlsli"

// uv.x measures metres out from the asphalt. uv.y is the signed offset
// from the spine. Only the spine has painted shoulders and a double line.
void pavingFinish(inout QuenchSurface s, float2 p, float2 uv, float w, float wash, float stain,
                  float grit, inout float height) {
    const float edge = -uv.x;
    const float lane = abs(uv.y);
    const float main = (1.0-smoothstep(4.0,4.38,lane))*smoothstep(-71.0,-70.0,p.y);
    float gravel, stone, bloom;
    float2 slope;
    crushedStone(p,grit,wash,gravel,stone,bloom,slope);
    const float rut = lerp(abs(edge-1.6),abs(lane-2.06),main);
    const float tire = 1.0-smoothstep(0.05,0.46,abs(rut-0.79)+0.13*wash);
    // Sawn service trenches with bitumen along the ragged joins.
    float2 cut = abs(p-float2(-19.1,-74.1))-float2(0.47,2.4);
    float joint = max(cut.x,cut.y);
    cut = abs(p-float2(9.8,-65.7))-float2(1.33,0.75);
    joint = min(joint,max(cut.x,cut.y))+0.043*grit+0.035*wash;
    const float seal = (1.0-smoothstep(0.01,0.043+w,abs(joint)))*sandShows(0.24,w);
    const float patch = 1.0-smoothstep(-0.02,0.02+w,joint);
    const float broken = smoothstep(0.12,0.54,0.29+0.59*wash+0.64*stain+0.25*grit);
    const float damage = broken*(1.0-smoothstep(0.12,1.08,edge));
    const float wornEdge = damage*smoothstep(-0.02,0.28,edge);
    const float branch = fractureDepth(p,wash,grit);
    const float hairline = fractureDepth(p.yx*1.65+3.46,stain,grit);
    const float fatigue = smoothstep(-0.15,0.26,stain+0.51*bloom+0.17*wash);
    float split = saturate(max(branch*(0.27+0.75*fatigue+0.33*damage),hairline*(0.06+0.35*broken+0.64*damage))*
                                 (1.0-0.94*patch)*sandShows(0.27,w));
    // A transverse settlement crack crosses the old painted crown. A
    // thinner fork tapers off before the white line. Blend both into the
    // shorter fractures in the binder, without repeating along the road.
    const float2 q=p-float2(12.21,-63.72);
    const float drift = 0.19*(valueNoise(p*2.35)-0.5)+0.066*(valueNoise(p*8.6)-0.5)+0.021*grit;
    const float path = q.y+0.66*q.x-0.12*sin(4.3*q.x)+drift;
    const float fork = lerp(path,q.y-0.38*q.x+0.71+0.055*sin(11.0*q.x)+drift*0.8,
                            smoothstep(0.66,0.87,q.x));
    const float aperture = 0.013+0.009*grit+0.008*wash;
    const float fade = (1.0-smoothstep(1.14,2.44,abs(q.x)))*sandShows(0.19,w);
    const float cutline = max(1.0-smoothstep(0.002,aperture+w,abs(path)),
        (1.0-smoothstep(0.0,0.008+w,abs(fork)))*smoothstep(0.44,0.66,q.x));
    split=max(split,fade*cutline);
    const float scar=fade*(1.0-smoothstep(0.003,0.049+w,abs(path)+0.024*grit));
    const float dust=smoothstep(-0.15,0.35,bloom+0.29*wash-0.26*grit);
    s.albedo *= lerp(float3(0.93,0.94,0.97),float3(1.21,1.12,0.98),dust)*(1.0-0.26*scar);
    height += scar*(0.003+0.006*grit);
    const float loose = smoothstep(0.1,0.44,grit+0.67*stone+0.32*wash)*wornEdge;
    // Occasional pale fracture faces in the dark binder. Use the same
    // grains as the slope map and let mip filtering remove the glints.
    const float quartz = smoothstep(0.25,0.49,gravel+0.13*wash)*sandShows(0.032,w);
    const float tarPit = 1.0-smoothstep(-0.31,-0.17,gravel+0.16*grit);
    s.albedo *= max(0.25,0.99+0.12*main+0.31*bloom+0.79*stone-0.15*tire-0.25*patch-0.43*seal);
    s.albedo = s.albedo*(1.0-0.23*tarPit)+float3(0.135,0.113,0.081)*quartz;
    s.roughness = 0.82-0.14*tire-0.08*patch+0.08*seal+0.19*stone-0.21*quartz;
    height += 0.0021*stone-0.002*seal-0.011*loose;

    // Worn thermoplastic, broken up most strongly in the wheel paths.
    const float aa = clamp(0.36*w,0.003,0.10);
    const float chip = grit*0.013+gravel*0.009+wash*0.008;
    const float pits=smoothstep(0.17,0.52,0.61*grit-0.69*stone+0.38*wash+0.53*scar+0.18*tire);
    const float wear = saturate(0.79+0.43*stain+0.41*stone+0.26*wash-0.27*tire-0.1*broken-0.77*pits);
    const float crossing = min(abs(p.y+61.0),abs(p.y+23.0));
    const float bar = abs(frac((p.x-12.0)/0.74+0.5)-0.5)*0.74;
    const float zebra = max(max(bar-0.19,crossing-1.08),abs(p.x-12.0)-3.96);
    const float stopBar = max(abs(p.y+69.3)-0.165,abs(p.x-14.06)-1.81);
    const float shoulder = abs(lane-3.89)-0.048;
    const float yellow = (1.0-smoothstep(-aa,aa,abs(lane-0.135)-0.051+chip))*main*
                         smoothstep(1.09,1.14,crossing)*smoothstep(-69.5,-69.4,p.y);
    const float white = max(1.0-smoothstep(-aa,aa,min(zebra,stopBar)+chip),
                            main*(1.0-smoothstep(-aa,aa,shoulder+chip))*smoothstep(1.1,1.17,crossing)*
                            smoothstep(0.38,0.49,edge));
    // Outside the spine's distance field its signed offset jumps to
    // a sentinel. Discard that discontinuity at the edge of side streets.
    const float coverage = wear*sandShows(0.75,w)*(1.0-smoothstep(0.48,1.8,fwidth(uv.y)));
    s.albedo = lerp(s.albedo,float3(0.78,0.434,0.079),yellow*coverage);
    s.albedo = lerp(s.albedo,float3(0.69,0.645,0.533),white*coverage);
    height += 0.0017*(white+yellow)*coverage;
    s.roughness = lerp(s.roughness,0.61+0.18*stone,(white+yellow)*coverage);
    // Concrete channel, dirty at the toe and where it meets the binder.
    const float seam = edge-0.292+chip+damage*(0.064*grit+0.17*wash+0.032*stone);
    const float gutter = 1.0-smoothstep(-aa,aa,seam);
    const float toe = exp(-max(0.0,edge)*13.0);
    const float tar = (1.0-smoothstep(0.002,0.019+w,abs(seam)))*sandShows(0.12,w);
    const float silt = smoothstep(0.14,0.44,stain*0.68+0.53*wash+0.25*grit);
    s.albedo = lerp(s.albedo,float3(0.206,0.184,0.148)*(0.88+0.46*wash+0.53*stone+0.3*stain),gutter);
    s.albedo = lerp(s.albedo,float3(0.092,0.066,0.031)*(0.71+0.55*stone),
                    silt*(1.0-smoothstep(0.04,0.55,edge)));
    s.albedo = lerp(s.albedo,float3(0.245,0.176,0.093)*(0.86+stone),0.49*damage);
    s.albedo *= (1.0-0.74*split)*(1.0-0.51*toe)*(1.0-0.53*tar)*(1.0-0.5*loose);
    s.occlusion *= (1.0-0.65*toe)*(1.0-0.42*split)*(1.0-0.43*loose);
    height -= 0.007*split+0.005*tar;
    aggregateNormal(s,slope*(1.0-0.28*tire+0.35*damage-0.34*gutter-0.24*(white+yellow)*coverage),
                    float3(1,0,0),float3(0,0,1));
}

// A salt-worn sunset painted onto the render. Work in metres across both floors.
float3 quayPaint(float3 base,float2 uv,float w,float flake) {
    float2 q=(uv-float2(2.14,3.28))/1.685;
    const float aa=clamp(w*0.26,0.001,0.14);
    const float r=length(q);
    const float disc=1.0-smoothstep(0.98-aa,0.98+aa,r);
    const float rim=1.0-smoothstep(0.013,0.013+aa,abs(r-1.024));
    const float3 blue=float3(0.012,0.113,0.127);
    const float3 shell=float3(0.88,0.727,0.421);
    const float3 red=float3(0.703,0.127,0.046);
    const float sea=q.y+0.12+0.041*sin(7.5*q.x+0.9)+0.026*sin(4.0*q.x);
    float3 pigment=lerp(red,shell,saturate(0.35+q.y*0.87));
    pigment=lerp(pigment,shell,1.0-smoothstep(0.425-aa,0.425+aa,length(q-float2(0.11,0.014))));
    const float band=abs(frac(sea*5.2)-0.5);
    float3 water=lerp(blue,float3(0.027,0.331,0.316),saturate(sea+0.93));
    water=lerp(water,shell,0.84*smoothstep(0.416-aa,0.47+aa,band)*sandShows(0.44,w));
    pigment=lerp(water,pigment,smoothstep(-aa,aa,sea));
    // Two arcing gulls over the sun.
    for(int j=0;j<2;++j) {
        float2 bird=(q-float2(-0.31+0.41*j,0.36+0.26*j))*(1.0+0.43*j);
        const float u=abs(bird.x)*4.3;
        const float arc=bird.y+0.15*bird.x-0.084*u*(2.5-1.62*u);
        pigment=lerp(pigment,blue,1.0-smoothstep(0.0,0.016+aa,abs(arc)-0.011+0.012*u+max(0.0,u-1.0)));
    }
    return lerp(base,lerp(pigment,blue,rim),max(disc,rim)*(0.91-0.86*flake));
}

// The banked lane has no kerb. Its cross section supplies the distance
// from the broken lip, so the gravel follows each bite in the mesh.
void bankFinish(inout QuenchSurface s, QuenchSurfaceInput i, float w, float grit, inout float height) {
    const float2 p=i.world.xz;
    const float edge=i.uv.x;
    const float lane=abs(i.uv.y);
    const float fade=i.color.r;
    const float4 fine=roadSample(p*0.98);
    const float4 rocks=roadSample(float2(p.x*0.36+p.y*0.19,p.y*0.36-p.x*0.19));
    const float wear=valueNoise(p*0.86)-0.5;
    const float dust=valueNoise(p*0.28+0.38*wear)-0.5;
    const float stone=fine.b-0.44;
    const float mass=rocks.b-0.44;
    const float rut=1.0-smoothstep(0.08,0.49,abs(abs(lane-1.6)-0.79+0.09*wear));
    const float chip=edge+0.087*mass+0.04*stone+0.03*grit+0.093*wear;
    const float shoulder=smoothstep(-0.02-w,0.038+w,chip);
    const float lip=1.0-smoothstep(0.003,0.066+w,abs(chip+0.018));
    const float erosion=smoothstep(-0.84,0.09,chip+0.48*wear+0.29*grit);
    const float seam=fractureDepth(p*0.87,wear,grit);
    const float fatigue=saturate(0.39+0.91*wear+0.93*dust+0.54*erosion);
    const float split=max(seam,fractureDepth(p.yx*1.73+6.53,dust,grit)*erosion)*fatigue*sandShows(0.36,pixelAcross(p));
    const float pits=smoothstep(0.09,0.34,0.56*wear+0.31*mass+0.42*grit+0.31*erosion-0.17);
    const float quartz=smoothstep(0.20,0.45,stone+0.14*grit)*sandShows(0.054,pixelAcross(p));
    const float3 binder=lerp(float3(0.087,0.087,0.087),float3(0.223,0.191,0.153),fade);
    float3 tar=binder*(0.99+0.36*dust+0.18*wear-0.16*rut+0.78*stone+0.36*mass+0.19*grit);
    tar=tar*(1.0-0.48*pits-0.44*lip)*(1.0-0.68*split)+float3(0.13,0.11,0.084)*quartz;
    const float2 uv=p*0.48;
    const float4 sod=quenchTexture1.SampleGrad(quenchSampler1,frac(uv),ddx(uv),ddy(uv));
    const float path=smoothstep(0.12,0.81,i.color.g+0.21*wear+0.14*grit);
    const float grass=(1.0-0.94*path)*smoothstep(0.18,1.42,edge+1.23*wear+0.68*grit+0.86*dust+0.81*(sod.a-0.49));
    const float3 turf=lerp(float3(0.071,0.109,0.026),float3(0.24,0.189,0.072),saturate(sod.b+wear*0.55));
    const float3 gravel=float3(0.397,0.337,0.244)*max(0.16,0.92+1.23*mass+0.88*stone+0.53*grit+0.56*dust);
    const float3 verge=lerp(gravel*(1.0-0.23*path),turf*max(0.26,0.29+1.46*sod.a+0.32*grit),grass);
    // Patches of fresh binder and a line of loose screenings around the repair.
    const float field=0.68*valueNoise(p*float2(0.63,0.39)+0.16*wear)+0.21*valueNoise(p*2.35)
                      +0.11*valueNoise(p*9.41)+0.09*wear+0.076*grit+0.032*stone;
    const float patch=smoothstep(0.729,0.817+w*0.23,field);
    const float seal=(1.0-smoothstep(0.0,0.029+w*0.21,abs(field-0.77)))*sandShows(0.29,w);
    tar=lerp(tar,float3(0.132,0.116,0.098)*(0.91+0.73*stone+0.52*mass+0.21*grit),patch*0.65);
    tar*=1.0-0.19*seal;
    s.albedo=lerp(tar,verge,shoulder);
    s.roughness=lerp(0.79+0.13*stone-0.13*rut,0.94,shoulder);
    s.occlusion*=1.0-0.41*lip-0.33*split;
    aggregateNormal(s,((fine.rg-0.5)*1.31+float2(0.88*rocks.r-0.47*rocks.g-0.205,
        0.88*rocks.g+0.47*rocks.r-0.675)*(0.62+0.85*shoulder))*(1.0-0.51*grass),float3(1,0,0),float3(0,0,1));
    height=0.0025*stone+0.009*shoulder*mass+0.014*grass*sod.r-0.006*split-0.009*lip-0.006*pits+
           (1.0-shoulder)*(0.004*patch-0.005*seal);
}

QuenchSurface masonry(QuenchSurface s, QuenchSurfaceInput i) {
    // Slot 2 packs road data in world coordinates, not tangent-space XYZ.
    s.normal=i.normal;
    const float3 p=i.world;
    const float3 n=abs(i.normal);
    const float2 st=n.y>0.6?p.xz:float2(n.x>n.z?p.z:p.x,p.y);
    const float w=length(fwidth(st));
    const float wash=valueNoise(st*float2(2.6,0.55))-0.5;
    const float stain=valueNoise(st*0.68)-0.5;
    const float grit=(valueNoise(st*37.0)-0.5)*sandShows(0.068,w);
    const float wet=1.0-smoothstep(0.04,0.93,p.y+wash*0.27+grit*0.23);
    s.albedo*=(0.95+0.27*stain+0.15*wash+0.33*grit)*(1.0-0.73*wet);
    s.roughness=0.77+0.16*stain-0.34*wet;
    // Road pools below the cantilevered arms on the utility poles.
    if (i.custom.x>0.0 && p.y<1.96 && p.z<120.0 && n.y>0.96) {
        const float2 uv=islandUV(p.xz);
        const float lamp=1.0-quenchTexture3.SampleLevel(quenchSampler3,uv,0.0).a;
        if(all(uv>0.0) && all(uv<1.0))
            s.emissive+=float3(1.0,0.641,0.29)*lamp*s.albedo*1.58;
    }
    float height=0.002*grit;
    // Opaque finish tags match Waterfront::Finish. A board, a slab and a
    // metal sheet can have the same normal but very different highlights.
    const int finish = int(round(8.0*i.color.a));
    s.opacity=1.0;
    if (finish == 27) {
        bankFinish(s,i,w,grit,height);
        // Share the avenue mix at the flat end of the ramp.
        if (i.color.r < 1.0 && i.uv.x < 0.18) {
            QuenchSurface mouth=s;
            mouth.normal=i.normal;
            mouth.albedo=0.087*(0.95+0.27*stain+0.15*wash+0.33*grit)*(1.0-0.73*wet);
            float relief=0.002*grit;
            pavingFinish(mouth,p.xz,float2(i.uv.x*1.05,8.0),w,wash,stain,grit,relief);
            const float join=smoothstep(0.0,1.0,i.color.r+smoothstep(-0.02,0.18,i.uv.x));
            s.albedo=lerp(mouth.albedo,s.albedo,join);
            s.roughness=lerp(mouth.roughness,s.roughness,join);
            s.normal=normalize(lerp(mouth.normal,s.normal,join));
            height=lerp(relief,height,join);
        }
    } else if (finish == 1) {
        const float2 wood = n.y>0.6 ? p.xz : st.yx;
        const float fibre = valueNoise(wood*float2(2.1,74.0)+wash*1.1)-0.5;
        const float split = valueNoise(wood*float2(0.64,23.0)+stain)-0.5;
        const float worn = smoothstep(0.13,0.44,stain+0.29*fibre)*(1.0-wet);
        const float damp = 1.0-smoothstep(0.11,0.57,p.y+wash*0.13);
        s.albedo = lerp(s.albedo,float3(0.38,0.333,0.286),worn*0.5);
        s.albedo *= (0.95+0.39*fibre*sandShows(0.046,w)+0.36*split*sandShows(0.17,w)) *
                    lerp(float3(1,1,1),float3(0.29,0.41,0.32),damp);
        s.roughness=0.78+0.12*split-0.44*damp;
        height+=0.003*fibre+0.005*split;
    } else if (finish == 10) {
        const float chips=(valueNoise(st*float2(19.0,32.0)+wash*3.1)-0.5)*sandShows(0.09,w);
        s.albedo*=0.86+0.65*chips+0.53*grit+0.47*stain;
        s.roughness=0.94;
        height+=0.012*chips+0.009*grit;
    } else if (finish == 2 || finish == 30) {
        const float axis=finish==30 ? i.uv.x : (n.x>n.z?p.z:p.x)/0.42;
        const float seam = abs(frac(axis+0.5)-0.5);
        const float rib = (1.0-smoothstep(0.019,0.081,seam))*sandShows(0.41,w);
        const float sheet = hash12(float2(floor(axis),n.x>n.z?1.0:0.0))-0.5;
        const float salt=smoothstep(0.08,0.47,stain+0.31*wash);
        const float run = finish==30 ? i.uv.y : (n.x>n.z ? p.x : p.z);
        const float runoff = valueNoise(float2(axis*2.7+0.18*wash,run*0.48))-0.5;
        const float oxide = smoothstep(0.18,0.48,runoff+0.22*grit-0.22*sheet);
        s.albedo=lerp(s.albedo,float3(0.22,0.122,0.072),oxide*0.32);
        s.albedo*=1.02+0.17*sheet-0.23*rib+0.24*salt+0.28*runoff;
        s.metallic=0.19;
        s.roughness=0.39+0.18*salt+0.09*sheet+0.22*oxide;
        height+=(finish==30 ? 0.001 : 0.021)*rib;
    } else if (finish == 3) {
        const float u=frac(st.y*5.7);
        const float reveal=smoothstep(0.83,0.99,u)*sandShows(0.32,w);
        const float chalk=valueNoise(st*float2(4.6,0.68));
        const float streak = valueNoise(st*float2(7.5,0.46)+0.085*wash);
        const float worn = smoothstep(0.64,0.83,0.65*streak+0.35*chalk+0.18*grit);
        s.albedo=lerp(s.albedo,float3(0.239,0.151,0.091),0.44*worn);
        // The bottom of a lap catches dirt. A worn board bleaches along
        // the grain, with a damp band under the eave and at each sill.
        const float course=floor(st.y*5.7);
        const float board=hash12(float2(course,floor(st.x*0.23+frac(course*0.39))))-0.5;
        const float fibre=valueNoise(st*float2(1.7,62.0)+board*11.0+wash*0.82)-0.5;
        const float rim=min(i.uv.y,1.0-i.uv.y);
        const float run=exp(-max(0.0,rim)*7.0)*(0.18+0.47*streak);
        s.albedo*=0.92+0.26*chalk-0.42*reveal-0.34*worn-run+0.136*board+0.24*fibre*sandShows(0.082,w);
        const float lip = smoothstep(0.31,0.5,abs(u-0.5));
        const float flake = smoothstep(0.51,0.67,0.42*lip+0.26*streak+0.58*fibre+0.49*grit+0.19*stain)
                            *sandShows(0.14,w);
        s.albedo = lerp(s.albedo,float3(0.174,0.093,0.046)*(1.0+grit),flake);
        s.roughness=0.68+0.19*worn+0.12*streak+0.1*flake;
        height-=0.002*flake;
        height+=(0.011*(u-reveal)+0.002*fibre)*sandShows(0.32,w);
    } else if (finish == 9) {
        // Split cedar shakes. Each course laps the one below it. Narrow
        // runnels follow the fall of the roof across many short pieces.
        const float2 plane=n.x>n.z?p.zx:p.xz;
        const float row=p.y*10.4;
        const float offset=hash12(float2(floor(row),3.7));
        const float along=plane.x*4.77+offset+0.031*wash;
        const float piece=hash12(float2(floor(along),floor(row)))-0.5;
        const float grain=valueNoise(plane*float2(48.0,2.1)+wash*0.45)-0.5;
        const float runoff=valueNoise(plane*float2(4.1,0.46)+stain*0.29)-0.5;
        const float moss=smoothstep(0.11,0.51,runoff+0.52*stain+0.28*grain);
        const float split=smoothstep(0.41,0.5,abs(frac(along)-0.5));
        const float lip=smoothstep(0.72,1.0,frac(row)+0.14*piece+0.056*grain);
        const float visible=sandShows(0.28,w);
        s.albedo=lerp(s.albedo,float3(0.154,0.14,0.126),0.29+0.36*wash);
        s.albedo*=1.02+0.47*runoff-0.33*moss+visible*(0.39*piece-0.24*split-0.33*lip+0.29*grain);
        s.roughness=0.86+0.12*grain;
        height+=visible*(0.014*frac(row)-0.012*lip-0.007*split+0.005*grain);
    } else if (finish == 5) {
        s.albedo*=0.95+0.12*wash;
        s.roughness=0.93;
    } else if (finish == 6) {
        const float streak=valueNoise(st*float2(6.7,0.61));
        const float tide=p.y+0.13*wash+0.09*grit+0.14*stain;
        const float algae=1.0-smoothstep(0.07,0.59,tide-0.22*streak);
        const float salt=exp(-abs(tide-0.71)*8.0);
        const float drip=exp(-abs(p.y-2.11)*2.65)*streak;
        s.albedo=lerp(s.albedo,float3(0.038,0.046,0.021)*(0.6+streak),algae*0.92);
        s.albedo*=(1.0+0.41*salt-0.44*drip-0.13*streak);
        s.occlusion=0.97-0.42*algae-0.25*drip;
        const float aggregate = valueNoise(st*13.7+wash*1.27)-0.5;
        const float pore = smoothstep(0.23,0.43,aggregate+0.72*grit+0.19*stain)*sandShows(0.16,w);
        const float scale = smoothstep(-0.05,0.32,aggregate+grit+0.35*wash)*salt;
        const float moss = smoothstep(0.25,0.66,streak+aggregate*0.69+grit)*algae;
        s.albedo = lerp(s.albedo,float3(0.087,0.095,0.026)*(0.65+0.76*streak),moss);
        s.albedo = lerp(s.albedo,float3(0.51,0.46,0.37),scale*0.52);
        s.albedo *= (0.95+0.38*aggregate-0.62*pore+0.24*wash);
        s.roughness = lerp(0.87,0.36,wet)+0.085*grit;
        height+=0.006*algae*streak-0.012*pore+0.009*scale+0.006*aggregate;
    } else if (finish == 21) {
        s.emissive+=i.custom.x*i.color.rgb*float3(1.35,1.08,0.86);
        s.roughness=0.28;
    } else if (finish == 20) {
        // Local fill confined to the cafe counter and shelving. Do not spend
        // four of the scene's point lights or illuminate the wall behind them.
        const float dx=abs(abs(i.uv.x)-1.0)*2.14-0.65;
        const float3 offset=float3(dx,p.y-3.90,i.uv.y-0.783);
        const float shade=1.0-smoothstep(-0.19,0.31,offset.y);
        const float pool=shade/(0.76+dot(offset,offset));
        s.emissive+=float3(1.0,0.624,0.32)*s.albedo*(0.096+1.19*pool);
        s.roughness=0.52;
    } else if (finish == 17) {
        const float4 stone = roadSample(p.xz*1.24);
        const float lateral = abs(p.x+12.5);
        const float track = 1.0-smoothstep(0.06,0.32,abs(lateral-0.91+0.07*wash));
        const float sand = smoothstep(1.38,1.94,lateral+0.24*grit+0.21*wash);
        const float joint = abs(frac((p.z+79.0)*0.43+0.5)-0.5);
        const float seam = (1.0-smoothstep(0.001,0.006+w*0.42,joint))*sandShows(0.18,w);
        const float crack = fractureDepth(p.xz*1.38+2.67,stain,grit)*sandShows(0.26,w);
        s.albedo = lerp(s.albedo, float3(0.254,0.174,0.077),sand)*(0.86+0.39*wash+0.51*(stone.b-0.39)-0.21*track);
        s.albedo *= (1.0-0.63*crack)*(1.0-0.54*seam);
        s.roughness=0.87-0.12*track;
        aggregateNormal(s,1.16*(stone.rg-0.5),float3(1,0,0),float3(0,0,1));
        height=0.002*grit-0.008*crack-0.004*seam;
    } else if (finish == 16) {
        const float4 stone=roadSample(p.xz*0.52);
        const float ballast=stone.b-0.44;
        const float compacted=valueNoise(p.xz*float2(0.39,1.87)+wash*0.32);
        const float chalk=smoothstep(0.14,0.65,0.45*grit+0.38*stain+0.66*ballast+0.57*compacted);
        s.albedo=lerp(s.albedo,float3(0.458,0.387,0.304),chalk)*(0.87+0.54*grit+0.76*ballast);
        aggregateNormal(s,1.65*(stone.rg-0.5),float3(1,0,0),float3(0,0,1));
        s.roughness=0.86;
        height=0.004*ballast+0.004*grit;
    } else if (finish == 15) {
        const float pits = (valueNoise(st*190.0)-0.5)*sandShows(0.023,w);
        const float foot = 1.0-smoothstep(1.81,1.98,p.y+grit*0.04);
        const float rust = smoothstep(0.19,0.43,grit+0.68*pits+0.24*wash+0.17*foot);
        s.albedo = lerp(s.albedo,float3(0.108,0.051,0.022),rust)*(0.97+0.42*pits-0.27*foot);
        s.metallic = 0.26+0.23*rust;
        s.roughness=0.36+0.38*rust+0.14*foot;
        height=0.0007*pits-0.0016*rust;
    } else if (finish == 14) {
        s.normal=normalize(i.normal+float3(0,0.83,0));
        s.roughness=0.84;
        height=0.0;
    } else if (finish == 13) {
        const float4 shingle = roadSample(p.xz*1.13);
        const float chalk = smoothstep(-0.1,0.36,stain+0.67*wash+0.41*grit);
        const float2 bladeUV = p.xz*0.93;
        const float4 blade = quenchTexture1.SampleGrad(quenchSampler1,frac(bladeUV),ddx(bladeUV),ddy(bladeUV));
        const float growth = (1.0-smoothstep(0.003,0.099,p.y-1.65+0.08*grit+0.065*wash-0.09*(blade.a-0.5)))*smoothstep(0.81,0.94,n.y);
        const float3 hay = lerp(float3(0.065,0.092,0.021),float3(0.207,0.166,0.061),blade.b);
        s.albedo = lerp(s.albedo,float3(0.36,0.281,0.176),chalk*0.62)*(0.54+shingle.b+0.39*grit);
        s.albedo = lerp(s.albedo,hay*(0.39+blade.a),growth);
        s.occlusion *= 0.87+0.13*wash;
        s.roughness=0.93;
        height = 0.0019*grit+0.003*growth*blade.r;
        aggregateNormal(s,0.78*(shingle.rg-0.5),float3(1,0,0),float3(0,0,1));
    } else if (finish == 12) {
        const float pits = (valueNoise(st*202.0)-0.5)*sandShows(0.013,w);
        const float rust = smoothstep(0.09,0.44,grit+0.54*wash+0.38*pits);
        s.albedo *= float3(1.0,1.0-0.47*rust,1.0-0.65*rust)*(0.91+0.75*pits+0.46*grit);
        s.roughness = 0.64+0.17*rust;
        s.metallic = 0.45*(1.0-rust);
        height += 0.0015*pits;
    } else if (finish == 25) {
        // Salt bloom and fine pitting on cast housings.
        const float pits=(stoneNoise(260.0*p)-0.5)*sandShows(0.016,w);
        const float patina=smoothstep(0.46,0.78,stoneNoise(p*21.0)+0.33*pits+0.16*grit);
        s.albedo*=float3(1.0-0.18*patina,1.0-0.12*patina,1.0-0.053*patina)*(1.03+0.36*pits);
        s.metallic=0.59-0.34*patina;
        s.roughness=0.29+0.25*patina+0.09*pits;
        height=0.00052*pits-0.00024*patina;
    } else if (finish == 7) {
        s.roughness=0.47+0.13*stain;
    } else if (abs(i.color.a-0.5)<0.01) {
        // Clipped lawns on the paved garden lots use the same blade atlas as the dunes.
        const float2 uv = st*0.34;
        const float4 blade = quenchTexture1.SampleGrad(quenchSampler1,frac(uv),ddx(uv),ddy(uv));
        s.albedo = lerp(s.albedo,float3(0.26,0.19,0.081),saturate(0.59*blade.b+0.38*stain)) *
                   (0.25+1.23*blade.a+0.21*wash);
        s.opacity=1.0;
        height += 0.014*blade.r;
    } else if(finish==28 || finish==29 || (i.color.a<0.01 && n.y>0.999)){
        // Avenue strips carry signed centre offset and half width. Derive
        // distance to the closer kerb after interpolation across both lanes.
        // The radius matches Waterfront::turnRadius.
        const float2 roadUV=finish==29?float2(2.4-length(i.uv),8.0):finish==28?float2(abs(i.uv.x)-i.uv.y,8.0):i.uv;
        pavingFinish(s,p.xz,roadUV,w,wash,stain,grit,height);
    } else if (finish == 11) {
        // Slabs, the cap and the exposed riser share their expansion joints.
        const float cell = i.uv.y / 1.42;
        const float groove = abs(frac(cell+0.5)-0.5)*1.42;
        const float joint = min(groove,abs(i.uv.x-0.19));
        const float seam = (1.0-smoothstep(0.002,0.012+w,joint+0.005*grit))*sandShows(0.11,w);
        const float4 stone = roadSample(st*1.44);
        const float sand = stone.b-0.43;
        const float breakage = smoothstep(0.05,0.43,0.48*wash+0.67*grit+0.49*stain+0.39*sand);
        const float missing = breakage*(1.0-smoothstep(0.01,0.099,joint));
        const float crack = fractureDepth(p.xz*1.17+2.6,stain,grit)*sandShows(0.16,w)*(0.43+0.57*breakage);
        const float gritBand = smoothstep(0.76,1.19,i.uv.x+0.19*wash+0.11*grit);
        s.albedo *= (0.95+0.16*stain-0.12*gritBand);
        const float scuff = (1.0-smoothstep(0.04,0.177,i.uv.x))*
                            (1.0-smoothstep(0.39,0.88,n.y))*smoothstep(0.09,0.28,n.y);
        s.albedo=lerp(s.albedo,float3(0.21,0.184,0.151)*(0.8+1.23*sand+0.44*grit),scuff);
        const float erosion = max(crack,missing);
        s.albedo *= (1.0-0.64*erosion)*(0.98+0.42*sand+0.29*wash);
        s.occlusion *= 1.0-0.32*erosion;
        height -= 0.007*erosion;
        aggregateNormal(s,(stone.rg-0.5)*(0.83+0.78*breakage),
                        (n.y>0.6 || n.z>=n.x) ? float3(1,0,0) : float3(0,0,1),
                        n.y>0.6 ? float3(0,0,1) : float3(0,1,0));
        const float pore = smoothstep(0.23,0.47,sand+0.37*grit);
        const float low = 1.0-smoothstep(1.689,1.781,p.y+0.03*grit+0.022*wash);
        const float rim = 1.0-smoothstep(0.0,0.24,i.uv.x);
        const float dirt = smoothstep(0.97,1.22,i.uv.x+0.16*grit+0.21*wash+0.12*sand);
        s.albedo = lerp(s.albedo,float3(0.19,0.136,0.061)*(0.79+0.68*sand+0.48*grit),dirt);
        const float salt = valueNoise(p.xz*6.2+grit*0.28)-0.5;
        s.albedo *= (0.91+0.17*hash12(float2(floor(cell),8.7))+0.28*sand+0.24*salt-0.32*pore)*
                    (1.0-0.38*low-0.52*seam-0.13*rim);
        // Dark sediment where rain drains off the casting and settles in slab joints.
        const float foot = min(length(p.xz-float2(-16.2,-78.18)),length(p.xz-float2(7.18,-57.2)));
        const float dirtRing = 1.0-smoothstep(0.166,0.284,foot+0.048*grit+0.021*sand);
        s.albedo *= lerp(float3(1,1,1),float3(0.47,0.32,0.24),dirtRing);
        s.occlusion *= (1.0-0.4*low-0.34*seam)*(1.0-0.65*dirtRing);
        height += 0.001*sand-0.002*pore-0.005*seam;
    } else if(n.y>0.78 && n.y<0.999 && p.y<1.8) {
        // Rough sand between the stones on the sloping bank.
        s.albedo *= (0.62+0.28*stain+0.38*grit+0.31*wash);
        height += 0.031*stain+0.015*grit;
    } else if(n.y>0.78 && n.y<0.999){
        // Clay barrel tiles with staggered overlaps and salt bleaching.
        const float2 tile=float2(n.x>n.z?p.z:p.x, p.y)*float2(4.65,8.35);
        const float row=floor(tile.y);
        const float arch=0.5+0.5*cos(6.2831853*tile.x);
        const float lip=smoothstep(0.71,0.99,frac(tile.y));
        const float visible=sandShows(0.25,w);
        const float fired=hash12(float2(floor(tile.x+0.5),row))-0.5;
        s.albedo*=0.93+visible*(0.39*fired+0.23*arch-0.39*lip);
        height+=visible*(0.026*arch-0.009*lip);
    } else if(n.y>0.999){
        const float2 slab = st*float2(0.86,1.64);
        const float2 d=abs(frac(slab)-0.5);
        const float grout=smoothstep(0.472,0.5,max(d.x,d.y))*sandShows(0.9,w);
        s.albedo*=0.94+0.12*hash12(floor(slab))-0.31*grout;
        height-=0.007*grout;
    } else {
        const float edge=min(i.uv.y,1.0-i.uv.y);
        const float runoff=valueNoise(st*float2(13.4,1.28));
        s.albedo*=1.0-0.31*exp(-edge*8.0)*runoff;
        s.occlusion=0.49+0.5*smoothstep(0.0,0.18,edge);
        if(p.y<2.1) {
            const float2 block = st*float2(0.72,2.1);
            const float2 d=abs(frac(block+float2(0.5*floor(block.y),0))-0.5);
            const float mortar=smoothstep(0.472,0.5,max(d.x,d.y))*sandShows(0.68,w);
            s.albedo*=1.0-0.23*mortar;
            height-=0.009*mortar;
        }
    }
    const float shade = islandShade(p);
    s.occlusion *= shade;
    s.albedo *= lerp(1.0,shade,0.22);
    return relief(s,p,height);
}

// The headland light. World-space deposits cross the paint courses. Water runs from
// the gallery brackets and the exposed shoulders on the window surrounds.
QuenchSurface lightStation(QuenchSurface s, QuenchSurfaceInput i, float material) {
    if (material > 8.5) {
        s.roughness=0.47;
        s.metallic=0.39;
        return s;
    }
    if (material > 7.5) {
        const float3 p=i.world-i.custom.xyz;
        const float2 st=abs(i.normal.y)>0.58 ? p.xz : float2(abs(i.normal.x)>0.5 ? p.z : p.x,p.y);
        const float pixel=length(fwidth(st));
        const float wash=valueNoise(st*float2(2.4,1.27));
        const float ridge=valueNoise(st*float2(61,3.1)+wash*0.9)-0.5;
        const float grain=ridge*sandShows(0.043,pixel);
        const float split=stoneNoise(p*float3(14,3.4,14));
        const float damp=1.0-smoothstep(0.02,1.24,p.y+wash*0.31);
        const float lower=exp(-abs(p.y-2.85)*3.1);
        const float bare=smoothstep(0.63,0.84,0.49*split+0.51*wash+0.62*grain+0.17*lower);
        const float paint=smoothstep(0.047,0.113,s.albedo.g-s.albedo.r);
        const float glass=1.0-step(0.028,s.albedo.r);
        const float cut=abs(frac(st.x/0.19)-0.5);
        const float joint=paint*(1.0-smoothstep(0.0,0.08,cut))*sandShows(0.14,pixel);
        const float nail=exp(-abs(p.y-5.67)*2.9)*joint;
        const float3 wood=lerp(s.albedo,float3(0.251,0.189,0.123),paint*bare);
        s.albedo=wood*(0.72+0.25*wash+0.23*split+0.44*grain)*(1.0-0.6*damp-0.29*lower)*(1.0-0.52*joint-0.34*nail);
        s.roughness=lerp(0.72+0.18*wash,0.18,glass);
        s.occlusion=0.95-0.42*exp(-abs(p.y-2.57)*2.1)-0.31*damp;
        s.emissive=i.custom.w*glass*float3(0.73,0.347,0.108)*(0.51+0.36*wash)*step(0.0,p.x);
        return relief(s,i.world,0.0024*grain+0.003*split-0.003*bare-0.005*joint);
    }
    if (material > 6.5) {
        const float reach = i.uv.x;
        const float chord = saturate(dot(i.normal,i.view));
        const float haze = valueNoise(float2(reach*0.11, i.world.y*0.63) + quenchFrame.cameraPos.w*0.09);
        s.albedo = float3(0,0,0);
        s.emissive = float3(1.0,0.83,0.59);
        s.opacity = (0.142 + 0.08*haze) * pow(chord,2.3) * exp(-0.026*reach) *
                    (1.0-smoothstep(78.0,142.0,reach)) * quenchClearance(i, quenchMaterial.emissive.w);
        return s;
    }
    if (material > 5.5) {
        const float turn = saturate(dot(i.view,i.custom.xyz));
        const float flute = 0.56 + 0.44 * saturate(dot(i.normal,i.view));
        const float lamp = (1.27 + 2.76 * pow(turn,11.0) + 35.0 * pow(turn,205.0)) * i.custom.w;
        s.emissive = float3(1.0,0.809,0.53) * lamp * flute;
        s.roughness = 0.101;
        s.metallic = 0.41;
        return s;
    }
    if (material > 4.5) {
        const float edge = 1.0-saturate(dot(i.view,i.normal));
        const float salt = valueNoise(float2(i.world.x+i.world.z,i.world.y)*float2(35.0,3.2));
        s.opacity = 0.135 + 0.67*edge*edge + 0.08*salt;
        s.roughness = 0.067 + 0.114*salt;
        s.emissive = quenchFrame.skyAmbient.rgb*float3(0.13,0.19,0.23);
        return s;
    }
    const float3 p = i.world-i.custom.xyz;
    const float pixel = max(length(ddx(p)),length(ddy(p)));
    const float3 n = s.normal;
    const float grain = (stoneNoise(p*74.0)-0.5)*sandShows(0.052,pixel);
    const float salt = stoneNoise(p*1.52);
    const float chips = stoneNoise(p*13.8);
    const float drips = stoneNoise(p*float3(11.0,0.96,11.0));
    const float oxidised = smoothstep(0.53,0.79,0.41*chips+0.29*drips+0.3*salt+0.21*grain);
    if (material > 3.5) {
        const float copper = step(s.albedo.r*1.26,s.albedo.g);
        const float3 stain = lerp(float3(0.174,0.064,0.024),float3(0.147,0.259,0.191),copper);
        s.albedo = lerp(s.albedo,stain,0.82*oxidised) * (0.68+0.51*salt+0.32*grain);
        s.roughness = 0.31+0.41*oxidised+0.12*drips;
        s.metallic = 0.57-0.42*oxidised;
        return relief(s,i.world,0.0025*chips+0.0013*grain);
    }
    const float az = atan2(p.z,p.x);
    const float rivet = abs(frac(az*(12.0/6.2831853)+0.5)-0.5);
    const float rust = exp(-rivet*(15.0+30.0*chips)) * exp(-abs(17.2-p.y)*0.52);
    const float runoff = (0.1+0.9*drips) * (0.19 + 0.81*exp(-abs(17.5-p.y)*0.45));
    const float foot = 1.0-smoothstep(0.4,1.67,p.y+salt*0.63);
    const float flake = smoothstep(0.66,0.8,0.44*chips+0.33*salt+0.23*drips+0.22*grain);
    const float mortar = 1.0-smoothstep(0.0,0.044,abs(frac(p.y*3.67+0.034*chips)-0.5));
    const float seam = mortar * sandShows(0.23,pixel) * (0.073+0.58*foot+0.38*flake);
    s.albedo = lerp(s.albedo,float3(0.34,0.29,0.211),flake);
    s.albedo *= (0.74+0.36*salt+0.21*chips+0.31*grain-0.39*seam) *
                (1.0-0.49*foot-0.37*runoff);
    s.albedo = lerp(s.albedo,float3(0.186,0.075,0.031),rust*(0.38+0.46*drips));
    s.roughness = 0.71+0.17*chips;
    s.occlusion = 1.0-0.52*exp(-abs(p.y-17.39)*2.46)-0.24*foot;
    return relief(s,i.world,0.0032*grain+0.0039*chips-0.007*flake-0.014*seam);
}

// Invert the paint projections in Cruiser.h for details measured in metres.
// The signed UVs still address the bands, hatch script and registration.
float2 enamelMetres(float2 uv) {
    if (uv.x > 0.25)
        return (uv-float2(0.625,0.5))*float2(1.578/0.6875,0.92/0.4375);
    const bool cap = uv.y < 0.105 || uv.y > 0.895;
    const float rim = uv.y < 0.5 ? 0.0625 : 0.9375;
    const float y = cap ? (uv.y-rim)/0.006 : ((uv.y-0.125)/0.48-0.56)*1.21;
    return float2((uv.x-0.125)/0.012,y);
}

#if defined(CRUISER_BOATS)
QuenchSurface marineFinish(QuenchSurface s, QuenchSurfaceInput i, bool teak, float height, float2 state) {
    const bool enamel = !teak && quenchMaterial.params[1].z > 0.5;
    const bool landing = teak && quenchMaterial.params[1].z > 1.5;
    // Narrow mouldings are polished flat. The skin's faint waviness would break up their highlights.
    const bool moulded = enamel && quenchMaterial.params[1].y > 0.5;
    const float2 p = enamel ? enamelMetres(i.uv) : landing ? i.uv*float2(3.6,.94) : i.uv;
    const float pixel = max(length(ddx(p)),length(ddy(p)));
    const float wet = sprayReach(i.local,i.localNormal,quenchMaterial.params[2],boatWet(state.x).x);
    s.opacity = 1.0;
    const float stain = valueNoise(p*float2(6.7,3.8));
    const float water = saturate(wet*(0.78+0.41*stain)+0.29*(1.0-smoothstep(0.15,0.8,height)));
    float grain = 0.0;
    if (quenchMaterial.params[1].z > 0.5) {
        // The sport boat has sealed gelcoat and clean, pre-grained planks.
        // Water still darkens the wood and beads on both finishes.
        s.albedo *= 1.0 - (teak ? 0.22 : 0.055)*water;
        s.roughness = lerp(teak ? 0.42 : 0.17,teak ? 0.216 : 0.116,water);
        [branch] if (landing) {
            // The landing uses one continuous UV chart, including the two rolled
            // corners. Its normal map holds the grain and the recessed caulk.
            const float wood = saturate(s.albedo.g*5.2);
            const float caulk = (1.-smoothstep(.055,.37,wood))*sandShows(.026,pixelAcross(p));
            s.roughness += (.5-wood)*.135 + .08*caulk;
        }
        [branch] if (enamel && !moulded) {
            const float coat = quenchTexture2.Sample(quenchSampler2,p).r;
            const float peel = clamp(6.5*(coat-0.963),-0.5,0.5)*sandShows(0.038,pixel);
            s.albedo *= 1.0 + 0.52*(coat-0.963);
            s.roughness += 0.038*peel + 0.023*(stain-0.5);
            grain = 0.00017*peel;
        }
        [branch] if (moulded) {
            // From about ten metres the nose of the dark trim is two or three pixels high. A bright line beside its lip
            // would break up into steps there, so the trim turns to satin and stays dark.
            const float afar = smoothstep(0.0032,0.0076,pixel)*(1.0-smoothstep(0.03,0.12,s.albedo.g));
            s.coat *= 1.0 - 0.75*afar;
            s.roughness = lerp(s.roughness,0.58,afar);
        }
    } else {
        const float scuff = smoothstep(0.71,0.89,valueNoise(p*float2(34.0,265.0)+stain))*sandShows(0.006,pixel);
        s.albedo *= (1.0+0.046*scuff-0.064*water);
        s.roughness = lerp(0.21,0.116,water)+0.064*scuff+0.046*(stain-0.5);
    }
    s = relief(s,i.world,grain);
    // Seas run over the Sport Cruiser at hand (WaterSection::wetSport).
    [branch] if (quenchMaterial.params[1].z > 0.5) {
        boatExpress = true;
        const float2 seas = seasOf(teak ? quenchMaterial.params[1].y : quenchMaterial.params[0].y);
        boatSea(s,i,teak ? WATER_SOAKS : WATER_BEADS,quenchMaterial.params[2],float4(seas.x,state,seas.y));
    }
    // The planks have their film above. Drops stand on the enamel only.
    if (!teak) boatWater(s,i,WATER_BEADS,quenchMaterial.params[2],state);
    boatMirror = boatGloss(s);
    return s;
}
#endif

// The same gravel bed crosses the swash line. Use the island's aggregate
// slopes and pigment at two sizes, without the road tile's fracture channel.
QuenchSurface cayShingle(QuenchSurface s, float2 p, float h, float w) {
    const float wash = smoothstep(-2.6,-1.15,h)*(1.0-smoothstep(-0.15,0.22,h));
    [branch] if (wash <= 0.0) return s;
    const float drift = valueNoise(p*0.17+2.17);
    const float field = valueNoise(p*0.39+drift*1.6);
    const float shoal = smoothstep(0.39,0.76,0.51*drift+0.49*field+0.25*(valueNoise(p*1.18)-0.5));
    // Keep broad lanes of clean sand. Small grains collect between larger
    // pieces and carry a muted olive tint below the water.
    const float wet = smoothstep(-0.08,0.65,-h);
    const float mass = wash*shoal;
    const float3 silt = lerp(float3(0.34,0.285,0.209),float3(0.16,0.226,0.146),wet);
    s.albedo = lerp(s.albedo,silt*(0.68+0.54*field),mass*(0.22+0.36*wet));
    const float detail = sandShows(0.46,w);
    [branch] if (detail > 0.0) {
        const float4 cobble = roadSample(p/32.0);
        const float2 fineUV = float2(0.8*p.x+0.6*p.y,0.8*p.y-0.6*p.x)/9.3;
        const float4 small = roadSample(fineUV);
        const float2 face = cobble.rg-0.5;
        const float2 grit = small.rg-0.5;
        const float coarse = smoothstep(0.43,0.62,cobble.b+0.24*length(face))*(0.28+0.72*wet);
        const float fine = smoothstep(0.41,0.64,small.b+0.21*length(grit))*sandShows(0.14,w);
        const float2 tilt = lerp(float2(0.8*grit.x-0.6*grit.y,0.6*grit.x+0.8*grit.y)*fine,face,coarse);
        const float tint = lerp(small.b,cobble.b,coarse);
        const float3 stone = lerp(float3(0.055,0.056,0.042),float3(0.44,0.41,0.31),
                                  smoothstep(0.53,0.93,tint+0.13*(field-0.5)));
        const float amount = detail*wash*smoothstep(0.07,0.72,shoal)*max(coarse,0.81*fine);
        s.albedo = lerp(s.albedo,stone*clamp(0.87+dot(tilt,float2(1.2,-1.5)),0.34,1.34),amount);
        s.occlusion *= 1.0-0.27*amount;
        aggregateNormal(s,tilt*(1.9*amount),float3(1,0,0),float3(0,0,1));
    }
    return s;
}

// A reef's canopy from above: rounded heads of many sizes, crowded against each other. x: how much light reaches the
// point between them, y: a number for each head, zw: the slope of its dome.
float4 reefCanopy(float2 p) {
    const float2 cell = floor(p);
    float near = 1.0, number = 0.0;
    float2 slope = 0.0;
    [loop] for (int k=0; k<9; ++k) {
        const float2 q = cell+float2(k%3-1,k/3-1);
        const float a = hash12(q+3.7), b = hash12(q.yx+19.1);
        const float radius = 0.43+0.42*frac(7.3*a+3.1*b);
        const float2 d = p-q-0.12-0.76*float2(a,b);
        const float far = dot(d,d)/(radius*radius);
        if (far < near) {
            near = far;
            number = frac(13.7*a+5.9*b);
            slope = d/radius;
        }
    }
    return float4(1.0-near,number,slope);
}

// Short path for submerged terrain. Use the existing cover channels for the
// lagoon and the shelf, keeping the soft meadow out of the hard reef.
QuenchSurface seaBed(QuenchSurface s, QuenchSurfaceInput i, float depth, float w, float grass) {
    const float2 xz = i.world.xz;
    const float shelf = smoothstep(68.0,148.0,xz.y);
    const float warp = valueNoise(xz*0.19)-0.5;
    const float2 q = xz+float2(2.2,-1.7)*warp;
    const float head = valueNoise(q*0.68);
    const float lace = valueNoise(q*0.27)+0.33*(head-0.5);
    const float hard = 1.0-i.color.a;
    const float reef = smoothstep(0.055,0.54,hard*(0.62+0.78*lace)+0.24*(head-0.5))*smoothstep(0.01,0.11,hard);
    const float3 sandBed = float3(0.65,0.57,0.42)*(0.82+0.29*lace+0.09*head);
    const float3 polyps = lerp(float3(0.048,0.073,0.046),float3(0.29,0.164,0.089),smoothstep(0.38,0.88,head));
    const float flat = smoothstep(0.93,0.996,i.normal.y);
    const float band = smoothstep(0.41,1.22,depth)*(1.0-smoothstep(4.4,8.0,depth));
    const float meadow = lerp(grass,smoothstep(0.49,0.71,valueNoise(q*0.037+11.7)+0.3*warp),shelf);
    const float clump = meadow*(0.75+0.45*lace)+0.39*(head-0.5);
    const bool cay = quenchMaterial.params[2].w > 0.5;
    const float growth = flat*band*smoothstep(0.12,0.83,clump);
    const float blade = (valueNoise(q*float2(12.0,4.0)+head)-0.5)*sandShows(0.24,w);
    const float3 leaf = lerp(float3(0.021,0.056,0.039),float3(0.12,0.151,0.054),lace)*(1.0+0.8*blade);
#if defined(CRUISER_CAY)
    // Tern's two submerged survey channels are hard bottom and seagrass.
    // Only the small-scale breakup lives in the shader. Keep the tidal
    // channels open all the way through the bed, including the deep fans.
    if (quenchMaterial.params[2].x > 0.5) {
        const float shoal = smoothstep(0.20,0.62,depth);
        const float stone = smoothstep(0.07,0.86,i.uv.x+(lace-0.5)*0.43+(head-0.5)*0.19);
        const float meadowCover = smoothstep(0.12,0.85,i.uv.y+(head-0.5)*0.5);
        const float3 benthos = lerp(lerp(s.albedo,leaf,0.83*meadowCover),polyps,0.81*stone);
        s.albedo = lerp(s.albedo,benthos,shoal);
        s.occlusion *= 1.0 - shoal*max(0.29*stone,0.26*meadowCover);
        return s;
    }
#endif
    const float3 ground = s.albedo;
    const float3 sand = lerp(ground,sandBed,shelf);
    const float fade = smoothstep(0.2,0.56,depth);
    // Sand drifts and narrower current-aligned channels follow the same
    // direction across the outer cays and the lagoon.
    const float2 flow = float2(0.81*q.x+0.59*q.y,0.81*q.y-0.59*q.x);
    const float drift = valueNoise(flow*float2(0.056,0.115)+warp*0.67)-0.5;
    const float bar = valueNoise(flow*float2(0.113,0.36)+drift*1.7)-0.5;
    const float patch = drift*1.65+bar*0.82+(lace-0.5)*0.43;
    if (cay) {
        const float edge = depth - i.uv.y*2.35 + patch*1.25 + warp*0.52;
        const float strand = smoothstep(0.12,1.48,edge);
        const float gap = smoothstep(-0.15,0.64,patch+0.24*(head-0.5));
        const float3 substrate = lerp(sand,leaf,0.97*max(0.81*strand*(1.0-smoothstep(3.2,5.5,depth)),growth));
        const float3 colony = lerp(substrate,polyps,reef);
        const float3 bottom = lerp(colony,sandBed,hard*(0.12+0.78*gap));
        const float3 shallows = lerp(s.albedo,float3(0.47,0.55,0.39),smoothstep(0.2,1.3,depth));
        s.albedo = lerp(s.albedo,lerp(shallows,bottom,strand),fade);
        s.occlusion *= 1.0-strand*lerp(0.22*growth,0.28,reef);
    } else {
        const float grassCover = growth*(1.0-smoothstep(0.01,0.18,hard));
        // The ground's colours hold the reef's outline at a metre's step. Break it into lobes with clean edges.
        const float charted = 1.0-smoothstep(560.0,620.0,max(abs(xz.x),abs(xz.y)));
        const float ledge = max(1.0-smoothstep(0.14,0.46,ground.g),0.0)*charted;
        const float ragged = 0.3*(head-0.5)+0.34*(valueNoise(xz*1.45+7.0)-0.5)*sandShows(0.7,w);
        const float colony = max(smoothstep(0.55,0.74,ledge+ragged),reef*(1.0-charted));
        const float rubble = (1.0-shelf)*band*smoothstep(0.31,0.56,lace+0.7*ragged-0.21)*smoothstep(0.12,0.4,ledge);
        float3 crust = ground*(0.72+0.5*head);
        [branch] if (colony > 0.01) {
            // Small heads fill the crust between the large colonies. Past the size of a pixel their mean remains.
            const float shown = sandShows(0.95,w);
            const float4 canopy = reefCanopy(xz*0.93+0.5*warp);
            const float shallow = 1.0-smoothstep(1.8,3.9,depth);
            const float3 tan = lerp(float3(0.128,0.102,0.047),float3(0.31,0.197,0.074),shallow);
            const float3 olive = lerp(float3(0.052,0.061,0.027),float3(0.135,0.122,0.046),shallow);
            const float3 coat = lerp(olive,tan,smoothstep(0.35,0.8,canopy.y))*(0.72+0.62*frac(canopy.y*9.0));
            const float lit = 0.17+0.83*smoothstep(0.0,0.55,canopy.x);
            crust = lerp(0.62*lerp(olive,tan,0.42),coat*lit,shown);
            s.occlusion *= 1.0-0.5*colony*shown*(1.0-smoothstep(0.0,0.42,canopy.x));
            const float2 tilt = canopy.zw*(0.85*colony*shown*step(0.001,canopy.x));
            s.normal = normalize(s.normal+float3(tilt.x,0.0,tilt.y));
        }
        const float3 stones = lerp(sand,polyps,0.72*rubble);
        const float3 bottom = lerp(stones,leaf,0.94*grassCover*(1.0-colony));
        s.albedo = lerp(s.albedo,lerp(bottom,crust,colony),fade);
        s.occlusion *= 1.0-(0.2*rubble+0.22*grassCover)*(1.0-colony);
    }
    return s;
}

// Reflected positions follow the curved glazing in world space. Keep the sky
// reflection for open water. Soften distant silhouettes with the map's mips.
QuenchSurface cruiserGlass(QuenchSurface s, QuenchSurfaceInput i, bool offshore) {
    const float grazing = 1.0-saturate(abs(dot(i.view,s.normal)));
    const float fresnel = 0.043+0.957*pow(grazing,5.0);
    // Seen from the covered cockpit, the reflection is the dark cabin.
    // The outdoor skyline lookup would put the shore behind the driver in the glass.
    if (!offshore && i.custom.w < -0.5) {
        // The panes one steers by are kept clear. The roof's privacy glass dims the sky.
        s.opacity = quenchMaterial.params[1].y > 0.5 ? lerp(s.opacity,0.96,fresnel) : lerp(0.13,0.86,fresnel);
        s.metallic = 0.0;
        // A traced mirror image shows the dash and the seats, faintly, so the bay stays clear. Without one the coat
        // would hold the sky that stands behind the roof.
        s.coat *= (uint(quenchFrame.options.w) & 256u) != 0u ? 0.5 : 0.0;
        return s;
    }
    if (!offshore) s.opacity = lerp(s.opacity,0.985,saturate(fresnel+0.23*grazing*grazing));
    const float3 ray = reflect(-i.view,s.normal);
    float cover = 0.0;
    float3 coast = 0.0;
    float t = 3.0;
    if (offshore && i.world.z < -152.0) {
        if (ray.z<=0.0) return s;
        t=max(t,(-152.0-i.world.z)/ray.z);
    }
    [loop] for (int k=0; k<16; ++k) {
        const float3 p = i.world + t*ray;
        if (p.y < 0.0 || p.y > 32.0 || cover > 0.985) break;
        const float2 uv = (p.xz+float2(192,152))/float2(640,1366);
        if (all(uv>0.0) && all(uv<1.0)) {
            const float4 land = quenchTexture3.SampleLevel(quenchSampler3,uv,clamp(t*0.015-0.42,0.0,2.4));
            const float top = land.a*31.875;
            const float softness = 0.34+0.013*min(t,185.0);
            const float hit = smoothstep(-softness,softness,top-p.y)*saturate(top*2.0);
            const float fade = offshore ? smoothstep(335.0,530.0,t) : smoothstep(95.0,215.0,t);
            const float weight = hit*(1.0-cover)*(1.0-fade);
            coast += land.rgb*weight;
            cover += weight;
        }
        t = offshore ? t+min(17.0,2.2+0.19*t) : t*1.19+2.2;
    }
    const float3 daylight = quenchFrame.skyAmbient.rgb +
        quenchFrame.sunColor.rgb*(0.29*saturate(quenchFrame.sunDir.y)*quenchFrame.sunDir.w/QUENCH_PI);
    if (offshore) {
        const float visibility = (1.0-smoothstep(0.18,0.32,abs(ray.y))) *
                                 (1.0-smoothstep(50.0,75.0,distance(i.world,quenchFrame.cameraPos.xyz)));
        cover *= visibility;
        coast *= visibility;
    }
    s.occlusion *= 1.0-0.88*cover;
    s.emissive += coast*daylight*fresnel*float3(0.81,0.94,1.0);
    return s;
}

// The ceramic print burnt into the inner face of each pane, as on a car's windscreen. U runs in metres from its clean
// edge into the clear opening, V along that edge. Past the edge the print breaks up into five rows of shrinking dots.
QuenchSurface ceramicPrint(QuenchSurface s, QuenchSurfaceInput i) {
    static const float pitch = 0.0032, row = 0.0028, fringe = 5.0*row;
#if QUENCH_SURFACE_HIT
    const float pixel = 0.004;
#else
    const float pixel = max(fwidth(i.uv.x),fwidth(i.uv.y));
#endif
    // The mesh carries these coordinates as far as 20 mm into the opening. Past that ring lies clear glass.
    if (i.uv.x > min(fringe+0.5*pixel,0.0199)) return s;
    // Seen from farther off the rows read as a ramp. Average it over the pixel, so that the edge never sparkles.
    static const float solid = 0.86;
    const float2 span = i.uv.x + float2(-0.5,0.5)*max(pixel,0.0002);
    const float2 inside = saturate(span/fringe);
    const float2 sum = min(span,0.0) + solid*fringe/3.0*(1.0-(1.0-inside)*(1.0-inside)*(1.0-inside));
    float cover = saturate((sum.y-sum.x)/(span.y-span.x));
    const float near = 1.0-smoothstep(0.32,0.80,pixel/pitch);
    [branch] if (near > 0.0) {
        float dots = 1.0-smoothstep(-0.5*pixel,0.5*pixel,i.uv.x);
        const float base = floor(i.uv.x/row);
        for (float k=max(base-1.0,0.0); k<=min(base+1.0,4.0); k+=1.0) {
            const float along = i.uv.y/pitch + 0.5*fmod(k,2.0);
            const float2 d = float2(i.uv.x-(k+0.5)*row,(along-round(along))*pitch);
            const float radius = 0.00150-0.00025*k;
            dots = max(dots,1.0-smoothstep(-0.5*pixel,0.5*pixel,length(d)-radius));
        }
        cover = lerp(cover,dots,near);
    }
    // The clear face lies over the print and keeps its mirror image. Nothing of the cabin comes through.
    const float whole = lerp(s.opacity,1.0,cover);
    s.albedo = (s.albedo*s.opacity*(1.0-cover)+float3(0.0105,0.0115,0.0130)*cover)/max(whole,0.001);
    s.opacity = whole;
    return s;
}

#if !QUENCH_SURFACE_HIT
// Approximate the patch of luminous water just beyond each submerged lamp.
// Use the same light list, range fade and pose as the sea itself.
float3 lampWash(QuenchSurfaceInput i, float2 outward, float level) {
    float3 sum = 0.0;
    const uint3 tile = quenchLightTile(i.pixel);
    for (int k = 0; k < int(quenchLights.count.x); ++k) {
        if (!quenchLightInTile(tile,k)) continue;
        const LocalLight lamp = quenchLights.lights[k];
        if (int(lamp.color.w)!=2 || lamp.positionRange.y>=level) continue;
        const float2 d = lamp.positionRange.xz - i.world.xz;
        const float r = lamp.positionRange.w;
        const float fade = saturate(1.0-dot(d,d)/max(r*r,0.01));
        const float2 patchDelta = d + lamp.direction.xz*1.65;
        const float face = saturate(dot(outward,patchDelta)*0.72);
        sum += lamp.color.rgb*(fade*fade*face/(4.0+dot(patchDelta,patchDelta)));
    }
    return sum;
}
#endif

// The glow of the lit water on the lowest metres of a hull. The sun's net over it is the engine's
// (MaterialDesc::waterLight); the underwater lamps throw theirs by the same map.
float3 seaReturn(QuenchSurfaceInput i, float3 n, float pixel, bool fleet) {
#if defined(CRUISER_BOATS) && !QUENCH_SURFACE_HIT
    [branch] if (onStands(i.world)) return 0.;
#endif
    const float4 map = quenchMaterial.params[3];
    const float h = i.world.y - map.w;
    const float3 L = quenchFrame.sunDir.xyz;
    float exposure = saturate(0.82-n.y)*smoothstep(-0.19,0.12,h);
#if defined(CRUISER_BOATS)
    exposure *= seaLit;
#endif
    const float3 water = sqrt(max(i.custom.rgb,0.0));
    const float3 sun = quenchFrame.sunColor.rgb * (quenchFrame.sunDir.w/QUENCH_PI);
    const float wash = exposure*(1.0-smoothstep(0.0,2.4,h));
    float3 light = water*wash*(0.72*quenchFrame.skyAmbient.rgb+0.26*sun*saturate(L.y));
#if !QUENCH_SURFACE_HIT
    [branch] if (fleet && i.custom.w>0.5 && quenchMaterial.coat.w>0.5 && exposure*(1.0-smoothstep(1.05,4.35,h))>0.001) {
        const float2 outward = n.xz*rsqrt(max(dot(n.xz,n.xz),0.01));
        const float3 lamp = lampWash(i,outward,map.w)*0.016;
        [branch] if (dot(lamp,lamp)>0.000001) {
            float2 from;
            const float net = quenchWaterLightNet(quenchTexture3,quenchSampler3,map,i.world,
                                                  normalize(float3(outward.x,0.83,outward.y)),from);
            const float shown = lerp(net,1.0,smoothstep(0.03,0.14,pixel))-0.3;
            light += lamp*(0.12*wash+0.23*exposure*max(0.0,shown)*(1.0-smoothstep(1.05,4.35,h)));
        }
    }
#endif
    return light;
}

// Saltwind Registrations. The upper strip reads "L3     P A2". Insert the
// three tabular figures from the lower strip, including for distant tenders.
float registrationMark(float2 p, int number, float pixel) {
    float2 uv=float2(0.5+p.x/1.92,0.25-p.y/0.64);
    const int cell=int(floor((uv.x*1024.0-324.0)/86.0));
    if (cell>=0 && cell<3) {
        const int digit=cell==0?number/100:cell==1?(number/10)%10:number%10;
        uv+=float2((62.0+100.0*digit-(367.0+86.0*cell))/1024.0,0.5);
    }
    // Free cruise shares its native registration art with the helm atlas.
    if (quenchMaterial.params[1].x == -6.0 && quenchMaterial.params[1].y == 1.0) {
        uv = float2(3056,752)*helmTexel + uv*0.25;
        pixel *= 0.25;
    }
    // Explicit gradients avoid derivatives across the boundary of the panel.
    const float ink=1.0-quenchTexture1.SampleGrad(quenchSampler1,uv,
        float2(pixel/1.92,0),float2(0,pixel/0.64)).r;
    return ink*sandShows(0.143,pixel);
}

float3 hullMark(float3 albedo, float2 mark, float pixel, int number, float scale) {
    mark /= scale;
    [branch] if(abs(mark.x)<0.89 && abs(mark.y)<0.16 && pixel<0.115*scale)
        albedo=lerp(albedo,float3(0.009,0.028,0.042),registrationMark(mark,number,pixel/scale));
    return albedo;
}

// Exterior UVs are in local metres. The sign of V identifies the side.
float3 sternMark(float3 albedo, float2 uv, float pixel, int number, float2 center, float scale) {
    float2 mark=float2(-(uv.x-center.x)*sign(uv.y),abs(uv.y)-8.0-center.y);
    return hullMark(albedo,mark,pixel,number,scale);
}

// On the yard boats the figures sit just under the bow rail.
// Undo the stretch and half the skew at the measured stations on
// each shell, as on Bowrider. The marks read upright from the pier.
float3 yardMark(float3 albedo, float2 uv, float pixel, int number, bool sport) {
    float2 d=float2(uv.x,abs(uv.y)-8.) - (sport ? float2(-4.25,.664) : float2(-2.28,.858));
    d.x = -(d.x + (sport ? .01 : .04)*d.y)*sign(uv.y);
    d *= sport ? float2(1.07,1.26) : float2(1.04,1.04);
    return hullMark(albedo,d,pixel,number,sport ? .54 : .50);
}

// Twelve centimetres high, between the rising spray chine and the
// shoulder stripes. The UVs are projected metres on both flared bows.
float2 pilotNumber(float2 uv) {
    return float2((-4.43-(abs(uv.x)-8.))*sign(uv.x),uv.y-1.015)/.60;
}

float pilotRegistration(float2 uv, int number, float pixel) {
    const float2 mark=pilotNumber(uv);
    // Ink ends at .10 and the next strip starts at .16. Leave a margin
    // inside this row so a bilinear sample never reaches the helm artwork.
    [branch] if (abs(mark.x)<.89 && abs(mark.y)<.13)
        return registrationMark(mark,number,pixel/.60);
    return 0.;
}

QuenchSurface pilotPaint(QuenchSurface s, float2 uv, float pixel, int serial) {
    float2 p=float2(abs(uv.x)-8.0,uv.y);
    float2 q=uv+float2(17*serial,0);
    float chalk=valueNoise(q*float2(1.7,3.8));
    float speck=valueNoise(q*39.0);
    // Narrow rub marks in the paint between the rubber profiles, in waterline metres.
    float wear=valueNoise(float2(q.x*12., q.y*240.+1.6*chalk+1.36*sin(3.2*q.x)));
    float fine=sandShows(0.024,pixel);
    float3 ink=float3(.88,.815,.66);
#if defined(CRUISER_BOATS) && !QUENCH_SURFACE_HIT
    if (quenchMaterial.params[0].x == 6.) ink=pilotInk(quenchMaterial.params[0].y);
#endif
    s.albedo=lerp(s.albedo,ink,pilotRegistration(uv,860+serial,pixel)*(0.79+0.21*speck));
    s.albedo *= 0.83+0.22*chalk+0.095*speck;
    float chalking=smoothstep(0.27,0.92,0.7*chalk+0.3*speck);
    s.albedo=lerp(s.albedo,quenchMaterial.params[0].x == 6. ? float3(.12,.14,.15) : float3(0.48,0.186,0.113),0.18*chalking);
    float scratches=smoothstep(0.78,0.96,wear+0.17*(speck-0.5))*fine;
    float chafe=smoothstep(0.52,0.86,valueNoise(q*float2(1.8,5.3)));
    s.albedo=lerp(s.albedo,float3(0.71,0.575,0.396),scratches*(0.02+0.22*chafe+0.06*smoothstep(2.1,4.0,p.x)));
    // A trace of staining below the rail feet at either end of the house.
    float z=p.x+0.016*(speck-0.5)+0.028*(chalk-0.5);
    float foot=min(abs(z+2.66),abs(z-3.24));
    float rust=exp(-foot*19.0-abs(p.y-1.33)*6.5);
    s.albedo=lerp(s.albedo,float3(0.135,0.046,0.011),saturate(rust*(0.65+0.64*speck)));
    float scum=1.0-smoothstep(0.08,0.25,p.y+0.07*(speck-0.5)+0.12*(chalk-0.5));
    s.albedo=lerp(s.albedo,float3(0.064,0.059,0.032),scum*0.68);
    s.roughness+=0.148+0.158*chalking+0.08*scratches+0.08*rust;
    return s;
}

// The scan axes follow the house, including on the bends. The mural
// still uses the continuous metre coordinates of the cafe return.
QuenchSurface exterior(QuenchSurfaceInput i) {
    const int tag=int(round(8.0*i.color.a));
    const bool boards=tag==3;
    const bool endGrain=tag==26;
    const bool woodwork=tag==24 || endGrain;
    const bool paving=tag==23;
    const bool mural=tag==19;
    const float2 wall=i.uv;
    const float2 metres=mural?float2(wall.x,-wall.y):wall;
    const float w=length(fwidth(metres));
    // Shift successive weatherboards along the grain. Use a different
    // length of the wood scan on each course, with its long axis horizontal.
    float2 uv=metres*(woodwork?float2(3.2,1.54):paving?float2(0.52,0.52):float2(1.48,1.48));
    if(boards) {
        const float row=floor(metres.y*5.7);
        const float offset=hash12(float2(row,5.17));
        uv=float2(metres.y*1.13+offset,metres.x*(0.39+0.14*offset)+hash12(float2(row,1.56)));
        i.tangent=float4(cross(i.tangent.xyz,i.normal),-1);
    }
    i.uv=uv;
    QuenchSurface s=quenchStandardSurface(i);
    const float3 arm=quenchTexture1.Sample(quenchSampler1,uv).rgb;
    const float3 sampleColour=quenchTexture0.Sample(quenchSampler0,uv).rgb;
    const float3 mean=(boards||woodwork)?float3(0.056,0.029,0.016):paving?float3(0.445,0.332,0.195):float3(0.271,0.242,0.198);
    const float3 scan=clamp(sampleColour/mean,0.19,1.98);
    const float scale=woodwork?0.41:boards?0.29:paving?0.93:tag==22?0.91:0.73;
    float3 pigment=i.color.rgb;
    const float flow=valueNoise(metres*float2(17.2,0.86)+0.4*valueNoise(metres*5.7));
    const float age=valueNoise(metres*float2(2.4,1.07));
    const float base=1.0-smoothstep(1.67,2.14,i.world.y+0.12*flow+0.08*age);
    const float pores=saturate(0.97-arm.r);
    const float salt=smoothstep(0.62,0.94,0.62*flow+0.32*age+0.48*pores);
    s.opacity=1.0;
    s.occlusion=quenchBakedShade(islandShade(i.world),i.world)*(0.57+0.43*arm.r);
    s.roughness=clamp(arm.g*(boards?0.8:paving?1.32:0.93)+0.1*salt,0.31,0.98);
    float h=0.0;
    if(woodwork) {
        // Open summer grain on cut ends and hairline checks in the paint.
        const float saw = length(wall*float2(1.0,0.84)+float2(0.046,0.077));
        const float rings = 0.5+0.5*cos(1040.0*saw+2.7*flow);
        const float fibre = valueNoise(float2(310.0*wall.x+2.8*flow,5.1*wall.y));
        const float detail = sandShows(0.013,w);
        const float cut = endGrain ? rings-0.5 : fibre-0.5;
        const float check = smoothstep(0.63,0.83,0.43*flow+0.52*fibre+0.19*pores)*detail;
        pigment*=0.94+0.09*age+0.34*cut*detail;
        pigment=lerp(pigment,float3(0.157,0.098,0.049),0.42*check);
        s.roughness=0.31+0.26*arm.g+0.14*check;
        h=0.00046*cut*detail-0.00058*check;
    } else if(boards) {
        const float course=metres.y*5.7;
        const float lip=frac(course);
        const float show=sandShows(0.29,pixelAlong(metres.y));
        const float joint=(1.0-smoothstep(0.0,0.057,lip))*show;
        const float board=hash12(float2(floor(course),floor(metres.x*0.19+frac(floor(course)*0.43))));
        const float worn=smoothstep(0.56,0.83,0.36*flow+0.39*age+0.14*(1-scan.r)+0.18*lip);
        pigment=lerp(pigment,float3(0.163,0.088,0.046),worn*0.84);
        pigment*=(0.91+0.16*board)*(1-0.58*joint);
        h=(0.009*lip-0.0015*worn)*show;
    } else if(!paving) {
        const float foot=base*(0.54+0.46*flow);
        const float chip=smoothstep(0.53,0.85,pores*0.54+0.39*salt+0.37*(1-scan.r)+0.31*foot);
        if(mural) pigment=quayPaint(pigment,wall,w,saturate(chip+0.38*pores));
        pigment=lerp(pigment,float3(0.26,0.181,0.108),chip*0.72);
        pigment*=(0.94+0.11*age-0.12*salt-0.33*foot);
        s.occlusion*=1-0.27*foot;
        // Sand in the top coat and scattered voids along the trowel marks.
        // Keep the high frequencies out of the street view as the wall recedes.
        const float2 st=float2(0.8*wall.x+0.6*wall.y,0.8*wall.y-0.6*wall.x);
        const float grit=(valueNoise(st*191.0)-0.5)*sandShows(0.012,w);
        const float rake=0.56*valueNoise(st*87.0+flow)+0.44*valueNoise(wall*121.0+2.17*age);
        const float hole=smoothstep(0.73,0.96,rake+0.26*grit+0.13*pores)*sandShows(0.021,w);
        pigment*=1.0+0.17*grit-0.26*hole;
        h=-0.0016*chip+0.00075*grit-0.0012*hole;
    } else {
        const float sand=(valueNoise(wall*193.0)-0.5)*sandShows(0.012,w);
        const float pit=smoothstep(0.81,0.98,valueNoise(wall*104.0)+0.27*sand)*sandShows(0.028,w);
        pigment*=1.0+0.14*sand-0.23*pit;
        h=0.00066*sand-0.0017*pit;
    }
    s.albedo=pigment*lerp(float3(1,1,1),scan,scale)*(0.89+0.11*s.occlusion);
    const float reliefScale=woodwork?0.64:boards?0.52:paving?1.25:1.54;
    // Indirect sky from the paving under the gallery.
    s.emissive+=s.albedo*quenchFrame.skyAmbient.rgb*(0.14*(1.0-saturate(i.normal.y)));
    s.normal=normalize(i.normal+reliefScale*(s.normal-i.normal));
    return relief(s,i.world,h);
}

// The LCD and its two rows of printed glyphs share the Skipper atlas.
// params[1].yzw are whole km/h, shaft RPM (zero when off) and drive direction.
QuenchSurface skipperLCD(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
    const float3 reading = quenchMaterial.params[1].yzw;
    if (reading.y == 0.0) {
        s.albedo = float3(.025,.038,.037);
        s.emissive = 0.0;
        return s;
    }

    const float2 scale = float2(3.2,-1.6);
    const float2 p = (i.uv-float2(.5,.45))*scale-float2(1.296,.020);
    const bool gear = p.x > .10;
    const float2 cell = p-float2(gear ? .146 : (p.x < 0.0 ? -.029 : .029), .012);
#if !QUENCH_SURFACE_HIT
    // Measure the uninterrupted screen UV before switching atlas cells.
    const float2 dx = ddx(i.uv), dy = ddy(i.uv);
    const float detail = sandShows(.055, max(length(dx*scale),length(dy*scale)));
#else
    const float detail = 1.0;
#endif
    if (all(abs(cell) <= float2(.029,.0415))) {
        const int kmh = int(reading.x);
        const int glyph = gear ? 11-int(reading.z) : (p.x < 0.0 ? kmh/10 : kmh%10);
        const float2 centre = float2(-1.543+.080*(glyph%7), .075-.098*(glyph/7));
        i.uv = float2(.5,.95)+(centre+cell)/scale;
#if !QUENCH_SURFACE_HIT
        const float3 print = quenchTexture0.SampleGrad(quenchSampler0,i.uv,dx,dy).rgb;
#else
        const float3 print = quenchStandardSurface(i).albedo;
#endif
        s.albedo = lerp(s.albedo,print,detail);
    } else if (p.x >= -.192 && p.x < -.084 && p.y >= -.022 && p.y <= .051) {
        // Darken the actual printed segments, leaving the gaps untouched.
        const float segment = floor((p.x+.192)/.009);
        const float active = step(segment+.5, reading.y*(12.0/8000.0));
        const float ink = saturate((.68-s.albedo.g)/.39);
        s.albedo = lerp(s.albedo,float3(.007,.015,.020),detail*active*ink);
    }
    s.emissive = s.albedo*float3(.37,.45,.43);
    return s;
}

#if defined(CRUISER_BOATS)
// The water on a pane of the harbour boats. With state.y below 0, as in hull.hlsl, WetGlass.h draws it on the flat ones,
// and the bent corners between them keep it here.
void harbourPane(inout QuenchSurface s, QuenchSurfaceInput i, float2 state) {
    const bool live = state.y < 0.0;
    if (live) state.y = -1.0-state.y;
    const float side = abs(i.localNormal.x);
    [branch] if (!live || (side > 0.1 && side < 0.985))
        glassWater(s,i,quenchMaterial.params[2],float4(quenchMaterial.params[3].x,state,quenchMaterial.params[3].y));
}
#endif

QuenchSurface sand(QuenchSurfaceInput i) {
#if !defined(CRUISER_COAST)
#if defined(CRUISER_BOATS)
    if (quenchMaterial.params[1].x == -14.) {
        QuenchSurface cabin = quenchStandardSurface(i);
#if !QUENCH_SURFACE_HIT
        // Daybreak shares her dark exterior enamel with the ceiling. Tint
        // the inboard underside as a light, satin lining, in daylight too.
        if (quenchMaterial.params[1].z > 0. && abs(i.local.y-4.43) < .02 && i.localNormal.y < -.9 &&
            abs(i.local.x) < 3.59 && i.local.z > -6.42 && i.local.z < 6.61) {
            cabin.albedo = .73;
            cabin.roughness = .58;
            cabin.coat = 0.;
            cabin.metallic = 0.;
        }
        saloonMirror = saloonLight(i,cabin);
#endif
        return cabin;
    }
#if !QUENCH_SURFACE_HIT
    // Codes below -1 are finishes of boats, and params[2].x is half the length of the boat.
    [branch] if (quenchMaterial.coat.w > 0.5 && quenchMaterial.params[1].x < -1.5)
        seaLit = waveReach(i.local,i.localNormal,quenchMaterial.params[2],quenchFrame.sunDir.xyz);
#endif
    // What the finishes of the boats have in common (BoatWater.h): x the sea's colour, y and z the water on them.
    const float2 state = i.custom.yz;
    if (quenchMaterial.params[1].x == -13.) {
        QuenchSurface paint = quenchStandardSurface(i);
        livery(paint,i);
#if !QUENCH_SURFACE_HIT
        // The studio uses the same registration sheet as the playable launches.
        const int registration = int(quenchMaterial.params[0].y);
        if (registration == 875 || registration == 867) {
            const float pixel = max(length(ddx(i.world)),length(ddy(i.world)));
            if (registration == 875) {
                const float side = i.uv.y < .5 ? 1. : -1.;
                const float2 uv = float2((.5-i.uv.x)*side*9.,side*(9.68-2.25*frac(2.*i.uv.y)));
                paint.albedo = sternMark(paint.albedo,uv,pixel,registration,float2(3.23,.595),.50);
            } else {
                paint.albedo = lerp(paint.albedo,pilotInk(floor(i.custom.w/4096.)),
                                    pilotRegistration(i.uv,registration,pixel));
            }
        }
#endif
        return paint;
    }
    // The limestone of the reef (-5) keeps its own tint there.
    const float code = quenchMaterial.params[1].x;
    if (code < -1.5 && code > -7.5 && code != -5.0) i.custom.rgb = packedSea(i.custom.x);
#endif
    if (quenchMaterial.params[1].x == -11.0) {
        QuenchSurface s = quenchStandardSurface(i);
#if defined(CRUISER_BOATS)
        livery(s,i);
        // The gelcoat of Jet 190, Bowrider and Gale 38. The seas ride on its instances as in hull.hlsl.
        boatOpen = quenchMaterial.params[1].y < -1.5 ? int(-0.5-quenchMaterial.params[1].y) : 0;
        boatSea(s,i,WATER_BEADS,quenchMaterial.params[2],i.custom);
        boatWater(s,i,WATER_BEADS,quenchMaterial.params[2],state);
#endif
        return s;
    }
    if (quenchMaterial.params[1].x == -12.0) {
        QuenchSurface lens = quenchStandardSurface(i);
        const uint on = uint(i.custom.w + .5);
#if defined(CRUISER_BOATS)
        // The two white windows on Sport Cruiser share a material. The
        // fourth parameter puts their dividing plane in waterline space.
        const float split = quenchMaterial.params[1].w;
        if (split > 0.) {
            const float light = whiteLens(i.local.y > split, i.world, on, i.custom.x);
            lens.emissive = quenchMaterial.params[1].y * light * float3(.97,1.,.91);
            return lens;
        }
#endif
        const float shows = lampShows(i.color.rgb, i.world, on, i.custom.x, quenchMaterial.params[1].z);
        lens.emissive = quenchMaterial.params[1].y * shows * lampColor(i.color.rgb);
        return lens;
    }
    if (quenchMaterial.params[1].x == -10.0) return skipperLCD(i);
#endif
#if !QUENCH_SURFACE_HIT && defined(CRUISER_CAY)
    // Strategy beach (1), distant island (2) and limestone (3).
    const float cay = quenchMaterial.params[2].z;
    if (cay > 1.5) return quenchStandardSurface(i);
#endif
#if defined(CRUISER_COAST)
    QuenchSurface s = quenchStandardSurface(i);
#else
    if (quenchMaterial.params[1].y > 5.5) return exterior(i);
    if (quenchMaterial.params[1].y > 4.5) {
        // The procedural bays still count floors, while the actual wall
        // samples the same metre-scale plaster as the gallery below.
        QuenchSurfaceInput wall=i;
        const float3 right=abs(i.normal.y)>0.5 ? float3(1,0,0) : (i.front ? i.tangent.xyz : -i.tangent.xyz);
        wall.tangent=float4(right,1);
        wall.uv=float2(dot(right,i.world),dot(cross(right,i.normal),i.world));
        wall.color.a=18.0/8.0;
        return apartment(exterior(wall),i);
    }
    // Both sides use one enamel atlas, mirrored to port. The handedness of its tangents tells them apart.
    const bool sportHull=quenchMaterial.params[1].x==-2.0 && quenchMaterial.params[1].z>0.5;
    const float quarterSide=i.tangent.w<0.0 ? -1.0 : 1.0;
    // The harbour mesh carries a finish ID in alpha. The first map packs
    // paint and cloth. The remaining slots hold transfers, wood and waves.
    // Avoid interpreting lettering as roughness or grain as a normal map.
    QuenchSurface s;
    [branch] if (quenchMaterial.params[1].x == -6.0 || sportHull) {
        s = (QuenchSurface)0;
        s.albedo = i.color.rgb * quenchMaterial.baseColor.rgb;
        s.normal = i.normal;
        s.roughness = quenchMaterial.surface.x;
        if (sportHull) {
            s.albedo *= quenchTexture0.Sample(quenchSampler0,i.uv).rgb;
            s.metallic = quenchMaterial.surface.y;
        }
#if defined(CRUISER_BOATS)
        livery(s,i);
        if (sportHull && quenchMaterial.params[0].x < 0.) i.custom.w = 0.;
#endif
        s.occlusion = 1.0;
        s.anisotropyDirection = i.tangent.xyz;
        s.coat = quenchMaterial.coat.x;
        s.coatRoughness = quenchMaterial.coat.y;
        s.coatReflectance = quenchMaterial.coat.z;
    } else s = quenchStandardSurface(i);
    if (quenchMaterial.params[1].x < -7.5) {
        // Smoked laminate over a dark cabin. Its clear layer mirrors the sea and the sky.
#if defined(CRUISER_BOATS)
        const float2 seas = seasOf(quenchMaterial.params[0].y);
        boatSea(s,i,WATER_BEADS,quenchMaterial.params[2],float4(seas.x,state,seas.y));
        boatWater(s,i,WATER_BEADS,quenchMaterial.params[2],state);
#endif
        return s;
    }
    if (quenchMaterial.params[1].x < -6.5) {
        // A glance out of the wheelhouse should see the bay through the
        // laminate. The outdoor reflection includes the hull behind the eye.
        if (i.custom.w < -.5) {
            s = cruiserGlass(s,i,false);
#if defined(CRUISER_BOATS)
            harbourPane(s,i,state);
#endif
            return s;
        }
        // A laminated pane picks up more of the horizon at grazing angles.
        // Leave the interior light to the fittings behind the glass.
        const float cosine = saturate(abs(dot(i.view,s.normal)));
        const float grazing = pow(1.0-cosine,4.0);
        const float2 edge = min(i.uv,1.0-i.uv);
        const float seal = 1.0-smoothstep(0.0,0.023,min(edge.x,edge.y));
        s.opacity = lerp(s.opacity,0.96,0.38*seal);
        s.albedo *= 0.30*(1.0-0.75*seal);
        s.coat *= 1.0-seal;
        s.emissive = i.custom.w*float3(0.095,0.043,0.016)*(1.0-grazing);
#if defined(CRUISER_BOATS)
        harbourPane(s,i,state);
#endif
        return s;
    }
    if (quenchMaterial.params[1].x < -5.5) {
        // The two 9 m paint elevations have opposite reading directions.
        // Recover physical coordinates for gelcoat, wetting and serials.
        // The white gutter encodes the unprinted keel and transom.
        [branch] if (quenchMaterial.params[1].z < -0.5) {
            const float2 sheet = i.uv;
            const bool blank = sheet.y > 0.38 && sheet.y < 0.49;
            const float side = sheet.y < 0.5 ? 1.0 : -1.0;
            const float height = 1.68-4.5*frac(2.0*sheet.y)*0.5;
            s.albedo *= quenchTexture2.Sample(quenchSampler2,sheet).rgb;
            i.color.a = 0.0;
            i.uv = blank ? float2((sheet.x-0.5)*9.0,(sheet.y-0.428)/0.0196)
                         : float2((0.5-sheet.x)*side*9.0,side*(8.0+height));
        }
        const int serial = int(round(32.0*frac(i.custom.w)));
        i.custom.w = floor(i.custom.w + 1.0/64.0);
        const float finish = floor(i.color.a*8.0);
        const float night = saturate(i.custom.w);
        s.opacity = 1.0;
        // Gelcoat has a polished surface, and the window bands two of them. Everything else is bare.
        if (finish > 0.5) s.coat = 0.0;
        if (finish < 0.5) {
            // Fairing and fine orange peel affect the highlights on clean gelcoat.
            const float coat = quenchTexture0.Sample(quenchSampler0,i.uv).r;
            s.albedo *= coat * 1.037;
            const float pixel = max(length(ddx(i.world)),length(ddy(i.world)));
            const float fairing = valueNoise(i.uv*float2(0.98,2.8))-0.5;
            const float peel = clamp(6.5*(coat-0.963),-0.5,0.5)*sandShows(0.038,pixel);
            const float waterOn = saturate(dot(i.custom.rgb,float3(1,1,1)));
            const float wet = (1.0-smoothstep(0.07,0.64,i.world.y+0.13*fairing))*waterOn;
            s.roughness = 0.212 + 0.048*fairing + 0.034*peel - 0.083*wet;
            // A headliner is a satin panel. Polished like the hull it would mirror the foredeck over the helm.
            const float ceiling = smoothstep(0.62,0.90,-s.normal.y);
            s.coat *= 1.0-ceiling;
            s.roughness = lerp(s.roughness,0.56,ceiling);
            // The peel stays far below a pixel's own slope, or it would fray the edges of what the lacquer mirrors.
            s = relief(s,i.world,0.0026*fairing+0.00003*peel);
            const float3 ray = reflect(-i.view,s.normal);
            const float sheen = (1.0-smoothstep(-0.31,0.06,ray.y))*(0.19+0.43*wet);
            s.albedo *= lerp(1.0,0.54+0.46*sqrt(max(i.custom.rgb,0.0)),sheen*waterOn);
            if (abs(i.color.a-.055)<.002) {
                // In the riser plane the origin is the centre of the fitting.
                const float2 d = i.uv;
                float bezel = length(d*float2(.75,1.));
                float under = smoothstep(.013,.046,d.y);
                s.occlusion *= (.56+.44*smoothstep(.021,.036,bezel))*(1.-.52*under);
                float spill = saturate(-d.y*54.)/(1.+530.*dot(d,d));
                s.emissive += night*float3(1.,.51,.19)*s.albedo*.48*spill;
            } else if (i.color.a>0.031 && i.color.a<0.052) {
                const float grain = (valueNoise(i.uv*94.0)-0.5)*sandShows(0.022,pixel);
                const float vein = valueNoise(i.uv*float2(6.7,2.4)+fairing);
                s.albedo *= 0.88+0.13*vein+0.21*grain;
                s.roughness = 0.26+0.12*grain;
            } else if (i.color.a>0.08) {
                // Warm spill from the continuous light along the salon ceiling.
                const float dy = max(0.0,4.05-i.uv.y);
                const float dz = max(0.0,11.0-i.uv.x);
                s.emissive += night*float3(1,0.59,0.28)*s.albedo*(0.62/(1.0+2.7*dy*dy+dz*dz));
            } else if (i.color.a<0.03) {
                [branch] if (i.color.a>0.008) s=pilotPaint(s,i.uv,pixel,serial);
                else if (serial>=23 && serial<=28)
                    s.albedo=yardMark(s.albedo,i.uv,pixel,860+serial,false);
                else if (serial>=15 && serial<=17)
                    s.albedo=sternMark(s.albedo,i.uv,pixel,860+serial,float2(3.23,0.595),0.50);
                else if (serial==18 || serial==19)
                    s.albedo=sternMark(s.albedo,i.uv,pixel,860+serial,float2(14.46,1.05),0.91);
                s.emissive += s.albedo*seaReturn(i,s.normal,pixel,true);
            } else {
                // Dirt runs down the painted wheelhouse from the roof and window tracks.
                [branch] if(serial>=7 && serial<=9){
                    float seam=min(abs(i.uv.y-1.6),abs(i.uv.y-2.89));
                    float streak=valueNoise(i.uv*float2(28.0,1.7)+fairing);
                    float stain=smoothstep(0.43,0.89,streak+peel*0.17)*(0.29+0.71*exp(-seam*4.0));
                    s.albedo*=float3(0.918,0.896,0.85)+0.093*fairing-stain*float3(0.18,0.28,0.36);
                    s.roughness+=0.18+0.16*stain;
                }
                s.emissive += i.custom.rgb*quenchFrame.skyAmbient.rgb*(1.0-smoothstep(0.0,1.05,i.world.y))*0.25;
            }
        } else if (finish < 1.5) {
            s.metallic = 0.86;
            const float3 ray = reflect(-i.view,s.normal);
            const float water = (1.0-smoothstep(-0.21,0.05,ray.y));
            s.roughness = 0.155+0.072*valueNoise(i.uv*float2(1.6,81.0));
            s.albedo *= lerp(1.0,0.47+0.53*sqrt(max(i.custom.rgb,0.0)),water);
        } else if (finish < 3.5) {
            s.roughness = 0.078;
            s.coat = 1.0;
            s.coatRoughness = 0.03;
            s.coatReflectance = 0.085;
            const float2 edge = min(i.uv,1.0-i.uv);
            const float reveal = smoothstep(0.0,0.085,min(edge.x,edge.y));
            const float3 ray = reflect(-i.view,s.normal);
            const float curtain = smoothstep(0.045,0.22,edge.x);
            const float behind = valueNoise(i.uv*float2(6.0,1.4)+ray.xz*0.62);
            const float seat = smoothstep(0.14,0.31,i.uv.y+0.12*behind);
            s.albedo *= (0.32+0.51*behind)*lerp(0.43,1.0,reveal);
            if (finish>2.5) {
                const float interior = reveal*(0.17+0.83*curtain)*(0.18+0.82*seat)*(0.12+0.92*behind);
                s.emissive += night*float3(1,0.53,0.217)*interior;
            }
        } else if (finish < 4.5) {
            s.roughness = 0.81;
            if (i.color.a < .545) {
                // The wheelhouse cover shares its grain with the seats.
                // Its edge stitching and blind stamp use the console sheet.
                const float pixel = max(length(ddx(i.world)),length(ddy(i.world)));
                const float grain = quenchTexture0.Sample(quenchSampler0,i.uv*2.5).a - .88;
                const float stamp = helmPadImpression(i.uv,i.color.rgb,pixel);
                s.albedo = float3(.040,.049,.058)*max(.22,1.0+2.65*grain+3.1*stamp+8.0*max(stamp,0.0));
                s.roughness = clamp(.67-.70*grain-.26*stamp,.45,.91);
                s = relief(s,i.world,.0011*grain+.0018*stamp);
            } else if (i.color.a<=0.58) {
                // Cotton catches a muted highlight along the grazing edge.
                const float rim = 1.0-saturate(abs(dot(i.view,s.normal)));
                const float cloth = quenchTexture0.Sample(quenchSampler0,i.uv*2.5).a;
                s.albedo *= cloth*1.136;
                s.roughness = saturate(0.81 + 0.48*(0.88-cloth));
                s.emissive += sqrt(s.albedo)*quenchFrame.skyAmbient.rgb*(0.39*rim*rim*rim);
            } else {
                // Local UVs are (longitudinal, transverse) in metres.
                const float2 p = float2(abs(i.uv.y),i.uv.x-13.14);
                const float2 d = float2(p.x-1.502,p.y-1.91*clamp(round(p.y/1.91),-1.0,1.0));
                const float cove = saturate(1.0-(3.1-p.x)*1.8);
                s.occlusion *= 0.69;
                s.emissive += night*float3(1,0.62,0.34)*(0.23*cove*cove+0.24/(1.0+36.0*dot(d,d)));
            }
        } else if (finish < 5.5) {
            // The frosted step optics are shielded by a polished eyelid.
            // Their ribbed diffuser and narrow aperture share a single draw.
            if (abs(i.color.a-.711)<.002) {
                float2 d = abs(i.uv-.5);
                float edge = 1.-smoothstep(.41,.5,d.x);
                float ribs = cos(6.2831853*31.*d.x)*sandShows(1./31.,fwidth(i.uv.x));
                s.albedo = float3(.46,.473,.44)*(.76+.055*ribs)*(.44+.56*edge);
                s.roughness = .28+.047*ribs;
                s.emissive = night*float3(1.,.58,.266)*edge*(1.9+.20*ribs);
                return s;
            }
            // At night the switches of the lamps and the heading ride on the channel (boatlamps::harbour).
            float shows = night;
            if (i.custom.w > 0.5) {
                const uint packed = uint(i.custom.w) >> 1;
                const uint on = LAMP_CABIN | LAMP_MAST*((packed >> 2) & 1u) | LAMP_WHITE*((packed >> 2) & 1u)
                                | LAMP_UNDERWATER*((packed >> 1) & 1u) | LAMP_SIDE*(packed & 1u);
                shows = lampShows(i.color.rgb,i.world,on,float(packed >> 3)/256.0,i.world.y>6.0 ? 3.1 : 1.2);
            }
            s.albedo *= lerp(0.26,1.0,shows);
            s.roughness = 0.14;
            s.emissive = shows*10.0*(lampIsSide(i.color.rgb) ? lampColor(i.color.rgb) : i.color.rgb);
        }
        else if (finish < 6.5) {
            if (i.color.a>0.795 && i.color.a<0.809) {
                // Reeded oak. Fade individual flutes before they alias.
                const float2 uv=i.uv;
                const float width=max(length(ddx(uv)),length(ddy(uv)));
                const float flute = (0.5-0.5*cos(uv.x*142.8))*sandShows(0.047,width);
                const float grain = valueNoise(uv*float2(116.0,2.1))-0.5;
                s.albedo *= (0.78+0.31*flute+0.19*grain)*smoothstep(5.58,5.8,uv.y);
                s.roughness = 0.39+0.08*grain;
                s=relief(s,i.world,0.0026*flute+0.00031*grain);
                s.emissive += night*s.albedo*float3(1,0.52,0.18)*1.8*exp(-4.2*max(0.0,6.57-uv.y));
                return s;
            }
            const bool joinery = i.color.a>0.85;
            const bool tread = i.color.a>0.825 && !joinery;
            // Each bullnose is unrolled in metres. The integer part
            // identifies the tread, including both returns on its lip.
            const float depth = frac(i.uv.x)-.10;
            const float ordinal = floor(i.uv.x);
            const float2 st = (joinery || tread) ? i.uv.yx : i.uv;
            const float plank = tread ? depth/.085 + 4.*ordinal : st.y*(joinery ? 3.1 : 8.0)+0.5;
            const float px = max(length(ddx(st)),length(ddy(st)));
            const float pw = pixelAlong(st.y); // seams seen lengthwise stay as fine as they are
            const float board = hash12(float2(floor(plank),1.3));
            const float2 grainUV = st.yx/float2(0.96,2.0);
            const float timber = quenchTexture2.SampleGrad(quenchSampler2,
                grainUV+board*float2(.37,.73),ddx(grainUV),ddy(grainUV)).r;
            const float fibre = clamp(3.55*(timber-0.789),-0.86,0.69);
            const float seam = tread ? (1.-smoothstep(.001,.0024+px*.57,
                min(abs(depth-.085),abs(depth-.17))))*sandShows(.078,px) :
                (1.0-smoothstep(0.004,0.034+pw*3.8,abs(frac(plank)-0.5)))*sandShows(0.11,pw);
            s.albedo *= (0.86+0.14*board+0.23*fibre)*(1.0-(joinery ? 0.065 : 0.58)*seam);
            s.roughness = (joinery ? 0.32 : 0.47)+0.084*board+0.073*fibre;
            s = relief(s,i.world,0.00032*fibre-(joinery ? 0.0001 : 0.0011)*seam);
            // The deck coordinates are (aft, starboard), in metres. Only
            // attenuate ambient light close to a mounting foot or kickboard.
            const float3 origin = float3(quenchMaterial.params[0].w,quenchMaterial.params[1].w,quenchMaterial.params[3].w);
            const bool inside = quenchHasTexture(3) && distance(i.world,origin) < 10.;
            [branch] if (!inside && abs(i.color.a-.78)<.002 && st.x>-4.55 && st.x<4.42 && abs(st.y)<3.15) {
                const float beam = abs(st.y);
                const float seat = length(float2(beam-1.393*step(.6965,beam),st.x+2.391));
                const float foot = 1.0-smoothstep(.15,.202+px,seat);
                const float pan = 1.0-smoothstep(.147,.625,seat);
                float2 toe = max(float2(abs(st.x+3.803)-.32,beam-2.437),0.);
                float2 pod = max(abs(st-float2(-3.037,.542))-float2(.501,.196),0.);
                const float cabinet = 1.0-smoothstep(.007,.19+px,min(length(toe),length(pod)));
                float2 recess = max(float2(abs(beam-2.445),abs(st.x-.52))-float2(.315,1.976),0.);
                const float bench = 1.0-smoothstep(.016,.256+px,length(recess));
                const float contact = max(.56*foot+.23*pan,max(.60*cabinet,.74*bench));
                s.occlusion *= 1.0-contact;
                s.albedo *= 1.0-.36*contact;
            }
            if (i.color.a<0.8 && night>0.0) {
                // Small rail lights have a short throw along the deck. Keep the
                // pools in deck coordinates as the boat pitches and rolls.
                const float x = abs(st.y);
                const float dz = st.x-10.36;
                const float2 side = float2(x-3.297,dz-1.485*clamp(round(dz/1.485),0.0,2.0));
                const float2 end = float2(x-0.917,st.x-15.91);
                const float spill = 1.0/(1.0+23.0*dot(side,side)) + 0.7/(1.0+12.0*dot(end,end));
                s.emissive += float3(1,0.57,0.27)*s.albedo*spill*saturate(s.normal.y);
            }
            // The first step has no light above it. The last light grazes
            // the swim platform. These two cuts meet at the final riser.
            const bool platform = abs(i.color.a-.8125)<.002 && st.x>=19.25;
            if (tread || platform) {
                const float x = abs(tread ? st.x : st.y);
                const float run = tread ? depth : st.x-19.25;
                const float2 d = float2(x-1.886,.8*run);
                const float shade = smoothstep(0.,.09,.435-abs(x-2.17))*smoothstep(.0,.064,run);
                if (tread) {
                    const float g = abs(abs(depth-.224)-.007);
                    const float grip = (1.-smoothstep(.0008,.0018+.53*px,g))*sandShows(.037,px);
                    const float end = smoothstep(.427,.433,abs(x-2.17));
                    s.albedo *= (1.-.29*grip)*(1.-.74*end);
                    s.roughness += .122*grip;
                    s = relief(s,i.world,-.00089*grip);
                    s.occlusion *= lerp(.5,1.,shade);
                }
                const float beam = saturate(1.-7.*dot(d,d));
                const float wash = (beam*beam)/(1.+82.*dot(d,d));
                s.emissive += night*float3(1.,.54,.20)*s.albedo*wash*saturate(s.normal.y)
                              *saturate(run*96.)*(tread ? step(1.,ordinal) : 1.);
            }
        } else {
            const float2 st = i.uv*4.3;
            const float t = quenchFrame.windTime.x;
            const float wave = valueNoise(st+float2(0.31,-0.43)*t);
            s.roughness = 0.09;
            s.normal = normalize(s.normal+float3(wave-0.5,0,valueNoise(st.yx*1.93+t*0.56)-0.5)*0.18);
            s.albedo *= 0.23+0.24*wave;
            s.emissive = night*float3(0.016,0.27,0.33)*(0.32+wave);
        }
#if defined(CRUISER_BOATS)
        const float kind = finish < 3.5 ? WATER_BEADS : (finish > 3.5 && finish < 4.5) || (finish > 5.5 && finish < 6.5) ? WATER_SOAKS : 0.0;
        // The seas over Angler and Gale 38 ride in the material (boatwater::Seas::apart): these hulls need custom.x and w for
        // themselves. The livery of Gale 38 has taken params[0].y.
        [branch] if (quenchMaterial.params[1].z < -0.5) {
            const bool gale = quenchMaterial.params[1].z < -1.5;
            boatOpen = gale ? 3 : 0;
            const float2 seas = seasOf(gale ? quenchMaterial.params[0].w : quenchMaterial.params[0].y);
            boatSea(s,i,kind,quenchMaterial.params[2],float4(seas.x,state,seas.y));
        }
        boatWater(s,i,kind,quenchMaterial.params[2],state);
        boatMirror = boatGloss(s);
#endif
        return s;
    }
    if (quenchMaterial.params[1].x < -4.5) return tidalRock(s,i);
    if (quenchMaterial.params[1].x < -3.5) {
        // Near the outline of a curved pane the smooth normal of a facet that faces the eye can lean past edge-on.
        // Hold it there, or the mirror ray would start into the cabin.
        const float lean = dot(s.normal,i.view);
        if (lean < 0.02) s.normal = normalize(s.normal+(0.02-lean)*i.view);
        if (!i.front && i.custom.w > -0.5) {
            // From outside, the far glass shows its inner face: clear, and what it mirrors is the dark cabin.
            if (quenchMaterial.params[1].y < 0.5) s.opacity = 0.16;
            s.metallic = 0.0;
            s.coat = 0.0;
            return ceramicPrint(s,i);
        }
        s = ceramicPrint(cruiserGlass(s,i,false),i);
#if defined(CRUISER_BOATS)
        // With state.y below 0 WetGlass.h draws the water on it.
        [branch] if (state.y >= 0.0) {
            const float2 seas = seasOf(quenchMaterial.params[0].y);
            glassWater(s,i,quenchMaterial.params[2],float4(seas.x,state,seas.y));
        }
        boatMirror = 1.0;
#endif
        return s;
    }
    if (quenchMaterial.params[1].x < -0.5) {
        const float3 colour = sqrt(max(i.custom.rgb,0.0));
        const float height = i.world.y - i.custom.w;
        if (quenchMaterial.params[1].x < -1.5)
            s = marineFinish(s,i,quenchMaterial.params[1].x < -2.5,height,state);
        if (quenchMaterial.params[1].x == -2.0) {
            const float pixel = max(length(ddx(i.world)),length(ddy(i.world)));
            if (sportHull) {
                if (i.uv.x < 0.25 && i.uv.y > 0.105 && i.uv.y < 0.895) {
                    const float2 panel = enamelMetres(i.uv);
                    const int registration = int(quenchMaterial.params[1].w);
                    const float2 uv = float2(panel.x,quarterSide*(8.0+panel.y));
                    s.albedo = registration >= 880 && registration <= 891
                        ? yardMark(s.albedo,uv,pixel,registration,true)
                        : sternMark(s.albedo,uv,pixel,registration,float2(5.14,.65),.60);
                }
            } else {
                // Tender instances share the launch mesh and material. Recover
                // the water tint before it reaches the caustic calculation.
                const int offset=int(floor(i.custom.x*0.5+0.125));
                i.custom.x-=2.0*offset;
                s.albedo=sternMark(s.albedo,i.uv,pixel,870+offset,float2(2.57,0.356),0.36);
            }
            s.emissive += s.albedo*seaReturn(i,s.normal,pixel,false);
            return s;
        }
        const float lower = (1.0-smoothstep(0.02,0.88,height))*saturate(0.54-0.85*s.normal.y);
        const float3 sun = quenchFrame.sunColor.rgb * (saturate(quenchFrame.sunDir.y)*quenchFrame.sunDir.w/QUENCH_PI);
        const float ripple = valueNoise(i.world.xz*1.79 + quenchFrame.cameraPos.w*0.52);
        const float3 incident = quenchFrame.skyAmbient.rgb + sun*(0.39+0.18*ripple);
        s.emissive += lower * incident * colour * (0.17+0.85*s.albedo);
        return s;
    }
    if (quenchMaterial.params[1].x > 2.5) return lightStation(s,i,quenchMaterial.params[1].x);
    if (quenchMaterial.params[1].x > 1.5) return marker(s,i);
    if (quenchMaterial.params[1].x > 0.5) return tidalRock(s,i);
    if (quenchMaterial.params[1].w > 0.5) return pierSurface(s,i);
    // Distant pools on the terraces. Two crossing ripple trains disturb the
    // normal and the focus of the light on the blue tile.
    if (quenchMaterial.params[1].z > 0.5) {
        const float t = quenchFrame.cameraPos.w;
        const float2 p = i.world.xz;
        const float a = valueNoise(p * 4.7 + float2(t, 0.3 * t)) - 0.5;
        const float b = valueNoise(p * 6.3 - float2(0.6 * t, 1.4 * t)) - 0.5;
        const float2 edge = float2(i.uv.x, (i.uv.y + 0.248 * i.uv.x * i.uv.x) / (1.0 + 0.22 * i.uv.x));
        const float shallow = smoothstep(0.68, 1.0, length(edge));
        s.normal = normalize(s.normal + float3(0.14 * a, 0.0, 0.13 * b));
        const float streaks = pow(saturate(1.0 - abs(a + b) * 4.0), 3.0);
        const float shade = smoothstep(0.23, 0.88, edge.y + a * 0.13);
        s.albedo *= (0.77 + 0.36 * shallow + 0.51 * streaks) * (1.0 - 0.52 * shade);
        s.roughness = 0.12 + 0.04 * b;
        const float glow = exp(-3.1*length(edge-float2(0.55,-0.41))) + exp(-3.1*length(edge+float2(0.57,0.37)));
        s.emissive += i.custom.x * float3(0.014,0.41,0.396) * (0.21+glow)*(0.72+0.37*streaks);
        return s;
    }
    if (quenchMaterial.params[1].y > 3.5) {
        const float3 toShade = -float3(i.uv.x, (i.color.a - 0.5) / 0.24, i.uv.y);
        const float distance2 = dot(toShade, toShade);
        const float wrap = 0.42 + 0.58 * saturate(dot(s.normal, toShade) * rsqrt(0.01 + distance2));
        s.emissive += float3(1.0,0.57,0.29) * s.albedo * (wrap * 0.7 / (0.79 + distance2));
        s.opacity = 1.0;
        return s;
    }
    if (quenchMaterial.params[1].y > 2.5) {
        const float grazing = 1.0 - saturate(dot(i.view, i.normal));
        s.opacity += 0.58 * grazing * grazing * grazing;
        s.emissive += quenchFrame.skyAmbient.rgb * float3(0.045,0.071,0.087);
        return s;
    }
    if (quenchMaterial.params[1].y > 1.5) return windowPane(s,i);
    if (quenchMaterial.params[1].y > 0.5) return masonry(s,i);
#endif
#if defined(CRUISER_CAY)
    // Only the strategy beach reaches the grain pass. Keep the unrelated home reef
    // and island variants out of the fading pipeline and its Metal argument table.
    const bool outerKey = true;
    const bool strategyBeach = true;
#else
    const bool outerKey = quenchMaterial.params[2].z > 0.5;
    const bool strategyBeach = outerKey && quenchMaterial.params[2].w == 1.0;
#endif
    // Texture 2 stores aggregate, so its blue channel is pigment, not normal Z.
    if (quenchHasTexture(2)) s.normal=i.normal;
    const float grassy = s.opacity;
    s.opacity = 1.0;
    const float2 xz = i.world.xz;
    const float h = i.world.y - quenchMaterial.params[0].w;
    const float w = length(max(abs(ddx(xz)), abs(ddy(xz)))) + 1e-5;

    // Past the lit shelf the water extinguishes fine detail. Skip both
    // shoreline and colony work on the deep floor.
    [branch] if (h < -14.0) return s;

    // Sand: mottle, grain, a few shells and pebbles.
    float3 albedo = s.albedo * (1.0 + 0.1 * (valueNoise(xz * 0.37 + 3.0) - 0.5) +
                                0.12 * (valueNoise(xz * 1.9 + 11.0) - 0.5) * sandShows(1.0, w) +
                                0.16 * (valueNoise(xz * 19.0) - 0.5) * sandShows(0.11, w) +
                                0.2 * (valueNoise(xz * 71.0 + 5.0) - 0.5) * sandShows(0.03, w));
    const float bit = valueNoise(xz * 47.0 + 41.0);
    const float bits = smoothstep(0.86, 0.9, bit) * smoothstep(0.45, 0.7, valueNoise(xz * 0.9 + 17.0)) *
                       sandShows(0.045, w) * (1.0 - smoothstep(1.2, 2.0, h));
    albedo = lerp(albedo, hash12(floor(xz * 47.0 + 41.0)) > 0.45 ? float3(0.66, 0.62, 0.54) : float3(0.2, 0.17, 0.14),
                  0.6 * bits);

    // Ripple marks, from a little above the water down into the shallows; a bump for the light and, under the
    // water, where the light is even, a shade.
    const float marked = (1.0 - smoothstep(0.05, 0.3, h)) * smoothstep(0.3, 0.6, valueNoise(xz * 0.09 + 13.0)) *
                         sandShows(0.4, w);
    float3 normal = s.normal;
    [branch] if (marked > 0.0) {
        const float e = 0.03;
        const float here = sandRipples(xz);
        const float2 slope = float2(sandRipples(xz + float2(e, 0.0)) - here, sandRipples(xz + float2(0.0, e)) - here) / e;
        normal = normalize(normal - 0.02 * marked * float3(slope.x, 0.0, slope.y));
        albedo *= 1.0 + 0.16 * marked * (here - 0.5) * saturate(-h * 4.0 + 0.3);
    }

    // Below the swash, skip all dry beach, turf, street and bluff shading.
    [branch] if (h < -0.2) {
        s.albedo = albedo;
        s.normal = normal;
        s = seaBed(s,i,-h,w,grassy);
        if (strategyBeach) return cayShingle(s,xz,h,w);
        // Fines settle in the clearings. Exposed chips collect around the ledges.
        const float detail = sandShows(.16,w) * smoothstep(-8.0,-3.9,h) * smoothstep(.2,.48,-h);
        [branch] if (detail > 0.0 && quenchHasTexture(2)) {
            const float4 chips = roadSample(xz * .092);
            const float4 grit = roadSample(float2(.8*xz.x+.6*xz.y,.8*xz.y-.6*xz.x) * .44);
            const float mass = smoothstep(.31,.78,valueNoise(xz*.87)+.38*(1.0-i.color.a)+.21*(bit-.5));
            const float accent = smoothstep(.38,.71,chips.b+.25*length(chips.rg-.5));
            const float fine = sandShows(.043,w);
            const float3 pebble = lerp(float3(.062,.066,.049),float3(.54,.46,.32),smoothstep(.48,.96,chips.b));
            s.albedo = lerp(s.albedo,pebble,detail*mass*accent*.84);
            s.albedo *= 1.0+detail*((chips.b-.47)*.44+(.46+.61*mass)*(grit.b-.47)*fine);
            s.occlusion *= 1.0-.33*detail*mass*(1.0-accent);
            const float2 slope = (chips.rg-.5)*(.47+1.55*mass) + (grit.rg-.5)*fine;
            aggregateNormal(s,detail*slope,float3(1,0,0),float3(0,0,1));
        }
        return s;
    }

    // What the tide left damp: darker and smoother up to a ragged line, bits of wrack along it.
    const float tide = 0.3 + 0.24 * (valueNoise(xz * 0.17 + 3.0) - 0.5) + 0.1 * (valueNoise(xz * 0.9 + 9.0) - 0.5);
    // (The bed's colours are those of sand under water: the darkening ends in the first hand of depth.)
    const float strand = outerKey ? 1.0 : smoothstep(86.0,113.0,abs(xz.x)) * (1.0 - smoothstep(12.0,60.0,xz.y));
    const float stain = valueNoise(xz * 0.52 + 6.0) - 0.5;
    const float wash = h - tide + strand * (0.17 * stain + 0.085 * (bit - 0.5) * sandShows(0.08,w));
    const float damp = (1.0 - smoothstep(-0.06 - strand*0.08, 0.04 + strand*0.16, wash)) *
                       (1.0 - smoothstep(0.0, 0.2, -h));
    const float wetTint = quenchMaterial.params[2].w > 0.5 ? 0.32 : 1.0;
    albedo *= lerp(float3(1.0, 1.0, 1.0), float3(0.58, 0.55, 0.5), wetTint*damp);
    const float retreat = strand*smoothstep(-0.12,0.025,h)*(1.0-smoothstep(0.047,0.19,h+0.065*stain));
    albedo *= 1.0-0.28*wetTint*retreat;
    float roughness = lerp(s.roughness, 0.5, damp);
    const float above = (h - tide - 0.02) / 0.016; // squared by hand: Direct3D's pow has no answer below 0
    const float along = exp(-above * above);
    const float wrack = along * smoothstep(0.62, 0.8, valueNoise(xz * 31.0 + 4.0)) *
                        smoothstep(0.35, 0.65, valueNoise(xz * 1.7 + 31.0)) * sandShows(0.07, w);
    albedo = lerp(albedo, float3(0.1, 0.08, 0.05), 0.35 * wrack);
    // Two broken high-water marks. Keep the larger stains when the
    // individual pieces of seaweed have become smaller than a pixel.
    const float beach = strand * smoothstep(-0.15,0.12,h) * (1.0-smoothstep(0.82,1.56,h));
    const float warp = valueNoise(xz*1.83 + stain*2.7) - 0.5;
    const float flake = (valueNoise(xz*5.7 + warp) - 0.5) * sandShows(0.48,w);
    const float grit = (valueNoise(xz*15.3 + warp) - 0.5) * sandShows(0.16,w);
    const float edgeHeight = wash + 0.12*warp + 0.068*flake;
    const float mat = smoothstep(0.28,0.71,valueNoise(xz*0.42+1.3)+0.56*warp+0.58*flake);
    const float ribbon = 1.0 - smoothstep(0.012,0.094,abs(edgeHeight-0.096));
    const float trace = 1.0 - smoothstep(0.0,0.036,abs(edgeHeight+0.038+0.1*stain));
    const float bleached = smoothstep(97.0,118.0,xz.x)*(1.0-smoothstep(-97.0,-50.0,xz.y));
    // Shallow hollows and ridges in the dry carbonate sand.
    const float sandDetail = bleached * smoothstep(0.05,0.29,h) * (1.0-smoothstep(1.0,1.53,h));
    const float ridges = valueNoise(xz*float2(6.7,3.8) + float2(2.1*warp,0.65*flake)) - 0.5;
    const float hollow = smoothstep(0.13,0.5,ridges + 0.32*grit) * sandShows(0.37,w);
    const float gritShadow = smoothstep(0.77,0.91,bit) * sandShows(0.067,w);
    albedo *= 1.0 - sandDetail * (0.245*hollow+0.54*gritShadow);
    const float drift = wetTint * beach * (1.0-0.83*bleached) * mat * (ribbon+0.54*trace);
    albedo *= 1.0 + beach*(1.0-0.55*bleached)*(0.21*warp+0.44*flake+0.53*grit-0.15*mat);
    albedo = lerp(albedo, float3(0.087,0.059,0.028), saturate(drift*(0.78+1.4*grit)));
    roughness = lerp(roughness,0.29,strand*damp*saturate(0.69+stain+warp*0.27)*(1.0-drift));

    roughness = lerp(roughness,0.175,retreat);
    // Two rotated scales of overlapping blades, in metres. Include height
    // in the projection so fibres are not pulled down the steep dune faces.
    const float2 slopeUV = xz + h*s.normal.xz*0.19;
    const float2 shortUV = slopeUV * 0.32;
    const float2 longUV = float2(0.076*xz.x+0.109*xz.y,-0.109*xz.x+0.076*xz.y)+h*0.043;
    const float4 shortGrass = quenchTexture1.SampleGrad(quenchSampler1,frac(shortUV),ddx(shortUV),ddy(shortUV));
    const float4 longGrass = quenchTexture1.SampleGrad(quenchSampler1,frac(longUV),ddx(longUV),ddy(longUV));
    const float2 bladeUV = slopeUV*1.36;
    const float4 fine = quenchTexture1.SampleGrad(quenchSampler1,frac(bladeUV),ddx(bladeUV),ddy(bladeUV));
    const float verge = (outerKey?0.0:1.0)*smoothstep(1.48,1.61,h)*(1.0-smoothstep(1.69,1.85,h))*sandShows(0.094,w);
    const float fibre = lerp(shortGrass.a,fine.a,0.52*verge)-0.51;
    const float tuft = longGrass.a;
    const float patch = valueNoise(xz*0.39+warp*0.41)+0.31*flake;
    const float moss = valueNoise(xz*0.119+patch*0.38+stain*0.22);
    const float cluster = patch*0.33 + moss*0.47 + tuft*0.2 + 0.21*fibre;
    const float grassLine = h + 0.91*(cluster-0.5)+0.29*warp;
    const float band = smoothstep(0.81,1.81,grassLine);
    const float dune = smoothstep(102.0,111.0,xz.x)*(1.0-smoothstep(-87.0,-78.0,xz.y));
    const float root = valueNoise(xz/4.7)+0.48*(valueNoise(xz*0.86)-0.5);
    const float sparse = 1.0-smoothstep(0.86,2.31,h+0.63*(root-0.5)+0.52*fibre);
    // Exposed sand between roots and sharp, frayed ends to the sod.
    const float roots = 0.36*grassy+0.64*band+0.94*(cluster-0.49)+0.33*flake+0.26*grit
                      +0.46*fibre+0.26*(fine.r-0.31)-0.47*dune*sparse;
    const float filterWidth=0.052+0.26*smoothstep(0.015,0.27,w);
    const float grown = smoothstep(0.44-filterWidth,0.44+filterWidth,roots)*smoothstep(0.61,1.16,h);
    const float dry = smoothstep(0.44,0.94,1.0-moss+0.53*(patch-0.5)+0.47*shortGrass.b);
    const float3 leaf = lerp(float3(0.043,0.082,0.026),float3(0.126,0.176,0.049),cluster);
    const float3 hay = lerp(float3(0.133,0.104,0.046),float3(0.33,0.251,0.114),shortGrass.b);
    const float3 grass = lerp(leaf,hay,dry*0.82);
    const float gap = smoothstep(0.17,0.41,0.54-cluster+0.21*grit);
    const float3 loam = float3(0.176,0.129,0.073)*(0.79+0.54*patch);
    const float grazing = saturate(0.91+1.23*fibre+0.87*(tuft-0.5));
    const float3 cover = lerp(grass,loam,gap)*(0.29+0.76*grazing+0.96*fibre+0.78*(tuft-0.5)+0.23*flake);
    const float turfHeight = grown*(0.003*verge*fine.r+0.012*shortGrass.r+0.026*longGrass.r+0.018*flake+0.021*patch);
    const float runners = beach * smoothstep(0.46,0.94,h) * smoothstep(6.7,9.0,length(xz-float2(149,-108))) *
                          smoothstep(0.42,0.77,root+0.28*flake);
    albedo = lerp(albedo,cover*(0.7+0.5*warp)*i.color.rgb,runners*(0.76-0.47*dune));
    s.albedo = lerp(albedo, max(cover,0.009)*i.color.rgb, grown);
    if (outerKey) {
        // UV.y is vegetation potential, independent of vertex tint. Break
        // the sand boundary up at both root and blade scale.
        const float under=i.uv.x*smoothstep(0.27,0.83,h);
        const float4 gravel=roadSample(xz*0.49);
        const float4 grain=roadSample(xz*1.72+float2(0.2,0.7));
        const float close=sandShows(0.21,w);
        const float gritMix=(gravel.b-0.42)*0.82+(grain.b-0.42)*0.54;
        const float strands=(fine.a-0.48)*close;
        const float edge=i.uv.y+0.56*(patch-0.5)+0.29*warp+0.49*fibre+0.43*strands+0.34*gritMix;
        const float rootsInSand = strategyBeach ? smoothstep(0.14,0.49,h) : smoothstep(0.29,1.08,h);
        // Little turf grows below closed crowns. Their fallen leaves cover the soil instead.
        const float shaded=strategyBeach ? 0.0 : 0.34*i.uv.x;
        const float grassMask=smoothstep(0.41-filterWidth,0.41+filterWidth,edge+0.26*(fine.r-0.31)-shaded)*rootsInSand;
        const float earth=smoothstep(0.14,0.57,edge+0.18*under)*(strategyBeach ? smoothstep(0.13,0.47,h) : smoothstep(0.26,0.95,h));
        const float3 sand=lerp(albedo,float3(0.59,0.488,0.322)*(0.91+0.37*warp+0.22*flake),smoothstep(0.56,1.07,h));
        const float3 gravelBed=lerp(sand,float3(0.179,0.117,0.063)*(0.64+0.62*patch),earth);
        // Keep the green and straw patches visible beyond the last blade LOD.
        const float cured = smoothstep(0.39,0.78,0.66*patch+0.34*(1.0-moss)+0.4*fibre);
        const float3 duneGrass = lerp(leaf*float3(1.24,1.0,0.94),hay,0.12+0.52*cured)*(0.65+0.42*tuft+0.58*fibre+0.16*warp);
        const float3 sod = strategyBeach ? lerp(cover,duneGrass,0.67) : cover;
        const float3 floorColour=lerp(gravelBed*max(0.28,1.0+1.36*gritMix+0.38*grit),
            max(sod,0.012)*max(0.34,1.08+1.15*strands+0.4*gritMix),grassMask);
        // Scattered dry leaves: signed distance to a curved blade, with
        // one shaded edge and a lighter midrib. Fade before subpixel size.
        const float2 cell=xz*3.8;
        const float seed=hash12(floor(cell));
        const float a=seed*53.14;
        const float2 dir=float2(sin(a),cos(a));
        const float2 d=frac(cell)-0.5+(frac(seed*float2(57,163))-0.5)*0.28;
        const float u=dot(d,dir)*3.54;
        const float v=dot(d,float2(-dir.y,dir.x))*10.41+0.39*u*u;
        const float shape=1.0-u*u-abs(v);
        const float aa=0.024+w*27.0;
        const float dryLeaf=smoothstep(-aa,aa,shape)*sandShows(0.088,w)
            *smoothstep(0.31,0.42,under*0.53+0.29*patch+0.24*seed)*step(0.49,seed)*earth;
        const float3 litter=lerp(float3(0.139,0.063,0.024),float3(0.47,0.305,0.092),frac(41.8*seed));
        s.albedo=lerp(floorColour,litter*(0.89+0.36*v+0.47*exp(-16.0*abs(v))),dryLeaf);
#if !QUENCH_SURFACE_HIT
        // The small trees between the crowns are left out far away (KeyWoods.h). The floor takes their colour.
        if (!strategyBeach) s.albedo=lerp(s.albedo,float3(0.040,0.055,0.019)*(0.7+0.6*patch),
            0.86*i.uv.x*smoothstep(150.0,330.0,length(i.world-quenchFrame.cameraPos.xyz)));
#endif
        s.occlusion*=quenchBakedShade(1.0-0.35*under,i.world);
        s.roughness=lerp(roughness,0.883,grassMask);
        s.normal=normal;
        aggregateNormal(s, (gravel.rg-0.5)*0.97+(grain.rg-0.5)*0.67,float3(1,0,0),float3(0,0,1));
        s = relief(s,i.world,beach*(0.012*warp+0.009*flake+0.005*grit)+0.014*drift+
            grassMask*(turfHeight+0.006*fine.r*close)+0.006*dryLeaf+0.012*earth+0.004*gritMix);
        if (strategyBeach) return cayShingle(s,xz,h,w);
        return s;
    }
    // Exposed strata where the vegetation cannot hold on the western bluffs.
    const float scar = smoothstep(113.0,132.0,-xz.x)*smoothstep(0.4,1.3,h)*
                       (1.0-smoothstep(0.62,0.89,s.normal.y+0.18*stain+0.09*(tuft-0.5)));
    const float ledge = valueNoise(float2(xz.x*0.27+xz.y*0.15, h*3.1+xz.y*0.24+stain));
    const float rock = stoneNoise(i.world*float3(2.4,4.6,2.4)+ledge)-0.5;
    const float cut = smoothstep(0.22,0.47,-rock-0.41*flake);
    s.albedo = lerp(s.albedo, float3(0.235,0.196,0.142) * i.color.rgb *
                    max(0.16,0.24+0.67*ledge+0.43*tuft+0.83*rock-0.41*cut+0.52*fibre+0.39*grit), scar);
    const float2 yard = (xz - quenchMaterial.params[2].xy).yx;
    if (dot(yard,yard)<48.0) {
        const float worn=abs(yard.y+0.38*sin(yard.x*0.9)+0.4*tuft);
        const float path=(1.0-smoothstep(0.51,1.48,worn+0.34*patch))*smoothstep(-2.0,0.0,yard.x)*
                         (1.0-smoothstep(2.6,6.1,yard.x));
        s.albedo=lerp(s.albedo,float3(0.245,0.164,0.085)*(0.37+tuft+0.31*bit),path);
    }
    const float street = smoothstep(81.0,98.0,xz.y) * smoothstep(1.36,1.61,h);
    const float shelter = islandShade(i.world);
    // Only crowns still keep the sky off three metres higher. Leaves and thin soil lie below them (KeyWoods.h).
    const float crowns = 1.0-smoothstep(0.56,0.80,islandShade(i.world+float3(0.0,3.2,0.0))+0.12*(patch-0.6));
    const float fallen = crowns*smoothstep(0.5,1.1,h)*(1.0-scar);
    s.albedo = lerp(s.albedo,float3(0.105,0.069,0.036)*(0.62+0.62*patch+0.5*fibre+0.3*flake),0.86*fallen);
#if !QUENCH_SURFACE_HIT
    // The small trees between the crowns are left out far away. The floor takes their colour.
    s.albedo = lerp(s.albedo,float3(0.040,0.055,0.019)*(0.7+0.6*patch),
                    0.86*fallen*smoothstep(150.0,330.0,length(i.world-quenchFrame.cameraPos.xyz)));
#endif
    const float scrub = valueNoise(xz*0.047+0.27*patch);
    const float bare = smoothstep(0.51,0.85,scrub+0.165*(patch-0.5));
    const float3 litter = float3(0.109,0.086,0.047)*(0.55+tuft);
    const float3 soil = lerp(litter, float3(0.41,0.319,0.208),shelter*shelter);
    const float3 turf = lerp(max(cover,0.009)*float3(0.81,0.84,0.93),soil,bare*0.61);
    s.albedo = lerp(s.albedo,turf*(0.39+0.61*shelter),street*0.94*(1.0-fallen));
    // North of the last lamp, the alpha channel traces foot traffic from the piers.
    if (xz.y>120.0 && h>0.55) {
        const float track = 1.0-quenchTexture3.SampleLevel(quenchSampler3,islandUV(xz),0.0).a;
        s.albedo = lerp(s.albedo,soil*(0.88+0.24*tuft),smoothstep(0.15,0.89,track+0.26*(patch-0.5)));
    }
    s.occlusion *= lerp(1.0,quenchBakedShade(shelter,i.world),smoothstep(0.08,1.48,h));
    s.roughness = lerp(roughness, 0.85, grown);
    s.normal = normalize(lerp(normal, s.normal, grown));
    return relief(s,i.world,-sandDetail*(0.019*hollow+0.003*gritShadow)+beach*(0.015*warp+0.011*flake+0.004*grit)+0.019*drift+
                  scar*(0.094*rock+0.041*ledge-0.025*cut+0.019*grit+0.01*fibre)+turfHeight*(1.0-scar));
}
#endif

// All finishes use opaque or blended coverage. Only the plants surface tests alpha.
#define QUENCH_SOLID_SURFACE 1
#if defined(CRUISER_CAY) && defined(QUENCH_STAGE_FRAGMENT) && !QUENCH_SURFACE_HIT
// Complete all quad derivatives before the cross-fade rejects pixels.
QuenchSurface coastSample(QuenchSurfaceInput i) {
    QuenchSurface s = sand(i);
    cayCoverage(i, quenchMaterial.params[2].z == 2.0);
    return s;
}
#define QUENCH_SURFACE coastSample
#define QUENCH_SURFACE_CUT(i) cayCoverage(i, quenchMaterial.params[2].z == 2.0)
#else
#define QUENCH_SURFACE sand
#endif
#include "quench/SurfaceEntries.hlsli"
