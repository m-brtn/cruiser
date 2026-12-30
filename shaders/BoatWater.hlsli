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
    float run;    // the part of the cover that is a thread running down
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
    w.run = 0.0;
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

// Every pixel of a wet boat asks for a hundred corners and more, also those behind others in the prepass. So a corner costs two
// multiplications (the finish of MurmurHash3, with other constants) in place of the nine of beadScramble.
uint foldBits(uint h) {
    h = (h^(h>>15u))*0x2c1b3c6du;
    h = (h^(h>>12u))*0x297a2d39u;
    return h^(h>>15u);
}
uint4 foldBits4(uint4 h) {
    h = (h^(h>>15u))*0x2c1b3c6du;
    h = (h^(h>>12u))*0x297a2d39u;
    return h^(h>>15u);
}
// The prepass runs a surface also where another hides it, and it serves the mirror images and the bounced light. The broad
// folds are enough for those.
#if defined(QUENCH_ENTRY_surface_gbuffer_fs)
static const bool waterBroad = true;
#else
static const bool waterBroad = false;
#endif

// Perlin's noise and its slope (Quilez, "Gradient noise derivatives").
float2 foldCorner(uint h) {
    h = foldBits(h);
    return float2(h&65535u,h>>16u)/32767.5-1.0;
}
float3 waterFold(float2 p, uint k) {
    const float2 i = floor(p), f = p-i;
    const float2 u = f*f*f*(f*(f*6.0-15.0)+10.0), du = 30.0*f*f*(f*(f-2.0)+1.0);
    const uint2 at = uint2(int2(i)), far = uint2(0x9e3779b1u,0x85ebca77u);
    const uint c = at.x*far.x+at.y*far.y+k*0x27d4eb2fu;
    const float2 a = foldCorner(c), b = foldCorner(c+far.x), d = foldCorner(c+far.y), e = foldCorner(c+far.x+far.y);
    const float va = dot(a,f), vb = dot(b,f-float2(1,0)), vd = dot(d,f-float2(0,1)), ve = dot(e,f-1.0);
    return float3(va+u.x*(vb-va)+u.y*(vd-va)+u.x*u.y*(va-vb-vd+ve),
                  a+u.x*(b-a)+u.y*(d-a)+u.x*u.y*(a-b-d+e)+du*(u.yx*(va-vb-vd+ve)+float2(vb,vd)-va));
}

// The same in space, so that it goes round a tube or over the edge of a roof without a seam. Simplex noise asks four corners
// in place of eight. Its size and strength are fitted to Perlin's.
float4 waterFold3(float3 p, uint k) {
    static const float size = 0.585, gain = 52.85;
    p *= size;
    const float3 s = floor(p+dot(p,1.0/3.0)), a = p-s+dot(s,1.0/6.0);
    const float3 e = step(a.yzx,a), i1 = e*(1.0-e.zxy), i2 = 1.0-e.zxy*(1.0-e);
    const float3 b = a-i1+1.0/6.0, c = a-i2+1.0/3.0, d = a-0.5;
    const uint3 far = uint3(0x9e3779b1u,0x85ebca77u,0xc2b2ae3du), at = uint3(int3(s))*far;
    const uint home = at.x+at.y+at.z+k*0x27d4eb2fu;
    const uint3 u1 = uint3(i1)*far, u2 = uint3(i2)*far;
    const uint4 h = foldBits4(home+uint4(0u,u1.x+u1.y+u1.z,u2.x+u2.y+u2.z,far.x+far.y+far.z));
    const float4 gx = float4(h&1023u)/511.5-1.0, gy = float4((h>>10u)&1023u)/511.5-1.0, gz = float4((h>>20u)&1023u)/511.5-1.0;
    const float4 x = float4(a.x,b.x,c.x,d.x), y = float4(a.y,b.y,c.y,d.y), z = float4(a.z,b.z,c.z,d.z);
    const float4 near = max(0.5-x*x-y*y-z*z,0.0), cube = near*near*near, w = gx*x+gy*y+gz*z;
    const float4 whole = cube*near, falls = 8.0*cube*w;
    return gain*float4(dot(whole,w),size*float3(dot(whole,gx)-dot(falls,x),dot(whole,gy)-dot(falls,y),dot(whole,gz)-dot(falls,z)));
}

