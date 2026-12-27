// The same crushed rock shows through the binder and exposed concrete.
// Use the continuous derivatives before wrapping the tile. The crack field
// in alpha spans several metres instead of repeating at the grain scale.
float4 roadSample(float2 uv) {
    return quenchTexture2.SampleGrad(quenchSampler2,frac(uv),ddx(uv),ddy(uv));
}
void aggregateNormal(inout QuenchSurface s, float2 slope, float3 axis, float3 across) {
    const float3 bump = axis*slope.x + across*slope.y;
    s.normal = normalize(s.normal+bump-s.normal*dot(s.normal,bump));
}
float fractureDepth(float2 p, float wash, float grit) {
    const float2 bend = float2(valueNoise(p*0.49),valueNoise(p.yx*0.6+33.4));
    return roadSample((p+0.48*bend+0.046*wash+0.011*grit)/8.71).a;
}

// Two passes over the town aggregate, with a different scale and bearing
// on the coarse stones. The finish that uses them supplies its own lanes.
void crushedStone(float2 p, float grit, float wash, out float gravel,
                  out float stone, out float bloom, out float2 slope) {
    const float4 rock = roadSample(p*0.83);
    const float4 coarse = roadSample(float2(0.351*p.x+0.252*p.y,0.351*p.y-0.252*p.x));
    gravel = rock.b-0.44;
    stone = 0.21*grit+0.97*gravel+0.48*(coarse.b-0.44);
    bloom = valueNoise(p*0.23+wash*0.09)-0.5;
    const float2 big = coarse.rg-0.5;
    slope = 1.57*(rock.rg-0.5)+0.91*float2(0.81*big.x-0.585*big.y,0.585*big.x+0.81*big.y);
}
