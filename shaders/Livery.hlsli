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
        // Run from the sill's forward corner (squall_house.Q) parallel to
        // the raked side-window bar (squall_glass.RAKED). Both sides share the cut.
        const float edge = aft - ((3.333-5.2) + .501*(h-1.260));
        const float pixel = max(fwidth(edge),.0001);
        if (h < .53 || h > 1.36 || edge < -.5*pixel || aft > .20 ||
            abs(i.local.x) < .84 || i.local.x*i.localNormal.x < .30) return;
        cover = saturate(.5+edge/pixel);
        // marine_coat_a stores vinyl luminance in alpha. Both the paint and
        // the inlaid print are opaque under the same clear coat.
        s.opacity = 1.;
        const float finish = studio ? floor(i.custom.w/4096.) : quenchMaterial.params[0].y;
        const bool print = quenchMaterial.params[0].z > .5;
        if (finish >= 2.) {
            // Apex and Mint share a sheet. The original 2032 x 418 name moves from
            // (16,16) on a 4096-wide atlas to (8,47) in each 2048 x 512 half.
            // Sample plain paint in the margin without mixing in factory gelcoat grain.
            uv = print ? i.uv*float2(2.,1.) + float2(-8./2048.,31./1024.) : float2(.5,.025);
            if (finish == 3.) uv.y += .5;
        } else {
            // Only the name has printed ink. The factory stripe is part of the gelcoat.
            if (print) cover *= saturate(s.albedo.r/.839);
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