// The last two seas that came over her (boatwater::Seas in BoatWater.h).
struct BoatSeas {
    float2 age;  // s since they struck the bow, below 0: not yet
    float2 size; // 0 to 3
    float air;   // m/s from ahead
    float gate;  // how far the gate in her windscreen stands open
};
BoatSeas boatSeas(float4 custom) {
    BoatSeas o;
    const uint a = uint(max(custom.x,0.0)), b = uint(custom.w+0.5)>>11u;
    const float2 at = 0.2*float2(a&31u,b&31u);
    o.age = 6.4*frac((quenchFrame.cameraPos.w-at)/6.4);
    o.age -= 6.4*step(6.15,o.age);
    o.size = float2((a>>5u)&3u,(b>>5u)&3u);
    o.air = float(a>>7u);
    o.gate = float((b>>7u)&3u)/3.0;
    return o;
}

// Two numbers in one (Seas::single): what InstanceDesc::custom would carry in x and w.
float2 seasOf(float single) {
    const float x = fmod(single,4096.0);
    return float2(x,0.5*(single-x));
}

// The wheelhouse of the Sport Cruiser, a few centimetres inside her glass: it is curved, leans in towards the roof and
// narrows towards the windscreen. Measured on the model, in the frame of the boat.
static bool boatExpress = false;
float expressIndoors(float3 p) {
    const float x = abs(p.x), x2 = x*x;
    const float screen = -2.95+2.48*max(p.y-1.79,0.0)+0.16*x2*x2;
    const float wall = 1.45-max(p.y-1.55,0.0)*(0.15+0.13*max(1.0-p.z,0.0));
    const float roof = 2.56-0.1*x2-0.2*max(0.3-p.z,0.0);
    if (p.y < 0.6 || p.y > roof || x > wall || p.z < screen) return 0.0;
    return 1.0-smoothstep(0.0,2.6,p.z-3.9);
}

// Behind the windscreen of an open boat, a few centimetres inside her glass. It runs straight across and round both corners
// aft. The walkway between the consoles is open below the gate, and above its sill as far as that stands open. What comes
// through there spreads on its way aft (an estimate). Measured on the models, from the waterline.
static int boatOpen = 0; // 1 the Jet 190, 2 the Bowrider, 3 Gale 38 (galeIndoors)
static float boatGate = 0.0;
float openIndoors(float3 p, float waterline) {
    const bool jet = boatOpen == 1;
    const float x = abs(p.x), sill = jet ? 0.97 : 1.04, up = max(p.y-waterline-sill,0.0);
    const float front = jet ? -0.88+1.21*up : -1.25+1.27*up, round_ = 1.2+1.8*up;
    if (up > (jet ? 0.36 : 0.38) || p.z < front) return 0.0;
    const float2 to = saturate(float2(x/(jet ? 1.07 : 1.08),(front+round_-p.z)/round_));
    if (dot(pow(to,4.8),1.0) > 1.0) return 0.0;
    const float lane = 1.0-smoothstep(0.21,0.29,x-0.25*(p.z-front));
    return (1.0-smoothstep(0.0,2.6,p.z+(jet ? 0.2 : 0.5)))*(1.0-lane*max(boatGate,1.0-smoothstep(-0.06,0.0,p.y-waterline-sill)));
}

// How far a point lies inside a wall ahead and a wall abeam that meet in a corner of this radius: 0 outside.
bool withinCorner(float ahead, float abeam, float round_) {
    const float2 off = max(round_-float2(ahead,abeam),0.0);
    return ahead > 0.0 && abeam > 0.0 && dot(off,off) < round_*round_;
}
// Gale 38 has two dry places, one above the other: the wheelhouse, whose windows lean forward, and the flybridge behind its
// coaming and its low glass. Both lines run through the middle of the walls. Measured on the model, from the waterline.
float galeIndoors(float3 p) {
    const float x = abs(p.x);
    if (p.y > 2.89) {
        const float up = p.y-2.92;
        if (p.y > 4.0 || !withinCorner(p.z-0.10-0.56*up,1.035-0.09*up-x,0.17)) return 0.0;
        return 1.0-smoothstep(0.0,1.6,p.z-1.4);
    }
    const float front = p.y > 1.6 ? -1.20-0.721*(p.y-1.659) : -1.18;
    if (p.y < 0.55 || p.y > 2.39+0.036*(p.z+1.83) || !withinCorner(p.z-front,1.20-x,0.10)) return 0.0;
    return 1.0-smoothstep(0.0,2.6,p.z-3.2);
}

