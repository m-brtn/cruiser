// Saltwind's LOD0 visibility and diffuse transfer integrals. The frame is
// the design waterline, with X to starboard and Z aft. No light direction,
// atmospheric colour or exposure is baked into the two data textures.
#ifndef CRUISER_CABIN_LIGHT
#define CRUISER_CABIN_LIGHT
static const float2 fieldTexel = 1.0 / float2(512.,1040.);

float3 cabinFraction(float3 p, float sport) {
    const float3 low = lerp(float3(-3.15,5.619,-4.55),float3(-1.68,.910,-1.035),sport);
    const float3 span = lerp(float3(6.30,2.086,8.97),float3(3.36,1.702,4.44),sport);
    return (p-low)/span;
}

// Smoothly reconstruct a cosine lobe from its six axial integrals.
struct Transfer {
    float3 pos;
    float3 neg;
    float3 diffusePos;
    float3 diffuseNeg;
};

float cubeLobe(float3 d, float3 pos, float3 neg) {
    return dot(d*d, lerp(neg,pos,step(0.,d)));
}

float4 fieldLayer(float2 a, float2 b, float t) {
    const float4 low = quenchTexture3.SampleLevel(quenchSampler3,a*fieldTexel,0.);
    const float4 high = quenchTexture3.SampleLevel(quenchSampler3,b*fieldTexel,0.);
    return lerp(low, high, t);
}

Transfer roomTransfer(float3 fraction) {
    const float3 q = saturate(fraction);
    const float layer = q.y*23.;
    const int row = min(22,int(layer));
    const float t = layer-float(row);
    const float2 xy = .5+q.xz*float2(63.,79.);
    float2 a = xy+float2(row%8,row/8)*float2(64.,80.);
    float2 b = xy+float2((row+1)%8,(row+1)/8)*float2(64.,80.);
    const float2 skip = float2(0.,240.);
    const float4 plus = fieldLayer(a,b,t);
    const float4 minus = fieldLayer(a+skip,b+skip,t);
    const float4 crossReturn = fieldLayer(a+skip*2,b+skip*2,t);
    Transfer field;
    field.pos = plus.rgb;
    field.neg = minus.rgb;
    field.diffusePos = float3(plus.a,crossReturn.xy);
    field.diffuseNeg = float3(minus.a,crossReturn.zw);
    return field;
}

Transfer floorTransfer(float2 fraction, out float contact) {
    const float2 xy = float2(.5,720.5)+saturate(fraction)*float2(255.,319.);
    const float4 up = quenchTexture3.SampleLevel(quenchSampler3,xy*fieldTexel,0.);
    const float4 fore = quenchTexture3.SampleLevel(quenchSampler3,(xy+float2(256,0))*fieldTexel,0.);
    Transfer field;
    field.pos = float3(up.b,up.r,fore.r);
    field.neg = float3(up.a,0,fore.g);
    field.diffusePos = up.ggg;
    field.diffuseNeg = fore.aaa;
    contact = fore.b;
    return field;
}

// The field holds the big cruiser with its roof open. The sliding panel is privacy glass, which passes a quarter of the
// light (RoofPanel::passes): `shut` is the share of its way that it still covers. The opening in the boat's frame:
static const float roofPasses = .25, roofHeight = 2.64;
static const float2 roofFore = float2(-1.005,-.818), roofAft = float2(1.005,.946);

// What a level rectangle adds to the six axial integrals of a point below it, its corners given over its height: form
// factors in closed form. The part of it that lies behind an axis does not count there.
void rectangleLobes(float2 lo, float2 hi, out float3 pos, out float3 neg) {
    const float4 a = float4(lo.x,hi.x,lo.x,hi.x), b = float4(lo.y,lo.y,hi.y,hi.y);
    const float4 ra = rsqrt(1.+a*a), rb = rsqrt(1.+b*b);
    const float4 across = ra*atan(b*ra), along = rb*atan(a*rb), sides = atan(float4(lo,hi));
    const float4 level = a*across+b*along, x = sides.yyww-across, z = sides.xzxz-along;
    const float2 dx = x.zw-x.xy, dz = float2(z.y-z.x,z.w-z.z);
    pos = float3((hi.x>0.?dx.y:0.)-(lo.x>0.?dx.x:0.), level.x-level.y-level.z+level.w,
                 (hi.y>0.?dz.y:0.)-(lo.y>0.?dz.x:0.))*(.5/QUENCH_PI);
    neg = float3((lo.x<0.?dx.x:0.)-(hi.x<0.?dx.y:0.), 0., (lo.y<0.?dz.x:0.)-(hi.y<0.?dz.y:0.))*(.5/QUENCH_PI);
}

// Takes from the field what the panel keeps out, and returns how much of the light on a surface remains.
float shadeUnderRoof(inout Transfer field, float3 p, float3 n, float shut) {
    const float below = roofHeight-p.y;
    if (below < .05) return 1.;
    const float before = cubeLobe(n,field.pos,field.neg)+cubeLobe(n,field.diffusePos,field.diffuseNeg);
    float3 pos, neg;
    rectangleLobes((float2(roofFore.x,lerp(roofAft.y,roofFore.y,shut))-p.xz)/below,(roofAft-p.xz)/below,pos,neg);
    field.pos -= (1.-roofPasses)*min(field.pos,pos);
    field.neg -= (1.-roofPasses)*min(field.neg,neg);
    // Over half of the light that the room throws back came in by the roof.
    const float bounced = 1.-(1.-roofPasses)*.55*shut;
    field.diffusePos *= bounced;
    field.diffuseNeg *= bounced;
    return (cubeLobe(n,field.pos,field.neg)+cubeLobe(n,field.diffusePos,field.diffuseNeg))/max(before,.001);
}

// The panel in a mirror image of the openings.
float roofInMirror(float3 p, float3 r, float roughness, float shut) {
    if (r.y < .02 || p.y > roofHeight-.05) return 1.;
    const float way = (roofHeight-p.y)/r.y, soft = .03+way*roughness;
    const float2 at = p.xz+r.xz*way;
    const float2 lo = float2(roofFore.x,lerp(roofAft.y,roofFore.y,shut));
    const float2 inside = smoothstep(-soft,soft,at-lo)*smoothstep(-soft,soft,roofAft-at);
    return 1.-(1.-roofPasses)*inside.x*inside.y;
}

float3 cabinIrradiance(Transfer field, float3 n, float3 localSun, float3 sunlight, float3 ambient) {
    const float sky = cubeLobe(n,field.pos,field.neg);
    const float wall = cubeLobe(n,field.diffusePos,field.diffuseNeg);
    const float aperture = cubeLobe(localSun,field.pos,field.neg);
    const float3 daylight = quenchFrame.skyAmbient.rgb;
    const float3 warm = float3(1.,.79,.57);
    // Cloud-attenuated direct light reflected from the water and sunlit
    // fibreglass, then a short path via the nearby wood and upholstery.
    const float3 down = sunlight*(saturate(quenchFrame.sunDir.y)*quenchFrame.sunDir.w/QUENCH_PI);
    const float3 horizon = daylight*2.35 + down*float3(.37,.54,.58);
    const float3 secondary = (daylight*2.45 + down*(.83+aperture))*warm;
    const float3 room = horizon*sky + secondary*wall;
    // Keep the grid's long paths and live local lighting. With sky alone the
    // aperture field carries more weight and restores occlusion under the roof.
    const bool probes = (uint(quenchFrame.options.w) & 32u) != 0u;
    return probes ? ambient*.86 + room*.72 : ambient*.42 + room;
}
#endif
