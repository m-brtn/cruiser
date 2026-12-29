// Alternate Saltwind sheets. The studio uses the emissive slot and,
// for Jet 190 and Squall 33, the unused metallic-roughness slot. At sea that slot belongs to the caustics.
void livery(inout QuenchSurface s, QuenchSurfaceInput i) {
#if !QUENCH_SURFACE_HIT
    const float code = quenchMaterial.params[0].x;
    const bool studio = code < 0.;
    const float mode = abs(code);
    if (studio && (mode == 3. || mode == 5.)) {
        s.roughness = quenchMaterial.surface.x;
        s.metallic = quenchMaterial.surface.y;
    }
    if (code == 0. || (studio && i.custom.w < 4096.)) return;
    if (mode <= 2. || mode == 7.) {
        // Sport Cruiser and Cay have complete alternate colour atlases. At
        // sea they replace the base map directly, including the original print.
        s.albedo = i.color.rgb * quenchMaterial.baseColor.rgb * quenchTexture3.Sample(quenchSampler3,i.uv).rgb;
        return;
    }
    if (!studio && mode != 6.) {
        s.roughness = quenchMaterial.surface.x;
        s.metallic = quenchMaterial.surface.y;
    }
    // Jet uses its original UV islands with the bow on the right. Project
    // the remaining sheets in local metres with the bow on the left.
    float2 uv;
    float cover = 1.;
    if (mode == 3.) {
        const bool port = i.uv.y >= .5;
        uv = float2(port ? 1.-i.uv.x : i.uv.x,frac(2.*i.uv.y));
        // Retain Bluefin's transom signature, dials and both registration prints.
        if ((!port && uv.x>.71 && uv.y>.70) || (port && i.uv.x<.30 && i.uv.y>.82)) return;
        // Follow the 11.6 degree slant of the lettering on the atlas.
        if (abs(uv.x-.267)<.033 && abs(uv.y-.543+1.23*(uv.x-.267))<.032)
            cover = 1.-smoothstep(.01,.80,s.albedo.r);
    } else if (mode == 4.) {
        uv = float2(.5+(i.local.z+.019442)/7.,(1.38-i.local.y+.385)/1.75);
        cover = smoothstep(.06,.13,i.color.g)*(1.-smoothstep(.31,.52,i.color.g));
    } else if (mode == 5.) {
        // The rigid sides below the windows, including the inlaid name. Leave the rubber,
        // foredeck, window frames, liner and the dark quarter carrying the number alone.
        const float h = i.local.y-.5604, aft = i.local.z-.038;
        if (h < .53 || h > 1.36 || aft < -2.22 || aft > .20 ||
            abs(i.local.x) < .84 || i.local.x*i.localNormal.x < .30) return;
        // Match the stock ivory ground on the name sheet and the adjacent gelcoat.
        // The lettering remains in the original atlas at every mip level.
        // The narrow teal pinstripe is part of the factory gelcoat.
        cover = i.color.g > i.color.r+.3 ? 1. : saturate(s.albedo.r/.839);
        // Apex is drawn at the scale of the wheelhouse. Sandstone takes a strip from a full elevation.
        const bool apex = studio ? i.custom.w >= 8192. : quenchMaterial.params[0].y == 2.;
        if (apex) {
            uv = float2((aft+2.35)/2.56, (1.42-h)/1.024);
        } else {
            const float run = aft - max(h-.805,0.)*(210./496.);
            uv = float2((run+2.32)/3.45, (238.-min(h-.805,.105)*186.)/512.);
        }
    } else {
        uv = float2(.5+i.local.z/10.,(1.8-i.local.y+(studio ? 1.309 : 0.))/2.5);
        cover = smoothstep(.018,.11,s.albedo.r-1.6*max(s.albedo.g,s.albedo.b));
    }
    uv = clamp(uv,.004,.996);
    float3 sheet;
    if (studio && i.custom.w < 8192.) sheet = quenchTexture3.Sample(quenchSampler3,uv).rgb;
    else if (mode == 6.) sheet = quenchTexture2.Sample(quenchSampler2,uv).rgb;
    else sheet = quenchTexture1.Sample(quenchSampler1,uv).rgb;
    s.albedo = lerp(s.albedo,sheet,cover);
#endif
}