// Where no sea gets to: 1 in her wheelhouse, less in its lee (boatwater::Cabin). A shader whose
// materials carry the cabin in params[1].yzw defines BOAT_CABIN.
float boatIndoors(float3 p, float4 boat) {
    [branch] if (boatExpress) return expressIndoors(p);
    [branch] if (boatOpen == 3) return galeIndoors(p);
    [branch] if (boatOpen > 0) return openIndoors(p,boat.w);
#if defined(BOAT_CABIN)
    const uint3 m = uint3(quenchMaterial.params[1].yzw+0.5);
    if (m.z == 0u) return 0.0;
    const float half_ = 0.01*float(m.z&1023u), top = 0.01*float(m.z>>10u), sill = 0.01*float(m.x>>12u), rake = 0.01*float(m.y>>12u);
    const float foot = 0.01*float(m.x&4095u)-20.48, aft = 0.01*float(m.y&4095u)-20.48;
    const float high = p.y-boat.w;
    if (high > top || abs(p.x) > half_ || p.z < foot+rake*max(high-sill,0.0)) return 0.0;
    return 1.0-smoothstep(0.0,2.6,p.z-aft);
#else
    return 0.0;
#endif
}

// Water that runs over a surface in one piece, in the frame of the boat.
struct WaterSheet {
    float3 tilt;  // what it adds to the unit normal
    float cover;  // the share of the surface under it
    float gather; // how much light its folds throw together there
};

// The sheet on a surface. flow: m/s along it, slope: 0 a deck, 1 a wall, age: s since the water came to this place, size: as
// above. One height field gives the folds, the edges and the holes. It drifts with the flow, which turns with the surface.
// So it is carried on for half a second only and handed over to the next one, or the turns would wind it up into streaks.
void sheetOn(inout WaterSheet w, float share, float3 p, float3 n, float3 flow, float slope, float age, float size, float air,
             float stir, float pixel) {
    // A film thins with the root of the time and faster on a wall, and it tears where it is thinnest.
    const float lasts = lerp(1.9,1.0,slope)*(0.75+0.25*size)/(1.0+0.02*air);
    // A few fingers go on for as long as the sea is known.
    const float level = 1.0-1.38*(1.0-exp(-age/lasts))-0.9*(1.0-smoothstep(0.0,0.12,age))-0.7*smoothstep(4.2,5.6,age);
    [branch] if (level < -0.75) return;
    static const float period = 0.6;
    const float3 seen = 1.0-smoothstep(0.25,0.7,pixel*float3(6.0,14.0,33.0));
    float4 field = 0.0; // the height and its slope in 1/m
    float lines = 0.0, power = 0.0;
    // A crest is never drawn thinner than a pixel and a half.
    const float3 thin = 1.0/max(float3(0.050,0.058,0.080),1.5*pixel*float3(6.0,14.0,33.0));
    [unroll] for (uint j = 0u; j < 2u; ++j) {
        const float clock = quenchFrame.cameraPos.w/period+0.5*float(j)+stir;
        const float turn = floor(clock), part = clock-turn, weight = smoothstep(0.35,0.65,1.0-abs(2.0*part-1.0));
        [branch] if (weight <= 0.0) continue;
        const float3 o = p-flow*((part-0.5)*period)+frac(float3(0.754,0.569,0.430)*(turn+0.5*float(j)))*19.0;
        const float4 wide = waterFold3(o*5.2,41u);
        // Folds with a crest: smooth hollows that meet in a line.
        const float4 middle = waterBroad ? 0.0 : waterFold3(o*14.0+0.35*wide.yzw+3.1,42u);
        const float4 fine = !waterBroad && seen.z > 0.0 ? waterFold3(o*33.0+7.7,43u) : 0.0;
        const float4 folds = waterFold3(o*6.5+0.25*middle.yzw+11.0,44u);
        field += weight*(0.80*seen.x*float4(wide.x,5.2*wide.yzw)+
                         0.75*seen.x*float4(0.26-abs(folds.x),-6.5*sign(folds.x)*folds.yzw)+
                         0.62*(waterBroad ? 0.0 : seen.y)*float4(0.26-abs(middle.x),-14.0*sign(middle.x)*middle.yzw)+
                         0.12*(waterBroad ? 0.0 : seen.z)*float4(0.26-abs(fine.x),-33.0*sign(fine.x)*fine.yzw));
        // Under a crest the light gathers. The fronts that roll down with the water are the steep ones, and between them it
        // runs smooth for a stretch.
        const float front = dot(middle.yzw,flow), rolls = front*front/max(dot(middle.yzw,middle.yzw)*dot(flow,flow),1e-4);
        const float stretch = smoothstep(-0.25,0.30,wide.x);
        const float across = dot(folds.yzw,flow), falls = across*across/max(dot(folds.yzw,folds.yzw)*dot(flow,flow),1e-4);
        const float3 off = float3(folds.x,middle.x,fine.x)*thin;
        lines += weight*(dot(seen*float3(0.75*falls*stretch,lerp(0.2,1.1,rolls)*stretch,0.4*stretch),exp(-off*off))-0.13);
        power += weight*weight;
    }
    field *= rsqrt(power);
    lines *= rsqrt(power);
    const float gap = level+field.x;
    const float cover = smoothstep(-0.05,0.08,gap)*smoothstep(0.0,0.05,age);
    const float high = (0.55+0.45*size)/sqrt(1.0+2.5*max(age,0.0))*saturate(0.35+gap); // mm
    float3 tilt = field.yzw*0.0085*high;
    // It stands on the finish with a rounded edge.
    const float edge = 4.0*cover*(1.0-cover)*(1.0-smoothstep(0.007,0.020,pixel));
    tilt += field.yzw*(0.28*edge/max(length(field.yzw),3.0));
    w.tilt -= share*cover*(tilt-n*dot(tilt,n));
    w.gather += share*cover*(lines*saturate(1.4*high)-0.5*edge);
    w.cover += share*cover;
}

