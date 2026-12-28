#ifndef CRUISER_BOAT_WATER_HLSLI
#define CRUISER_BOAT_WATER_HLSLI

// Water on a boat: the one source of drops and wet film for every finish on every craft (src/sections/BoatWater.h has
// the other half). Include it after quench/Surface.hlsli with QUENCH_SURFACE_LOCAL defined.
//
// The drops sit on the surface itself, in metres and in the frame of the boat: spheres in the cells of a lattice that is
// fixed to her. Where a sphere meets the skin it leaves a disc. So a drop is round on a flat deck and over a rounded
// edge, has the same size on every boat and at every level of detail, and stays where it is when she heels. No texture
// coordinates are involved.
//
// Each drop has a life. The clock runs while spray or rain falls, and a cell takes a new drop when its turn comes. In
// dry air the clock stands and the drops shrink away one after another.

#if defined(QUENCH_STAGE_FRAGMENT)

// What water does on a finish (boatwater::Kind).
#define WATER_BEADS 1.0 // polished: gelcoat, lacquer, steel, glass
#define WATER_FILM 2.0  // matt: non-skid, vinyl, plastic. Flatter drops
#define WATER_SOAKS 3.0 // teak, canvas, rope. Darker, no drops
#define WATER_PANE 1.25 // a pane one looks through: the drops lie on the outside, also when seen from the wheel

uint3 beadScramble(uint3 v) {
    v = v*1664525u+1013904223u;
    v.x += v.y*v.z; v.y += v.z*v.x; v.z += v.x*v.y;
    v ^= v >> 16u;
    v.x += v.y*v.z; v.y += v.z*v.x; v.z += v.x*v.y;
    return v;
}

struct WaterBeads {
    float3 tilt;  // what the drops add to the unit normal, in the frame of the boat
    float cover;  // 1 inside a drop, antialiased at its rim
    float rim;    // 0 in the middle of a drop, 1 at its edge
    float unseen; // the share of the surface under drops that are too small for the pixels
};

static const float3x3 kBeadLattice = float3x3(0.7986, 0.3821, 0.4651, -0.5871, 0.6483, 0.4848, -0.1163, -0.6602, 0.7420);

// One size of drops. p: metres on the boat, n: the unit normal there, down: along the surface with gravity (its length
// is the sine of the slope), cell: the lattice, big: the largest drop, both in metres, lean: the sine of the angle at
// which a drop meets the surface, pixel: metres to a pixel.
void beadLayer(inout WaterBeads w, float3x3 lattice, float3 p, float3 n, float3 down, float cell, float big, float lean,
               float amount, float clock, float pixel) {
    // Below a few pixels a drop is only noise. It fades into the roughness of the coat instead.
    const float sharp = 1.0-smoothstep(0.30,0.85,pixel/big);
    w.unseen += (1.0-sharp)*amount*0.16;
    [branch] if (sharp*amount <= 0.0 || w.cover > 0.99) return;
    const float3 q = mul(lattice,p)/cell;
    const float3 home = floor(q);
    const uint3 seed = beadScramble(uint3(int3(home)+32768));
    const float3 own = float3(seed>>8u)/16777216.0;
    const float age = clock*(0.7+0.6*own.x)+own.y*31.0;
    const float turn = floor(age);
    const uint3 a = beadScramble(seed^uint3(uint(turn)*2654435761u,uint(turn),7u));
    const uint3 b = beadScramble(a^uint3(0x9e3779b9u,0x7f4a7c15u,0x94d049bbu));
    const float3 dice = float3(a>>8u)/16777216.0;
    const float3 more = float3(b>>8u)/16777216.0;
    const float left = amount-0.94*own.z; // above 0: this cell holds a drop
    [branch] if (left <= 0.0) return;
    // It lands within a moment, shrinks as the surface dries, and the next one takes its place.
    const float life = age-turn;
    const float size = smoothstep(0.0,0.03,life)*(1.0-smoothstep(0.95,1.0,life))*(0.5+0.5*smoothstep(0.0,0.14,left));
    // Many small ones to a large one. A slope holds only drops up to a certain foot: the pull of gravity along the
    // surface against the line that holds the drop (Furmidge). For polished gelcoat, advancing 85 and receding 55
    // degrees, that is 1.95 mm on a wall.
    const float slope = length(down);
    const float hold = 0.00195*rsqrt(max(slope,0.12));
    const float radius = min(big*lerp(0.42,1.0,more.x*more.x),1.12*hold)*size/cell;
    const float room = max(0.0,0.5-1.25*radius);
    const float3 d = mul(q-home-0.5-(2.0*dice-1.0)*room,lattice);
    const float off = dot(d,n);
    const float foot2 = radius*radius-off*off;
    [branch] if (foot2 <= 1e-6) return;
    const float foot = sqrt(foot2);
    float3 t = (d-off*n)/foot;
    // No outline is a perfect circle. The large ones are drawn out a little, and hang on a slope.
    const float3 grain = normalize(2.0*more-1.0+1e-3);
    const float along = dot(t,grain);
    const float weight = saturate(foot*cell/0.0024);
    t -= grain*(along*0.26*weight*more.y);
    t -= down*(0.22*weight*dot(t,down));
    const float r = length(t)*(1.0+0.05*weight*sin(4.0*along+19.0*more.z));
    const float grainy = pixel/(foot*cell);
    const float aa = min(0.7,1.3*grainy);
    const float cover = sharp*(1.0-smoothstep(0.45,1.1,grainy))*(1.0-smoothstep(1.0-aa,1.0+0.25*aa,r));
    [branch] if (cover <= 0.0) return;
    // Below the capillary length (2.7 mm) a drop is a cap of a sphere. A larger one is a flat puddle with a round rim.
    const float flat = saturate((foot*cell-0.0016)/0.0030);
    const float rise = lean*pow(saturate(r),lerp(1.0,3.0,flat));
    const float3 tilt = t*(rise/max(length(t),1e-3))+n*(sqrt(1.0-rise*rise)-1.0);
    w.tilt = lerp(tilt,w.tilt,w.cover);
    w.rim = lerp(rise/lean,w.rim,w.cover);
    w.cover = max(w.cover,cover);
}

