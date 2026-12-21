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
