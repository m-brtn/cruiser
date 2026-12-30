// The panel of the Cay 172: printed dials and legends, the radios and what they read now. Saltwind's
// Detail/Aircraft/cay_faces.py draws the sheet of 4096 x 2048, and the places below are its pixels. The pointers are
// parts of the model (CayRig.h). InstanceDesc::custom holds the readings (CayDials::readings):
//   x  nautical miles to the station, y closing speed in knots, z minutes to it (negative: none)
//   w  1 power, 2 the station is the boat, 4..252 the dimmer in 63 steps, 256.. seconds of the flight timer
#ifndef CRUISER_CAY_PANEL
#define CRUISER_CAY_PANEL

static const float2 caySheet = float2(4096,2048);
static const float3 cayGlow = float3(1.0,.266,.032); // the ink of the readouts
static const float3 cayGlass = float3(.0035,.0012,.0009);

bool cayWithin(float2 p, float2 low, float2 size) {
    return all(p>=low) && all(p<low+size);
}

#if !QUENCH_SURFACE_HIT
// White glyphs on black, 60 pixels apart: 0 to 9, point, colon, dash.
float cayInk(float2 q, float2 dx, float2 dy, float k, float2 centre) {
    const float2 scale = k/caySheet;
    return quenchTexture0.SampleGrad(quenchSampler0,centre/caySheet+q*scale,dx*scale,dy*scale).r;
}

float cayGlyph(float2 q, float2 dx, float2 dy, float advance, int glyph) {
    return cayInk(q,dx,dy,40.0/advance,float2(3090.0+60.0*float(glyph),633.7));
}

// A number that ends at `at.x`, its digits centred on at.y. mark: the glyph that stands ahead of the last `after`
// digits. least: digits that are always written.
float cayNumber(float2 p, float2 dx, float2 dy, float2 at, float advance, uint value, int after, int mark, int least) {
    float x = (at.x-p.x)/advance;
    const float y = p.y-at.y;
    if (x<0.0 || x>=5.0 || abs(y)>.97*advance) return 0.0;
    if (after>0 && x>=float(after)) {
        if (x<float(after)+.5) return cayGlyph(float2((float(after)+.25-x)*advance,y),dx,dy,advance,mark);
        x -= .5;
    }
    const int place = int(x);
    const uint power = place==0 ? 1u : place==1 ? 10u : place==2 ? 100u : place==3 ? 1000u : 10000u;
    if (place>=least && value<power) return 0.0;
    return cayGlyph(float2((.5-frac(x))*advance,y),dx,dy,advance,int((value/power)%10u));
}

float cayReadings(float2 p, float2 dx, float2 dy, float4 now, uint state) {
    const float advance = 25.5;
    [branch] if (p.y<1500.0) {
        // Flight timer, minutes and seconds.
        const uint seconds = state>>8;
        return cayNumber(p,dx,dy,float2(1314,1459),advance,(seconds/60u)*100u+seconds%60u,2,11,3);
    }
    [branch] if (p.y<1850.0) return 0.0;
    const float row = 1902.5;
    [branch] if (p.x<985.0) {
        const float2 q = p-float2(941,row);
        return all(abs(q)<float2(43,18)) ? cayInk(q,dx,dy,1.62,float2((state & 2u)!=0u ? 3435 : 3185,719.7)) : 0.0;
    }
    [branch] if (p.x<1210.0) {
        const bool tenth = now.x<99.95;
        return cayNumber(p,dx,dy,float2(1205,row),advance,uint(now.x*(tenth ? 10.0 : 1.0)+.5),tenth ? 1 : 0,10,tenth ? 2 : 1);
    }
    [branch] if (p.x<1375.0) return cayNumber(p,dx,dy,float2(1373,row),advance,uint(cayKnots(now)+.5),0,0,1);
    const float minutes = cayMinutes(now);
    if (minutes>=0.0) return cayNumber(p,dx,dy,float2(1520,row),advance,uint(minutes+.5),0,0,1);
    const float x = (1520.0-p.x)/advance;
    return x>0.0 && x<2.0 && abs(p.y-row)<20.0 ? cayGlyph(float2((.5-frac(x))*advance,p.y-row),dx,dy,advance,12) : 0.0;
}
#endif

QuenchSurface cayPanel(QuenchSurface s, QuenchSurfaceInput i) {
    const float2 p = i.uv*caySheet;
#if QUENCH_SURFACE_HIT
    const float2 dx = float2(8,0), dy = float2(0,8);
#else
    const float2 dx = ddx(p), dy = ddy(p);
#endif
    const uint state = uint(max(i.custom.w,0.0)+.5);
    const bool powered = (state & 1u)!=0u;
    const float dimmer = float((state>>2) & 63u)/63.0;
    const float3 print = quenchTexture0.SampleGrad(quenchSampler0,i.uv,dx/caySheet,dy/caySheet).rgb;
    s.albedo = print;
    s.roughness = .36;
    [branch] if (quenchHasTexture(2)) {
        // The switch board is engraved: its relief comes with the material.
        s.roughness = .52;
#if !QUENCH_SURFACE_HIT
        s.normal = quenchNormalFromMap(i,quenchTexture2.SampleGrad(quenchSampler2,i.uv,dx/caySheet,dy/caySheet).rgb);
#endif
    }
    const bool window = cayWithin(p,float2(72,1596),float2(682,72)) || cayWithin(p,float2(890,1420),float2(502,77)) ||
                        cayWithin(p,float2(1095,1644),float2(272,75)) || cayWithin(p,float2(890,1856),float2(682,80));
    [branch] if (window) {
        // A gas discharge readout behind smoked glass. Without power only the glass is there.
        s.albedo = cayGlass;
        s.roughness = .13;
        if (!powered) return s;
        float3 light = print;
#if !QUENCH_SURFACE_HIT
        light = lerp(light,cayGlow,saturate(cayReadings(p,dx,dy,i.custom,state)));
#endif
        s.emissive = light*lerp(1.7,.42,dimmer);
        return s;
    }
    [branch] if (cayWithin(p,float2(190,1436),float2(506,64))) {
        // The chosen keys of the audio panel light up, with a green lamp under each.
        const float chroma = saturate(4.0*(max(print.r,max(print.g,print.b))-min(print.r,min(print.g,print.b))));
        if (powered) s.emissive = chroma*print*lerp(.9,.34,dimmer);
        else s.albedo = lerp(print,.25*dot(print,float3(.3,.6,.1)).xxx,chroma);
        return s;
    }
    // Lamps in the instruments and behind the legends of the board. The placards have none.
    const bool faces = p.y<848.0 && p.x<3604.0 && !cayWithin(p,float2(1264,734),float2(1120,112));
    const bool legends = p.y>=848.0 && p.y<1372.0;
    const bool card = p.y>1896.0 && p.x<822.0;
    if (powered && (faces || legends || card))
        s.emissive = print*float3(1.0,.74,.50)*dimmer*(legends ? .22 : .20);
    return s;
}
#endif