WaterSheet boatSheet(float3 p, float3 n, float3 up, float4 boat, BoatSeas seas, float pixel) {
    WaterSheet w;
    w.tilt = 0.0;
    w.cover = 0.0;
    w.gather = 0.0;
    // It comes from ahead and above. What faces aft lies in the lee, and nothing gets under a ceiling.
    const float faces = smoothstep(-0.45,-0.05,dot(n,float3(0.0,0.54,-0.84)))*(1.0-boatIndoors(p,boat));
    [branch] if (faces <= 0.0 || max(seas.size.x,seas.size.y) <= 0.0) return w;
    const float high = p.y-boat.w;
    const float way = p.z-boat.z+boat.x+0.4*abs(p.x)+0.5*max(high-0.9,0.0); // m from the bow
    const float stir = waterFold3(p*1.3,16u).x;
    const float ragged = 0.9*stir+(waterBroad ? 0.0 : 0.35*waterFold3(p*4.3+2.0,18u).x);
    const float2 age = seas.age-(way+ragged)/max(1.6*seas.air,8.0); // it flies there rather than runs
    // The bow throws the smaller ones over the foredeck and the tubes only.
    const float2 reach = saturate((0.9+0.75*seas.size-high-ragged)*2.0)*lerp(1.0,0.6,saturate(way/(2.0*boat.x)));
    // Down with its weight and aft with the air, both as far as the surface lets it.
    const float3 flow = 1.6*(n*dot(n,up)-up)+(0.45+0.065*seas.air)*(float3(0,0,1)-n*n.z);
    const float slope = sqrt(saturate(1.0-dot(n,up)*dot(n,up)));
    [unroll] for (uint k = 0u; k < 2u; ++k) {
        const float a = age[k], share = faces*reach[k]*(k == 0u ? 1.0 : saturate(1.0-w.cover));
        [branch] if (a <= 0.0 || a > 5.7 || seas.size[k] <= 0.0 || share <= 0.02) continue;
        sheetOn(w,share,p+5.0*float(k),n,flow,slope,a,seas.size[k],seas.air,stir,pixel);
    }
    w.tilt -= n*dot(w.tilt,n);
    w.cover = saturate(w.cover);
    return w;
}