WaterBeads waterBeads(float3 p, float3 n, float3 up, float amount, float clock, float lean, float pixel) {
    WaterBeads w;
    w.tilt = 0.0;
    w.cover = 0.0;
    w.rim = 0.0;
    w.unseen = 0.0;
    const float level = dot(n,up);
    // Little water stays on a ceiling.
    amount *= smoothstep(-0.95,-0.35,level);
    [branch] if (amount <= 0.0) return w;
    const float3 down = n*level-up;
    // Turned lattices, so that no deck lies along their cells and no two sizes line up. The large drops win.
    beadLayer(w,kBeadLattice,p,n,down,0.0150,0.0046,lean,amount,clock,pixel);
    beadLayer(w,transpose(kBeadLattice),p+0.37,n,down,0.0078,0.0025,lean,amount,
              1.3*clock+3.7,pixel);
    beadLayer(w,float3x3(kBeadLattice[0].yzx,kBeadLattice[1].yzx,kBeadLattice[2].yzx),p+0.71,n,down,0.0036,0.0011,lean,amount,
              1.7*clock+8.1,pixel);
    return w;
}

// How far a face is turned to the spray, 0 to 1. Under way it rises from the forward quarters, is thrown up along the
// flanks, blows aft and falls on the deck. What faces ahead and outboard takes it, what faces aft lies in the lee.
// The bow points to -z.
float sprayFacing(float3 p, float3 n, float high) {
    const float side = p.x < 0.0 ? -1.0 : 1.0;
    const float falling = lerp(-0.12,0.46,smoothstep(0.25,1.0,high));
    return saturate(0.24+dot(n,normalize(float3(0.60*side*saturate(4.0*abs(p.x)),falling,-0.58))));
}

