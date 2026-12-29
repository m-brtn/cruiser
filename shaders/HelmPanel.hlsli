// Saltwind dual helm. All coordinates used for the printed glass are native
// texels, with the origin at top left. Sample only the figure under this pixel.
static const float2 helmTexel = 1.0 / float2(4096,1024);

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