// Rain and spray run down what is steep in threads two to five millimetres wide, each with a drop at its head. They wind
// about and swell and thin on their way. q: metres across the way and along it. Returns what the thread adds across and
// along, and its cover.
float3 threadOn(float2 q, float spacing, float wide, float amount, float pixel, uint k) {
    const float seen = 1.0-smoothstep(0.8,2.2,pixel/wide);
    [branch] if (seen*amount <= 0.0) return 0.0;
    const float slow = waterFold(q*float2(2.9,4.6),20u+k).x, quick = waterFold(q*float2(9.0,23.0)+5.1,24u+k).x;
    const float fine = waterFold(q*float2(17.0,71.0)+9.4,28u+k).x;
    const float u = (q.x+0.036*slow+0.011*quick+0.0022*fine)/spacing, lane = floor(u);
    const float3 own = float3(beadScramble(uint3(uint(int(lane)+32768),k,5u))>>8u)/16777216.0;
    const float3 more = float3(beadScramble(uint3(uint(int(lane)+32768),k,9u))>>8u)/16777216.0;
    const float round_ = 0.5+0.8*own.x; // m from one head to the next
    const float runs = q.y/round_-quenchFrame.cameraPos.w*(0.10+0.16*own.y)/round_+own.z;
    const float turn = floor(runs), behind = (1.0-(runs-turn))*round_;
    const float dice = float(beadScramble(uint3(uint(int(lane)+32768),uint(int(turn)+65536),k)).x>>8u)/16777216.0;
    const float there = saturate((amount-0.9*dice)*8.0);
    [branch] if (there <= 0.0) return 0.0;
    const float tail = round_*lerp(0.25,0.9,more.x);
    // A drop of its own at the head, a neck behind it, then a thread that breaks up towards its end.
    const float drop = 1.35*wide, ahead = saturate(behind/(2.0*drop));
    const float ball = drop*2.0*sqrt(max(ahead*(1.0-ahead),0.0));
    const float body = wide*saturate((behind-0.9*drop)/drop)*clamp(0.62+0.9*waterFold(float2(lane*3.7,q.y*46.0),32u+k).x-0.45*behind/tail,0.0,1.0);
    const float r = max(ball,body);
    [branch] if (r < 0.12*wide || behind > tail) return 0.0;
    const float x = (frac(u)-lerp(0.25,0.75,more.y))*spacing/r;
    const float aa = min(0.7,1.2*pixel/r);
    const float cover = seen*there*(1.0-smoothstep(1.0-aa,1.0+0.3*aa,abs(x)))*(1.0-smoothstep(0.8*tail,tail,behind));
    const float head = ball > body ? 1.0-2.0*ahead : 0.0;
    return float3(clamp(x,-1.0,1.0)*0.62,0.5*head,1.0)*cover;
}

void boatThreads(inout WaterBeads w, float3 p, float3 n, float3 up, float amount, float air, float pixel, bool pane) {
    const float slope = sqrt(saturate(1.0-dot(n,up)*dot(n,up)));
    amount *= smoothstep(0.30,0.75,slope);
    [branch] if (amount < 0.02 || pixel > 0.012) return;
    const bool side = abs(n.x) > abs(n.z);
    // The air of the way bends them aft. Upright threads dry up as she gathers way before the leaning ones start, so that
    // no thread turns and no two cross.
    const uint k = side && air > 8.0 ? 1u : 0u;
    amount *= side ? smoothstep(0.0,2.5,abs(air-8.0)) : 1.0;
    [branch] if (amount < 0.02) return;
    const float2 to = normalize(float2(k == 0u ? 0.03 : 0.75,-1.0));
    const float3 along = side ? float3(0.0,to.y,to.x) : float3(0,-1,0), across = side ? float3(0.0,to.x,-to.y) : float3(1,0,0);
    const float2 q = float2(dot(p,across),dot(p,along));
    float3 t = threadOn(q,0.062,0.0021,amount,pixel,k);
    // A hull carries off more water than a pane, some of it in broader streams.
    [branch] if (!pane) {
        const float3 broad = threadOn(q+0.31,0.19,0.0042,0.8*amount,pixel,k+2u);
        t = broad.z > t.z ? broad : t;
    }
    [branch] if (t.z > w.cover) {
        const float3 tilt = t.x*across+t.y*along;
        w.tilt = lerp(w.tilt,(tilt-n*dot(tilt,n))/max(t.z,1e-3),t.z);
        w.rim = lerp(w.rim,abs(t.x)/(0.62*max(t.z,1e-3)),t.z);
        w.run = t.z*(1.0-saturate(2.0*abs(t.y)));
        w.cover = t.z;
    }
}

