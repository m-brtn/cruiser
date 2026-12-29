#if !QUENCH_SURFACE_HIT
// Pilot's four elevations share one sheet. At sea the registration
// already occupies slot 1 and the reflected water uses slot 3.
float3 pilotPigment(bool studio, float2 uv, float2 dx, float2 dy) {
    if (studio) return quenchTexture3.SampleGrad(quenchSampler3,uv,dx,dy).rgb;
    return quenchTexture2.SampleGrad(quenchSampler2,uv,dx,dy).rgb;
}

float3 pilotInk(float choice) {
    return choice == 2. || choice == 4. ? float3(.009,.016,.023) : float3(.88,.815,.66);
}

void pilotLivery(inout QuenchSurface s, QuenchSurfaceInput i, bool studio) {
    const float choice = studio ? floor(i.custom.w/4096.) : quenchMaterial.params[0].y;
    const float row = (choice-1.)*.25;
    if (quenchMaterial.params[0].z > .5) {
        // On the bridge, sample the unstriped colour once in slot 3, in both
        // lighting paths. Keep the two sorts of relief, dry response, mottling
        // and cavity tint relative to the original linear Signal Red.
        s.albedo = pilotPigment(true,float2(1550.5/2048.,row+20.5/2048.),0.,0.) * (s.albedo.r/.467784);
        return;
    }
    // Only the hull itself needs slot 2 for the alternate colour sheet at sea.
    if (!studio) s.normal = i.normal;
    // At sea the underwater paint and lamps share the hull material.
    if (!studio && (i.color.a < .008 || i.color.a > .03)) return;

    // Work paint UVs have metres of run on each side and round the corners
    // onto the transom. V starts at the waterline in every cut.
    const float aft = abs(i.uv.x)-8.;
    const float2 uv = float2(clamp(.5+aft/12.,.01,.99), row+(2.-i.uv.y)/12.);
    s.albedo = pilotPigment(studio,uv,ddx(uv),ddy(uv));
}
#endif

// Alternate Saltwind sheets. The studio uses the emissive slot and,
// for Jet 190 and Squall 33, the unused metallic-roughness slot. At sea that slot belongs to the caustics.
void livery(inout QuenchSurface s, QuenchSurfaceInput i) {
#if !QUENCH_SURFACE_HIT
    const float code = quenchMaterial.params[0].x;
    const bool studio = code < 0.;
    const float mode = abs(code);
    if (studio && (mode == 3. || mode == 5. || (mode == 6. && quenchMaterial.params[0].z < .5))) {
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
    if (mode == 6.) {
        pilotLivery(s,i,studio);
        return;
    }
    if (!studio) {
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
    } else {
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
        if (print) {
            // The original inlaid name moves from (16,16) on a 4096-wide atlas to
            // (8,47) in the upper half for Apex, or the lower half for Sprint and Mint.
            uv = i.uv*float2(2.,1.) + float2(-8./2048.,31./1024.);
            if (finish != 2.) uv.y += .5;
        } else if (finish == 1.) {
            // Sprint's upper half is a side elevation. Its pale band and the
            // inlaid name share a centre 913 mm above the design waterline.
            uv = float2((aft+2.35)/2.56, .25+(.913-h)/2.048);
        } else {
            // Plain paint from the margin of the Apex and Mint sheet.
            uv = float2(.5,finish == 3. ? .525 : .025);
        }
    }
    uv = clamp(uv,.004,.996);
    float3 sheet;
    if (studio && i.custom.w < 8192.) sheet = quenchTexture3.Sample(quenchSampler3,uv).rgb;
    else sheet = quenchTexture1.Sample(quenchSampler1,uv).rgb;
    s.albedo = lerp(s.albedo,sheet,cover);
#endif
}