// How much spray reaches a point, 0 to 1. boat: MaterialDesc::params[2], x half her length, z her middle and w the
// waterline in the frame of the model.
float sprayReach(float3 p, float3 n, float4 boat, float wet) {
    const float high = max(p.y-boat.w,0.0);
    const float along = (p.z-boat.z)/max(boat.x,0.5);
    const float ahead = sprayFacing(p,n,high)*lerp(1.0,0.42,smoothstep(-0.35,0.75,along));
    // The stern gets its own from the wake.
    const float wake = smoothstep(0.72,1.0,along)*(0.35+0.65*saturate(n.y+n.z))*(1.0-smoothstep(0.3,1.1,high));
    const float reach = exp(-max(high-0.35,0.0)/(0.35+1.55*wet));
    // The strip along the waterline is always wet.
    const float edge = 1.0-smoothstep(0.04,0.30,high);
    return saturate(wet*max(ahead*reach*1.25,wake)+0.55*edge*smoothstep(0.0,0.08,wet));
}

// What a boat carries in InstanceDesc::custom.y (Coat::custom in BoatWater.h). x: how wet the spray has left her, y: the
// rain on her out of a passing shower, below 0: she is as wet as the ground.
float2 boatWet(float packed) {
    const float own = floor(0.5*packed+0.004);
    return float2(max(packed-2.0*own,0.0),(own-1.0)/255.0);
}

// The engine wets every surface by the ground it stands on (quenchApplyRain), after this file. A boat that has come out of
// a shower has other water on her than the dry place she has reached. So her own share goes in here and the engine's is
// taken out beforehand. Lacquer and steel hardly darken under water, teak and canvas do.
void ownRain(inout QuenchSurface s, QuenchSurfaceInput i, float kind, float own, float ground, float open) {
    const float share = quenchMaterial.weather.x*open*lerp(0.6,1.0,saturate(i.normal.y));
    const float has = saturate(own)*share, gets = saturate(ground)*share;
    const float porous = (1.0-s.metallic)*(kind > 2.5 ? 1.0 : (kind > 1.5 ? 0.45 : 0.12));
    s.albedo *= lerp(1.0,0.55,has*porous)/lerp(1.0,0.55,gets*(1.0-s.metallic));
    s.roughness = min(s.roughness*(1.0-0.6*has)/(1.0-0.6*gets),1.0);
}

// The water on a finish. kind: WATER_*, boat: as in sprayReach, state: x what boatWet reads, y the clock.
// Returns the drops for what the caller has to do itself (a pane of glass).
WaterBeads boatWater(inout QuenchSurface s, QuenchSurfaceInput i, float kind, float4 boat, float2 state) {
    WaterBeads w;
    w.tilt = 0.0;
    w.cover = 0.0;
    w.rim = 0.0;
    w.unseen = 0.0;
#if !QUENCH_SURFACE_HIT
    const bool raining = quenchFrame.rain.x > 0.0 && quenchFrame.rain.w > 0.0;
    const float2 on = boatWet(state.x);
    [branch] if (kind < 0.5 || (on.x <= 0.0 && !raining)) return w;
    const float3 p = i.local;
    float3 n = i.localNormal;
    const float2 stride = float2(length(ddx(p)),length(ddy(p)));
    const bool pane = kind == WATER_PANE;
    // A raked windscreen is seen at a glancing angle. The surface shrinks to a line there, a drop does not: it stands up
    // as a dome. So a pane goes by the middle of both directions.
    const float pixel = pane ? sqrt(stride.x*stride.y) : max(stride.x,stride.y);
    // The normal is turned to the viewer. From the wheel that is the dry side.
    const float high = max(p.y-boat.w,0.0);
    const bool behind = pane && sprayFacing(p,-n,high) > sprayFacing(p,n,high);
    if (behind) n = -n;
    const float spray = sprayReach(p,n,boat,on.x);
    float fallen = 0.0, open = 0.0;
    [branch] if (raining) {
        const float3 outward = behind ? -i.normal : i.normal;
        fallen = quenchWetnessAt(quenchCloudShadowMap,quenchCloudShadowSampler,i.world.xz).r;
        [branch] if (max(fallen,on.y) > 0.0)
            open = quenchRainExposureLately(quenchCloudShadowMap,quenchCloudShadowSampler,i.world+outward*0.3);
        [branch] if (on.y >= 0.0) {
            ownRain(s,i,kind,on.y,fallen,open);
            fallen = on.y;
        }
    }
    [branch] if (kind > 2.5) {
        // The engine darkens what the rain has soaked (quenchApplyRain).
        s.albedo *= 1.0-0.34*spray;
        s.roughness = lerp(s.roughness,min(s.roughness,0.42),0.7*spray);
        return w;
    }
    float amount = spray;
    [branch] if (raining) {
        const float3 outward = behind ? -i.normal : i.normal;
        amount = 1.0-(1.0-amount)*(1.0-saturate(1.2*fallen)*open*lerp(0.55,1.0,saturate(outward.y)));
    }
    [branch] if (amount < 0.004) return w;
    const bool matt = kind > 1.5;
    w = waterBeads(p,n,mul(i.axes,float3(0,1,0)),amount,state.y,matt ? 0.62 : 0.90,pixel);
    if (behind) w.tilt -= 2.0*n*dot(w.tilt,n);
    // Far away: the mirror image blurs where the drops are too small to see.
    const float haze = w.unseen*(1.0-w.cover);
    s.coatRoughness = lerp(s.coatRoughness,max(s.coatRoughness,0.21),haze);
    if (matt) s.roughness = lerp(s.roughness,min(s.roughness,0.34),0.55*amount);
    [branch] if (w.cover > 0.0) {
        const float3 before = s.normal;
        s.normal = normalize(s.normal+mul(w.tilt,i.axes)*w.cover);
        // A drop is a lens. The light that enters it on the side of the sun gathers on the far side, so the colour
        // under it brightens away from the sun, against the shading of its own shape.
        const float3 L = quenchFrame.sunDir.xyz;
        const float lit = saturate(dot(before,L));
        const float gather = clamp((lit+0.25)/(saturate(dot(s.normal,L))+0.25),0.35,2.4)*(1.0-0.75*dot(s.normal-before,L));
        s.albedo *= lerp(1.0,0.86*clamp(gather,0.4,2.2),w.cover);
        // Water over the finish: its own mirror, weaker than that of lacquer.
        s.coat = lerp(s.coat,1.0,w.cover);
        s.coatRoughness = lerp(s.coatRoughness,0.035,w.cover);
        s.coatReflectance = lerp(s.coatReflectance,0.02,w.cover);
    }
#endif
    return w;
}

