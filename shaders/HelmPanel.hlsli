// Saltwind dual helm. All coordinates used for the printed glass are native
// texels, with the origin at top left. Sample only the figure under this pixel.
static const float2 helmTexel = 1.0 / float2(4096,1024);

float3 helmReadout(float2 p, float4 values) {
    const float2 dx = ddx(p), dy = ddy(p);
    const float3 glass = quenchTexture1.SampleGrad(quenchSampler1,(32.0+p)*helmTexel,dx*helmTexel,dy*helmTexel).rgb;
    const bool speed = p.x < 868.0;
    const bool depth = !speed && p.y > 506.0;
    const float3 ink = speed ? float3(.19,1,.75) : depth ? float3(1,.61,.19) : float3(.86,.95,1);
    const int value = int(speed ? values.x : depth ? values.z : values.y);
    const float2 cell = speed ? float2(219,334) : float2(135,187);
    const int slot = speed ? (p.x < 326.0 ? 0 : p.x < 552.0 ? 1 : 2)
                           : (p.x < 1074.0 ? 0 : p.x < 1220.0 ? 1 : 2);
    const float2 centre = speed ? float2(slot==0 ? 227 : slot==1 ? 425 : 680,502)
                                : float2(slot==0 ? 1006 : slot==1 ? 1142 : depth ? 1342 : 1278,depth ? 709 : 378);
    const float2 local = (p-centre)/cell;
    float3 light = glass;
    [branch] if (all(abs(local)<0.49) && !(slot==0 && value<100 && (speed || depth))) {
        const int digit = slot==0 ? value/100 : slot==1 ? (value/10)%10 : value%10;
        const float2 scale = float2(140,192)*helmTexel;
        const float2 mask = float2(1670+140*digit,916)*helmTexel + scale*local;
        light = lerp(light,ink,quenchTexture1.SampleGrad(quenchSampler1,mask,scale*dx/cell,scale*dy/cell).r);
    }
    const float aa = max(1.0,max(length(dx),length(dy)));
    const float end = 106.0 + 695.0*saturate(values.x/500.0);
    const float bar = max(abs(p.y-751.0)-9.0,max(106.0-p.x,p.x-end));
    return lerp(light,ink,1.0-smoothstep(-aa,aa,bar));
}

QuenchSurface helmPanel(QuenchSurface s, QuenchSurfaceInput i, int serial, float night) {
    const float4 values = quenchMaterial.params[2];
    const bool live = serial>0 && values.w == -float(serial);
    const float front = smoothstep(.91,.995,i.color.b);
    s.albedo = float3(.016,.020,.023);
    s.roughness = .56;
    [branch] if (i.color.a > .36) {
        const float2 extent = float2(808,416);
        const float2 p = (float2(3232,48)+saturate(i.uv)*extent)*helmTexel;
        const float3 radio = quenchTexture1.SampleGrad(quenchSampler1,p,
            ddx(i.uv)*extent*helmTexel,ddy(i.uv)*extent*helmTexel).rgb;
        if (all(i.uv>0.0) && all(i.uv<1.0)) {
            const bool lcd = all(i.uv>float2(.058,.118)) && all(i.uv<float2(.558,.63));
            s.albedo = lerp(s.albedo,radio,front*(lcd ? .06 : 1.0));
            if (live && lcd) s.emissive = radio*lerp(1.7,.58,night)*front;
        }
    } else if (i.color.a > .345) {
        s.albedo = float3(.004,.008,.010);
        s.roughness = .23;
        if (live) s.emissive = helmReadout(i.uv*float2(1536,960),values)*front*lerp(2.4,.74,night);
    } else {
        const bool right = i.uv.x>.2055;
        const float2 q = i.uv-float2(right?.273:.138,.032);
        const float2 texels = float2(8000,-8000);
        const float2 p = (float2(right?2800:2000,400)+q*texels)*helmTexel;
        const float2 dx = ddx(i.uv)*texels*helmTexel, dy = ddy(i.uv)*texels*helmTexel;
        [branch] if (dot(q,q)<.0025) {
            const float3 face = quenchTexture1.SampleGrad(quenchSampler1,p,dx,dy).rgb;
            s.albedo = lerp(s.albedo,face,front);
            s.roughness = .31;
            if (live) s.emissive = front*(.36+.49*night)*face;
        }
    }
    return s;
}

// Project the authored double lockstitch at its real pitch around the
// existing cover. Differentiate the unwrapped run before repeating it.
float helmPadImpression(float2 uv, float3 dimensions, float pixel) {
    [branch] if(pixel>=.012 || dimensions.z<=0) return 0;
    const float2 p = abs(uv) - dimensions.xy + .136;
    const float2 radius = max(p,0.0);
    const float d = length(radius) + min(max(p.x,p.y),0.0) - .060;
    const float2 centre = uv - float2(dimensions.z,dimensions.y - .138);
    const float visible = 1.0 - smoothstep(.003,.012,pixel);
    float impression = 0;
    [branch] if (abs(d) < .013) {
        const float arc = .060*atan2(radius.x,max(radius.y,1.e-6));
        const float2 run = float2(arc + min(p.x,0.0) - min(p.y,0.0),d)*4000.0;
        const float2 patch = float2(3280.0 + 128.0*frac(run.x/128.0),608.0 + run.y);
        impression = quenchTexture1.SampleGrad(quenchSampler1,patch*helmTexel,
                       ddx(run)*helmTexel,ddy(run)*helmTexel).r - .503;
        impression *= 1.0-smoothstep(.011,.013,abs(d));
    } else if (all(abs(centre)<float2(.070,.020))) {
        const float2 mark = (float2(3752,608) + centre*4000.0)*helmTexel;
        impression = quenchTexture1.SampleGrad(quenchSampler1,mark,ddx(mark),ddy(mark)).r - .503;
        impression *= 1.0-smoothstep(.016,.020,max(abs(centre.x)-.05,abs(centre.y)));
    }
    return impression * visible;
}