#if !QUENCH_SURFACE_HIT
// How open a place on her is to the rain, 0 to 1. The engine remembers how far down the rain has come lately at a place in the
// world (quenchRainExposureLately), and there a boat under way brings her roof along: at 24 knots drops stood on the rail in
// the wheelhouse of Gale 38. So only the roof over her now counts. A texel of the map is 25 cm wide. The most open of four places
// around the point decides, so that a rail or an aerial leaves no dry stripe that swings over the deck as she rolls.
// An aircraft that flies meets the rain from ahead, and carries hers above the clouds that it fell from (airframe.hlsl).
static float rainAloft = 0.0;
float rainOpen(float3 P) {
    [branch] if (rainAloft > 0.5) return 1.0;
    const float reach = quenchFallReach(P.y);
    const float3 m = quenchRainMapPos(P);
    if (any(m < 0.0) || any(m > 1.0)) return reach;
    static const float aside = 0.12/128.0; // m over the width of the map
    float top = 0.0;
    [unroll] for (int k = 0; k < 4; ++k)
        top = max(top,quenchRainOccluder(quenchCloudShadowMap,quenchCloudShadowSampler,m.xy+aside*float2(k&1 ? 1 : -1,k&2 ? 1 : -1)));
    return reach*saturate(1.0-(m.z-top)*quenchFrame.rain.y/QUENCH_RAIN_COVER_DEPTH);
}

// What boatWater leaves for boatRain. Below 0: no finish of a boat.
static float rainKind = -1.0, rainOwn = -1.0, rainAt = -1.0;

// In place of the engine's quenchApplyRain, which the surface entries call after the surface. It wets by the ground under a surface
// and by the memory above. A boat that has come out of a shower has other water on her than the dry place she has reached.
// With water of her own lacquer and steel hardly darken, teak and canvas do.
void boatRain(inout QuenchSurface s, QuenchSurfaceInput i) {
    [branch] if (rainKind < 0.0) {
        quenchApplyRain(s,i);
        return;
    }
    [branch] if (quenchFrame.rain.x <= 0.0 || quenchFrame.rain.w <= 0.0 || quenchMaterial.weather.x <= 0.0) return;
    const bool own = rainOwn >= 0.0;
    const float fallen = own ? rainOwn : quenchWetnessAt(quenchCloudShadowMap,quenchCloudShadowSampler,i.world.xz).r;
    [branch] if (fallen <= 0.0) return;
    const float open = rainAt >= 0.0 ? rainAt : rainOpen(i.world+i.normal*0.3);
    const float wet = saturate(fallen*quenchMaterial.weather.x)*open*lerp(0.6,1.0,saturate(i.normal.y));
    const float porous = (1.0-s.metallic)*(!own || rainKind > 2.5 ? 1.0 : (rainKind > 1.5 ? 0.45 : 0.12));
    s.albedo *= lerp(1.0,0.55,wet*porous);
    s.roughness = lerp(s.roughness,min(s.roughness,max(0.12,0.4*s.roughness)),wet);
}
#define quenchApplyRain boatRain

// The same for the snow, in place of quenchApplySnow. It lay on the levers in the wheelhouse after a run.
void boatSnow(inout QuenchSurface s, QuenchSurfaceInput i) {
    [branch] if (rainKind < 0.0) {
        quenchApplySnow(s,i);
        return;
    }
    [branch] if (quenchFrame.snow.x <= 0.0 || quenchMaterial.weather.w <= 0.0 || rainAloft > 0.5) return;
    const float lies = quenchSnowAt(quenchCloudShadowMap,quenchCloudShadowSampler,i.world.xz)*quenchMaterial.weather.w;
    [branch] if (lies <= 0.0) return;
    const float amount = quenchSnowAmount(i.world,i.normal,lies*rainOpen(i.world+i.normal*0.3),distance(i.world,quenchFrame.cameraPos.xyz));
    s.albedo = lerp(s.albedo,float3(0.82,0.85,0.9),amount);
    s.roughness = lerp(s.roughness,0.7,amount);
    s.metallic *= 1.0-amount;
    s.normal = normalize(lerp(s.normal,i.normal,amount));
    s.emissive *= 1.0-amount;
    s.anisotropy *= 1.0-amount;
}
#define quenchApplySnow boatSnow
#endif

// The water on a finish. kind: WATER_*, boat: as in sprayReach, state: x what boatWet reads, y the clock.
// Returns the drops for what the caller has to do itself (a pane of glass).
static float boatAir = -1.0, boatCovered = 0.0; // from boatSea, for a boat that takes seas

// Seen along the surface, running water is one bright mirror: its near folds hide the far ones. Without that each small fold
// caught either the sky or the dark side of the sea there, and a wet black tube looked as if it had frost on it.
float foldsSeen(QuenchSurfaceInput i) { return lerp(0.12,1.0,smoothstep(0.08,0.55,abs(dot(i.normal,i.view)))); }