// The same on a pane one looks through. The shading cannot bend the view behind it. But a drop on glass is a strong lens
// that shows the whole scene upside down: the sea in its upper half, the sky in its lower half, whatever lies behind.
void glassWater(inout QuenchSurface s, QuenchSurfaceInput i, float4 boat, float2 state) {
    const WaterBeads w = boatWater(s,i,WATER_PANE,boat,state);
#if !QUENCH_SURFACE_HIT
    [branch] if (w.cover > 0.0) {
        // The upper half is the one the eye sees above the other, also on a raked windscreen or a pane overhead.
        const float3 v = mul(i.axes,i.view);
        const float3 up = mul(i.axes,float3(0,1,0));
        const float3 raised = up-v*dot(up,v);
        const float3 uphill = raised-i.localNormal*dot(raised,i.localNormal);
        const float above = dot(w.tilt,uphill*rsqrt(max(dot(uphill,uphill),1e-6)));
        const float3 sky = quenchFrame.skyAmbient.rgb;
        const float3 image = sky*lerp(0.16,0.95,smoothstep(0.30,-0.30,above))*(1.0-0.55*smoothstep(0.7,1.0,w.rim));
        s.albedo = lerp(s.albedo,0.0,w.cover);
        s.metallic = lerp(s.metallic,0.0,w.cover);
        s.emissive = lerp(s.emissive,image,w.cover);
        s.opacity = max(s.opacity,lerp(s.opacity,0.80,w.cover));
    }
    // Drops too small to see still take their share of the view: a wet pane looks faintly milky from afar.
    const float veil = 0.5*w.unseen*(1.0-w.cover);
    [branch] if (veil > 0.0) {
        s.emissive = lerp(s.emissive,0.55*quenchFrame.skyAmbient.rgb,veil);
        s.opacity = max(s.opacity,lerp(s.opacity,0.80,veil));
    }
#endif
}

// The colour of the sea in one number, six bits to a channel (boatwater::packed in BoatWater.h).
float3 packedSea(float v) {
    const uint u = uint(round(max(v,0.0)));
    const float3 c = float3((u>>12u)&63u,(u>>6u)&63u,u&63u)/63.0;
    return c*c;
}

#endif
#endif
