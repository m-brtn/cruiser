// Both meshes test the same pixel against the same threshold. With temporal AA the
// pattern moves every frame and resolves to an even blend. Without it and in the
// shadow maps a fixed pattern avoids flicker.
// A negative custom.y stores detail - 1 outside the plant wind range.
#if !QUENCH_SURFACE_HIT
float coveragePattern(float2 pixel) {
#if !defined(QUENCH_ENTRY_surface_shadow_fs)
    // A passing crown can move in step with the diagonals of the pattern. Stagger them
    // across the screen while keeping the same decision for both levels at each pixel.
    const float phase = floor(64.0 * hash12(floor(pixel * 0.25)));
    pixel += (5.588238 * fmod(quenchFrame.options.y, 64.0) + phase) * quenchFrame.options.z;
#endif
    return ign(floor(pixel));
}

void cayCoverage(QuenchSurfaceInput i, bool horizon) {
    if (i.custom.y < 0.0) {
        const bool fine = coveragePattern(i.pixel) < 1.0 + i.custom.y;
        if (fine == horizon) discard;
    }
}

// Overlapping tree LODs must get complementary pixels in both game modes.
// The instance alpha carries coverage, not translucency.
void treeCoverage(inout QuenchSurfaceInput i, float level) {
    const float fine = i.color.a - 1.0;
    if (fine > 0.0 && fine < 1.0 && (coveragePattern(i.pixel) < fine) != (level < 0.0)) discard;
    i.color.a = 1.0;
}
#endif

// The town's static sky visibility at grade and 4 and 8 metres above it (Waterfront::shelter).
// Blend out at the top and the edges. World positions follow the moving leaves through the volume.
float2 islandUV(float2 p) {
    return (p + float2(192,152)) * float2(2.0,1.5) / float2(1280,2048);
}

float islandShade(float3 p) {
    const float2 uv = islandUV(p.xz);
    const float edge = saturate(min(min(uv.x,uv.y),min(1.0-uv.x,1.0-uv.y))*32.0);
    const float3 cover = quenchTexture3.SampleLevel(quenchSampler3,uv,0.0).rgb;
    const float h = (p.y-1.65)*0.25;
    const float lower = lerp(cover.r,cover.g,smoothstep(0.0,1.0,h));
    const float upper = lerp(cover.b,1.0,smoothstep(2.0,3.0,h));
    return lerp(1.0,lerp(lower,upper,smoothstep(1.0,2.0,h)),edge);
}