WaterBeads boatWater(inout QuenchSurface s, QuenchSurfaceInput i, float kind, float4 boat, float2 state) {
    WaterBeads w;
    w.tilt = 0.0;
    w.cover = 0.0;
    w.rim = 0.0;
    w.unseen = 0.0;
    w.run = 0.0;
#if !QUENCH_SURFACE_HIT
    const bool raining = quenchFrame.rain.x > 0.0 && quenchFrame.rain.w > 0.0;
    const float2 on = boatWet(state.x);
    rainKind = kind;
    if (kind > 0.5) rainOwn = on.y;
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
    float spray = sprayReach(p,n,boat,on.x);
    // One steel serves the rails outside Gale 38 and the one over her dash: drops stood on that.
    if (boatOpen == 3 && p.y < 2.89 && p.z < 3.2) spray *= 1.0-galeIndoors(p);
    float fallen = 0.0, open = 0.0;
    [branch] if (raining) {
        const float3 outward = behind ? -i.normal : i.normal;
        fallen = quenchWetnessAt(quenchCloudShadowMap,quenchCloudShadowSampler,i.world.xz).r;
        if (on.y >= 0.0) fallen = on.y;
        [branch] if (fallen > 0.0) open = rainAt = rainOpen(i.world+outward*0.3);
    }
    [branch] if (kind > 2.5) {
        // What the rain has soaked darkens in boatRain.
        s.albedo *= 1.0-0.34*spray;
        s.roughness = lerp(s.roughness,min(s.roughness,0.42),0.7*spray);
        return w;
    }
    float amount = spray;
    [branch] if (raining) {
        const float3 outward = behind ? -i.normal : i.normal;
        amount = 1.0-(1.0-amount)*(1.0-saturate(1.2*fallen)*open*lerp(0.55,1.0,saturate(outward.y)));
    }
    // Where seas come over her, all that lies outside stays wet long after they have run off: a thin film that darkens the
    // finish and mirrors the sky, with threads running down. The roof is the first to dry.
    float soaked = 0.0;
    [branch] if (boatAir >= 0.0 && on.x > 0.0) {
        const float from = lerp(0.03,0.42,saturate((p.y-boat.w-0.5)/1.4));
        soaked = smoothstep(from,from+0.22,on.x)*smoothstep(-0.6,-0.1,n.y-0.4*n.z)*(1.0-boatIndoors(p,boat));
        amount = max(amount,0.85*soaked);
        [branch] if (!pane && soaked > 0.0) {
            const float film = soaked*(1.0-boatCovered);
            const float pale = saturate(1.4*dot(s.albedo,float3(0.21,0.72,0.07)));
            const float3 ripple = waterBroad ? 0.0 : waterFold3(p*float3(11.0,6.0,11.0),46u).yzw*(1.0-smoothstep(0.02,0.06,pixel));
            s.normal = normalize(s.normal-foldsSeen(i)*lerp(0.014,0.008,pale)*film*mul(ripple-n*dot(ripple,n),i.axes));
            s.albedo *= lerp(1.0,kind > 1.5 ? 0.66 : 0.84,film);
            s.roughness = lerp(s.roughness,min(s.roughness,0.3),0.7*film);
            s.coat = lerp(s.coat,1.0,film);
            s.coatRoughness = lerp(s.coatRoughness,min(s.coatRoughness,0.09),film);
            s.coatReflectance = lerp(s.coatReflectance,0.02,film*(1.0-s.coat));
        }
    }
    amount *= 1.0-boatCovered; // no drop stands in water that runs
    [branch] if (amount < 0.004) return w;
    const bool matt = kind > 1.5;
    const float3 up = mul(i.axes,float3(0,1,0));
    w = waterBeads(p,n,up,amount,state.y,matt ? 0.62 : 0.90,pixel);
    [branch] if (boatAir >= 0.0 && !waterBroad) boatThreads(w,p,n,up,saturate(1.3*amount-0.25)*(1.0-boatIndoors(p,boat)),boatAir,pixel,pane);
    if (behind) w.tilt -= 2.0*n*dot(w.tilt,n);
    // Far away: the mirror image blurs where the drops are too small to see.
    const float haze = w.unseen*(1.0-w.cover)*(1.0-soaked);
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

// A sea that runs off her, for the finishes of a boat that takes them (boatwater::Seas). Call it ahead of boatWater.
WaterSheet boatSea(inout QuenchSurface s, QuenchSurfaceInput i, float kind, float4 boat, float4 custom) {
    WaterSheet w;
    w.tilt = 0.0;
    w.cover = 0.0;
    w.gather = 0.0;
#if !QUENCH_SURFACE_HIT
    [branch] if (custom.x < 1.0 || kind < 0.5) return w;
    const BoatSeas seas = boatSeas(custom);
    boatAir = seas.air;
    boatGate = seas.gate;
    [branch] if (max(seas.size.x,seas.size.y) <= 0.0) return w;
    const float3 p = i.local;
    const float2 stride = float2(length(ddx(p)),length(ddy(p)));
    float3 n = i.localNormal;
    // A pane is wet on its outside, also when seen from the wheel.
    const bool behind = kind == WATER_PANE && n.x*p.x+0.5*n.y-0.6*n.z < 0.0; // the windows of Gale 38 lean forward
    if (behind) n = -n;
    w = boatSheet(p,n,mul(i.axes,float3(0,1,0)),boat,seas,sqrt(stride.x*stride.y));
    [branch] if (w.cover <= 0.004) return w;
    boatCovered = w.cover;
    if (kind == WATER_PANE) return w;
    const bool matt = kind > 1.5;
    // Clear water: it darkens what is under it, and its folds are lenses that throw the light into lines. No line gets
    // brighter than the dry finish. The finish keeps its own shape under the water, which shows most on a pale one.
    // On a strong colour the sky in a fold that leans up is a pale spot, and many of them looked like paint that peels off.
    const float pale = saturate(1.4*dot(s.albedo,float3(0.21,0.72,0.07)));
    const float vivid = smoothstep(0.12,0.35,max(s.albedo.r,max(s.albedo.g,s.albedo.b))-min(s.albedo.r,min(s.albedo.g,s.albedo.b)));
    const float3 up = mul(i.axes,float3(0,1,0));
    w.tilt -= 0.8*vivid*up*max(dot(w.tilt,up),0.0)*sqrt(saturate(1.0-dot(n,up)*dot(n,up)));
    s.normal = normalize(s.normal+foldsSeen(i)*lerp(1.0,0.4,max(pale,0.6*vivid))*mul(w.tilt,i.axes));
    s.albedo *= lerp(1.0,clamp((matt ? 0.70 : 0.86)*(1.0+0.28*w.gather/max(w.cover,0.01)),0.5,1.0),w.cover);
    s.roughness = lerp(s.roughness,min(s.roughness,0.3),0.7*w.cover);
    s.coat = lerp(s.coat,1.0,w.cover);
    s.coatRoughness = lerp(s.coatRoughness,0.05,w.cover);
    s.coatReflectance = lerp(s.coatReflectance,0.02,w.cover);
#endif
    return w;
}

// How much of a mirror a finish is that seas run over, for the filters of the sun.
float boatGloss(QuenchSurface s) {
    return boatAir >= 0.0 ? 1.0-smoothstep(0.12,0.35,s.coat > 0.05 ? s.coatRoughness : s.roughness) : 0.0;
}

// The same on a pane one looks through. The shading cannot bend the view behind it. But a drop on glass is a strong lens
// that shows the whole scene upside down: the sea in its upper half, the sky in its lower half, whatever lies behind.
void glassWater(inout QuenchSurface s, QuenchSurfaceInput i, float4 boat, float4 custom) {
    const WaterSheet sea = boatSea(s,i,WATER_PANE,boat,custom);
    const WaterBeads w = boatWater(s,i,WATER_PANE,boat,custom.yz);
#if !QUENCH_SURFACE_HIT
    [branch] if (sea.cover > 0.0) {
        // Its folds bend the horizon up and down: bright where they show the sky, dark where they show the water.
        const float bend = -dot(sea.tilt,float3(0,1,0))/max(sea.cover,0.01);
        const float light = clamp(sea.gather/max(sea.cover,0.01),-0.8,1.0);
        const float3 image = quenchFrame.skyAmbient.rgb*clamp(0.46+1.3*bend+0.40*light,0.12,1.0);
        const float veil = sea.cover*saturate(0.20+1.1*length(sea.tilt)+0.30*abs(light));
        s.emissive = lerp(s.emissive,image,veil);
        s.albedo = lerp(s.albedo,0.0,veil);
        s.opacity = lerp(s.opacity,1.0,veil);
        s.normal = normalize(s.normal+0.6*mul(sea.tilt,i.axes));
    }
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
        // A thread bends the view sideways only: the scene stays where it is in its middle and goes at its edges.
        s.opacity = max(s.opacity,lerp(s.opacity,lerp(0.80,0.20+0.55*w.rim*w.rim,saturate(w.run/w.cover)),w.cover));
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
