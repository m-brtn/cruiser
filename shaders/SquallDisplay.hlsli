// The displays of Squall 33: a chart plotter, three engine displays and the chain counter over the windscreen. They share
// a sheet of 4096 x 2048 with her dials. Saltwind's squall_faces.py draws it, and the places below are its pixels. What
// stands there as a sample reading is wiped, and the true one written over it.
//   params[0]  heading in degrees, knots, depth in metres, helm
//   params[1]  both engines (BridgeDisplay::tachometer), their trim gauge from 0 to 1, the mark of this page (-3)
//   params[2]  hours of the day, metres of chain out, dimmer
//   params[3]  the live chart (localChart)
#ifndef CRUISER_SQUALL_DISPLAY
#define CRUISER_SQUALL_DISPLAY

// InstanceDesc::custom.w: someone is at her helm and her batteries are dry (boatlamps::Power).
#define SQUALL_POWER 1024u

static const float2 squallSheet = float2(4096,2048);
static const float3 squallInk = float3(.815,.831,.807), squallTeal = float3(.041,.479,.392),
                    squallField = float3(.0030,.0060,.0080), squallTrack = float3(.0091,.0168,.0212);

float3 wiped(float3 light, float2 p, float2 low, float2 high, float3 tone) {
    return all(p>low) && all(p<high) ? tone : light;
}

float3 squallChart(float3 light, float2 p, float2 dx, float2 dy, float aa) {
    const float4 nav = quenchMaterial.params[0];
    const bool box = all(p>float2(668,84)) && all(p<float2(818,212));
    if (all(p>float2(96,70)) && all(p<float2(832,536))) {
        // 209 metres to the upper edge, in the units of the fleet's chart page.
        const float k = (209.0/233.0)*(308.0/300.0);
        const float3 water = localChart(k*(p-float2(464,303)),k*dx,k*dy,k*aa,nav.x);
        if (!box) light = water;
    }
    return light;
}

#if !QUENCH_SURFACE_HIT
// A number in the letters of the sheet, `size` high. at: its foot, and by align 0, .5 or 1 its left end, middle or right end.
float squallNumber(float2 p, float2 dx, float2 dy, float2 at, float align, float size, float value, int digits, bool tenth, bool counter) {
    const float advance = (counter ? .56 : .60)*size;
    const int data = int(round(abs(value)*(tenth ? 10.0 : 1.0)));
    const int count = data>=1000 ? 4 : data>=100 ? 3 : (data>=10 || tenth) ? 2 : 1;
    const float width = advance*(tenth ? float(count)+.5 : float(digits==4 ? count : digits));
    const float2 middle = float2(at.x-(align-.5)*width,at.y-.354*size);
    if (abs(p.x-middle.x)>.5*width+1.0 || abs(p.y-middle.y)>.6*size) return 0;
    const float2 cell = (counter ? 56.0 : 60.0)*float2(1,1.94);
    return readingFrom(float4(44,counter ? 1974 : 1842,72,0),cell,1.0/squallSheet,p-middle,dx,dy,advance,value,digits,tenth,false);
}

float3 squallReadings(float3 light, float2 p, float2 dx, float2 dy) {
    static const float3 bar = float3(.0037,.0075,.0110);
    const float4 nav = quenchMaterial.params[0];
    [branch] if (p.y<70) {
        // Both halves of the clock leave the printed colon between them.
        light = wiped(light,p,float2(398,44),float2(422.5,66),bar);
        light = wiped(light,p,float2(429.5,44),float2(454,66),bar);
        light = wiped(light,p,float2(746,44),float2(797.5,66),bar);
        const float hours = quenchMaterial.params[2].x;
        const float minutes = fmod(floor(hours*60.0+.5),1440.0);
        float digits = squallNumber(p,dx,dy,float2(422.5,61),1,17,floor(minutes/60.0),2,false,false);
        digits += squallNumber(p,dx,dy,float2(429.5,61),0,17,fmod(minutes,60.0),2,false,false);
        light = lerp(light,squallInk,digits);
        return lerp(light,squallTeal,squallNumber(p,dx,dy,float2(797,61),1,17,min(nav.z,999.0),3,true,false));
    }
    [branch] if (p.x>712 && p.x<791.5 && p.y>88 && p.y<208) {
        const int line_ = int((p.y-84.0)/40.0);
        const float foot = 114.0+40.0*float(line_);
        const float value = line_==0 ? nav.y : line_==1 ? fmod(round(nav.x),360.0) : min(nav.z,999.0);
        light = lerp(bar,squallInk,squallNumber(p,dx,dy,float2(790,foot),1,28,value,3,line_!=1,false));
    }
    return light;
}

float3 squallEngine(float3 light, float2 p, float2 dx, float2 dy, float aa, float engine) {
    const float4 nav = quenchMaterial.params[0];
    const float2 q = p-float2(316,178);
    const float2 rest = course(-135);
    light = lerp(light,squallField,lineAA(length(q-rest*clamp(dot(rest,q),12.0,47.0)),5,aa));
    light = wiped(light,p,float2(331,188),float2(369,225),squallField);
    light = wiped(light,p,float2(106,89),float2(222,131),squallField);
    // The needle turns with the crank, the figures change a few times a second.
    const float2 way = course(-135.0+230.0*min(frac(engine)*10000.0,7000.0)/7000.0);
    light = lerp(light,amber,lineAA(length(q-way*clamp(dot(way,q),14.0,60.0)),2.6,aa));
    float digits = squallNumber(p,dx,dy,float2(350,222),.5,38,10.0*floor(engine),4,false,false);
    digits += squallNumber(p,dx,dy,float2(164,128),.5,48,nav.y,3,true,false);
    light = lerp(light,squallInk,saturate(digits));
    // Both engines tilt together.
    const float x = abs(p.x-162.0);
    if (x>17.5 && x<38.5 && p.y>215.5 && p.y<298.5)
        light = lerp(squallTrack,squallTeal,smoothstep(-.5*aa,.5*aa,p.y-298.5+83.0*max(quenchMaterial.params[1].z,.03)));
    return light;
}

float3 squallCruise(float3 light, float2 p, float2 dx, float2 dy, float aa) {
    const float4 nav = quenchMaterial.params[0];
    const float4 aux = quenchMaterial.params[1];
    float digits = squallNumber(p,dx,dy,float2(259,186),.5,104,nav.y,3,true,false);
    digits += squallNumber(p,dx,dy,float2(116,281),0,36,fmod(round(nav.x),360.0),3,false,false);
    digits += squallNumber(p,dx,dy,float2(388,281),1,36,min(nav.z,999.0),3,true,false);
    light = lerp(light,squallInk,saturate(digits));
    const float y = abs(p.y-327.0);
    if (y>7.0 && y<17.0 && p.x>137.0) {
        const float rpm = frac(p.y<327.0 ? aux.x : aux.y)*10000.0;
        light = lerp(light,rpm>6500.0 ? float3(.72,.05,.03) : squallTeal,
                     1.0-smoothstep(-.5*aa,.5*aa,p.x-137.0-228.0*min(rpm,7000.0)/7000.0));
    }
    return light;
}
#endif

QuenchSurface squallPanel(QuenchSurface s, QuenchSurfaceInput i) {
    const bool powered = (uint(i.custom.w+.5) & SQUALL_POWER) != 0u;
    // The whole part of U tells the engine displays apart, 1 to 3 from port to starboard.
    const float lane = floor(i.uv.x+1e-4);
    float2 p = float2(i.uv.x-lane,i.uv.y)*squallSheet;
#if QUENCH_SURFACE_HIT
    const float2 dx = float2(8,0), dy = float2(0,8);
#else
    const float2 dx = ddx(i.uv)*squallSheet, dy = ddy(i.uv)*squallSheet;
#endif
    const float aa = max(1.0,max(length(dx),length(dy)));
    float3 light = quenchTexture0.SampleGrad(quenchSampler0,p/squallSheet,dx/squallSheet,dy/squallSheet).rgb;
    const float glow = lerp(1.25,.40,quenchMaterial.params[2].z);
    s.albedo = light;
    s.roughness = .30;
    [branch] if (p.x>2056.0) {
        // The counter's reflecting window, with a faint lamp behind it.
        p = .5*(p-float2(2064,1041));
        const float2 q = abs(p-float2(150,115));
        const bool window = q.x<112.0 && q.y<75.0;
#if !QUENCH_SURFACE_HIT
        light = wiped(light,p,float2(70,75),float2(243,146),float3(.397,.485,.434));
        if (powered)
            light = lerp(light,float3(.0080,.0152,.0137),
                         squallNumber(p,.5*dx,.5*dy,float2(238,142),1,92,quenchMaterial.params[2].y,3,true,true));
#endif
        s.albedo = window && !powered ? .55*light : light;
        s.roughness = window ? .12 : .36;
        if (window && powered) s.emissive = light*.22*quenchMaterial.params[2].z;
        return s;
    }
    const bool chart = p.x<988.0;
    p -= chart ? float2(8,8) : float2(996,8);
    const float2 low = chart ? float2(20,40) : float2(52,62), high = chart ? float2(832,536) : float2(420,354);
    if (any(p<low) || any(p>high)) return s;
    s.albedo = float3(.005,.006,.007);
    s.roughness = .08;
    if (!powered) return s;
    [branch] if (chart) {
        light = squallChart(light,p,dx,dy,aa);
#if !QUENCH_SURFACE_HIT
        light = squallReadings(light,p,dx,dy);
#endif
    } else if (lane>1.5 && lane<2.5) {
        light = quenchTexture0.SampleGrad(quenchSampler0,(p+float2(1264-52,1640-62))/squallSheet,dx/squallSheet,dy/squallSheet).rgb;
#if !QUENCH_SURFACE_HIT
        light = squallCruise(light,p,dx,dy,aa);
#endif
    } else {
#if !QUENCH_SURFACE_HIT
        light = squallEngine(light,p,dx,dy,aa,lane<1.5 ? quenchMaterial.params[1].x : quenchMaterial.params[1].y);
#endif
    }
    // The chart fills a hand's breadth of blue: at night her crew turns it down further than the dials.
    s.emissive = light*glow*(chart ? lerp(1.0,.55,quenchMaterial.params[2].z) : 1.0);
    return s;
}

#endif
