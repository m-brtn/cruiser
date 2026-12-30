// Angler, Sport Cruiser and Motor Yacht share the instrument artwork,
// digit masks, switches and the leather steering wheel.
// Bowrider and Pilot share the chart window, north mark and number cells.
// The displays of Squall 33 and the panel of the Cay 172 have sheets and shaders of their own.
#define QUENCH_SURFACE_NO_RAIN
#define QUENCH_SURFACE_NO_SNOW
#define QUENCH_SOLID_SURFACE 1
#define QUENCH_SURFACE_LOCAL
#if !QUENCH_SURFACE_HIT
#define QUENCH_SURFACE_ENVIRONMENT instrumentEnvironment
#endif
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
#if !QUENCH_SURFACE_HIT
#include "SurfaceRelief.hlsli"
#define BRIDGE_APERTURES
#include "CabinReflection.hlsli"

float4 instrumentEnvironment(QuenchSurfaceInput i, QuenchSurface s, float3 R, float roughness,
                             float3 sunlight, inout float3 ambient) {
    const uint settings = uint(i.custom.w+.5);
    [branch] if ((settings & 4u) == 0u || !quenchHasTexture(3)) return 0.;
    const float sport = (settings & 16u) != 0u ? 1. : 0.;
    // Invert the same heading, trim and heel as the attitude indicator.
    // The local frame belongs to the boat, not to the moving wheel.
    const float4 attitude = quenchMaterial.params[2];
    float3 sn, cs;
    sincos(radians(float3(-quenchMaterial.params[0].x,attitude.xy)),sn,cs);
    const float3 right = float3(cs.x,0,-sn.x);
    const float3 aft = float3(sn.x*cs.y,-sn.y,cs.x*cs.y);
    const float3 up = cross(aft,right);
    const float3x3 axes = float3x3(right*cs.z+up*sn.z,up*cs.z-right*sn.z,aft);
    const float3 p = mul(axes,i.world-i.custom.xyz);
    return cabinReflection(s, R, roughness, sunlight, ambient, axes, p, sport, attitude.z, false,
                           float((settings >> 5) & 255u)/255.);
}
#endif
#include "BoatWater.hlsli"
static const float2 texel = float2(1.0/4096.0,1.0/4096.0);
static const float3 ice = float3(.78,.93,1);
static const float3 amber = float3(.96,.53,.12);

float2 course(float degreesFromNorth) {
    const float a = radians(degreesFromNorth);
    return float2(sin(a),-cos(a));
}

float lineAA(float d, float halfWidth, float aa) {
    return 1.0 - smoothstep(halfWidth-aa*.56,halfWidth+aa*.56,abs(d));
}

float needle(float2 v, float bearing, float from, float to, float aa) {
    float2 dir = course(bearing);
    return lineAA(length(v-dir*clamp(dot(dir,v),from,to)),4,aa);
}

#if !QUENCH_SURFACE_HIT
// DIN mask cells. Fetch at most one glyph for the current pixel, even
// when a field includes both a sign and a decimal point.
// masks.xyz: middle of the first cell and the step to the next. sheet: one
// over its size in pixels.
float readingFrom(float4 masks, float2 scale, float2 sheet, float2 p, float2 dx, float2 dy, float advance, float value,
                  int digits, bool tenth, bool signedField) {
    int data = int(round(abs(value)*(tenth ? 10.0 : 1.0)));
    if (tenth || signedField || digits==4) {
        digits = data>=1000 ? 4 : data>=100 ? 3 : (data>=10 || tenth) ? 2 : 1;
    }
    int count = digits + (signedField && data!=0 ? 1 : 0) + (tenth ? 1 : 0);
    // Let the decimal point occupy half a digit of space.
    float x = p.x/advance + .5*float(count) - (tenth ? .25 : 0.0);
    if (tenth) x += .25*float(x>=count-2) + .25*float(x>=count-1.5);
    float y = p.y/(advance*1.94);
    if (x<0 || x>=float(count) || abs(y)>.49) return 0;
    int place = count-1-int(floor(x));
    int offset = place-(tenth && place>1 ? 1 : 0);
    int power = offset==0 ? 1 : offset==1 ? 10 : offset==2 ? 100 : 1000;
    int glyph = (data/power)%10;
    if (tenth && place==1) glyph = 12;
    if (signedField && data!=0 && place==count-1) glyph = value<0 ? 11 : 10;
    float2 origin = float2(masks.x+masks.z*glyph,masks.y);
    float2 uv = (origin+float2(frac(x)-.5,y)*scale)*sheet;
    float2 ratio = scale*sheet/float2(advance,advance*1.94);
    return quenchTexture0.SampleGrad(quenchSampler0,uv,ratio*dx,ratio*dy).r;
}

float reading(float2 p, float2 dx, float2 dy, float advance, float value, int digits, bool tenth, bool signedField) {
    return readingFrom(float4(2122,655,148,0),float2(106,202),texel,p,dx,dy,advance,value,digits,tenth,signedField);
}

#endif

// Depths and contacts of the chart's map. A ray hit has no copy of it once the scene has used up the hit textures:
// deep water without a contact then, where the white of a missing texture would be a contact all over.
float3 chartEcho(float2 uv, float2 dx, float2 dy) {
    [branch] if (!quenchHasTexture(1)) return float3(1,0,0);
    return quenchTexture1.SampleGrad(quenchSampler1,uv,dx,dy).rgb;
}

float3 localChart(float2 q, float2 dx, float2 dy, float aa, float heading) {
    float4 map = quenchMaterial.params[3];
    // 300 metres either side of the boat. +Z points south, as do the
    // image rows. Interpolate depths before colouring the shoreline.
    float2 scale = (300.0/308.0)*map.zw;
    float3 echo = chartEcho(map.xy+q*scale,dx*scale,dy*scale);
    float depth = echo.r*25.5 - 2;
    float3 c = lerp(float3(.16,.57,.49),float3(.014,.071,.149),smoothstep(1.7,7.0,depth));
    c = lerp(c,float3(.65,.55,.39),1.0-smoothstep(-.25,.25,depth));
    float contour = min(abs(depth-2),min(abs(depth-5),abs(depth-10)));
    c *= 1.0 - .28 * lineAA(contour,.10,.018*aa);
    // The light fill traces the quay and the piers at the six-metre chart scale.
    c = lerp(c,float3(.87,.78,.58),smoothstep(.08,.58,echo.b));
    c = lerp(c,float3(.98,.47,.03),smoothstep(.17,.57,echo.g));
    float range = length(q);
    c = lerp(c,ice,.32*lineAA(range-154,1.6,aa));
    float2 axis = course(heading);
    float ahead = dot(axis,q), side = abs(dot(q,float2(axis.y,-axis.x)));
    float mark = max(side-.47*(23-ahead),max(-14-ahead,23-ahead-30-.4*side));
    c = lerp(c,ice,.72*needle(q,heading,22,89,aa));
    c = lerp(c,float3(.01,.04,.05),1.0-smoothstep(1-aa,5+aa,mark));
    return lerp(c,amber,1.0-smoothstep(-aa,aa,mark));
}

// North-up sweep. The red channel is depth in decimetres, the green
// channel tracks actual moorings and buoys at the very same chart origin.
float3 radar(float3 grid, float2 q, float2 dx, float2 dy, float aa, float angle, float hdg) {
    float4 map = quenchMaterial.params[3];
    float2 scale = (150.0 / 168.0)*map.zw;
    float3 signal = chartEcho(map.xy+q*scale,dx*scale,dy*scale);
    float r = length(q);
    float phase = frac((angle - atan2(q.x,-q.y+.00001))/6.2831853);
    float afterglow = exp2(-4.3*phase);
    float land = 1.0-smoothstep(.062,.091,signal.x);
    float strength = max(.81*max(land, signal.b), smoothstep(.055,.65,signal.y));
    float3 returnColor = lerp(float3(.025,.69,.32),float3(1,.54,.04),saturate(signal.y*3));
    float3 c = grid + returnColor*strength*(.46+.76*afterglow);
    c += float3(.02,.31,.14)*(exp2(-24*phase)+.12*afterglow);
    c = lerp(c,ice,max(needle(q,hdg,0,26,aa),1.0-smoothstep(4,7+aa,r)));
    return lerp(grid,c,1.0-smoothstep(163,168,r));
}

#if !QUENCH_SURFACE_HIT
// Clockwise on the page by an angle given as its cosine and sine.
float2 turned(float2 v, float2 by) {
    return float2(v.x*by.x-v.y*by.y,v.x*by.y+v.y*by.x);
}

float arrow(float along, float across, float size, float aa) {
    float d = max(-size-along,.92*abs(across)+.39*along);
    return 1.0-smoothstep(-.56*aa,.56*aa,d);
}

// The upright page of the Sport Cruiser: heading over heel and rudder. The
// compass card and the boat from astern are printed on the spare half of the
// page and turned here. Scales, water and labels belong to the glass.
float3 steering(float3 light, float2 p, float2 dx, float2 dy, float aa, float heading, float heel, float helm) {
    // Pixels of this glass are 8% taller than wide.
    const float2 square = float2(1.0,1.0/.924);
    const float2 page = float2(2048,0);
    const float2 ax = dx*square, ay = dy*square;
    const float2 q = (p-float2(256,288))*square;
    const float r = length(q);
    float2 by;
    [branch] if (q.y<0 && r>116 && r<181) {
        sincos(radians(heading),by.y,by.x);
        const float k = 236.0/176.0;
        float3 card = quenchTexture0.SampleGrad(quenchSampler0,(page+float2(768,256)+k*turned(q,by))*texel,
                                                k*texel*turned(ax,by),k*texel*turned(ay,by)).rgb;
        light = max(light,card*smoothstep(116,120,r)*smoothstep(0,16,-q.y));
    }
    // A positive heel lifts the starboard side. The water stays level.
    sincos(radians(heel),by.y,by.x);
    const float2 b = turned((p-float2(256,384))*square,by);
    [branch] if (abs(b.x)<78 && b.y>-113 && b.y<23) {
        const float k = 215.0/150.0;
        float3 boat = quenchTexture0.SampleGrad(quenchSampler0,(page+float2(768,322)+k*b)*texel,
                                                k*texel*turned(ax,by),k*texel*turned(ay,by)).rgb;
        float cover = smoothstep(.02,.16,max(boat.r,max(boat.g,boat.b)));
        boat *= lerp(1.0,float3(.16,.34,.45),smoothstep(383.5-aa,383.5+aa,p.y));
        light = lerp(light,boat,cover);
    }
    light = lerp(light,amber,arrow(abs(b.x)-133,b.y,15,aa));
    // Rudder from the keel, full travel at 34 degrees.
    const float angle = radians(.34*clamp(helm,-100,100));
    const float at = atan2(q.x,q.y);
    float fill = (1.0-smoothstep(4.5-.5*aa,4.5+.5*aa,abs(r-170)))
               * smoothstep(-.5*aa,.5*aa,r*min(at*sign(angle),abs(angle)-at*sign(angle)));
    light = lerp(light,angle>0 ? float3(.14,.86,.56) : float3(.93,.22,.17),angle!=0 ? fill : 0.0);
    sincos(angle,by.y,by.x);
    return lerp(light,amber,arrow(dot(q,by.yx)-160,dot(q,float2(by.x,-by.y)),16,aa));
}
#endif

// Saltwind's Library/bowrider_trim.py and Detail/Surfaces/Marine/pilot_chart.py.
// Both glasses show 200 m to either side. Pilot has a speed field above the depth.
float3 plotter(float2 uv, bool pilot) {
    const float2 sheet = float2(1.0/2048.0,1.0/1024.0);
    const float2 p = uv/sheet-float2(8,526);
#if QUENCH_SURFACE_HIT
    const float2 dx = float2(8,0), dy = float2(0,8);
#else
    const float2 dx = ddx(p), dy = ddy(p);
#endif
    float3 light = quenchTexture0.SampleGrad(quenchSampler0,uv,dx*sheet,dy*sheet).rgb;
    const float4 nav = quenchMaterial.params[0];
    const float aa = max(1.0,max(length(dx),length(dy)));
    [branch] if (p.x<560) {
        // 200 metres either side of the boat, in the units of the fleet's chart page.
        const float k = (200.0/280.0)*(308.0/300.0);
        const float3 water = localChart(k*(p-float2(280,226)),k*dx,k*dy,k*aa,nav.x);
        const bool label = (p.x<64 && p.y<88) || (pilot && p.x<172 && p.y>392);
        light = label ? light : water;
    }
#if !QUENCH_SURFACE_HIT
    else if (pilot) {
        const bool speed = p.y<150, depth = !speed && p.y<300;
        const float data = speed ? nav.y : depth ? min(999.0,nav.z) : fmod(round(nav.x),360.0);
        const float digits = readingFrom(float4(1282,600,60,0),float2(52,99),sheet,
            p-float2(670,speed ? 97 : depth ? 247 : 397),dx,dy,46,data,3,(speed || depth) && data<99.95,false);
        light = lerp(light,speed ? float3(.34,1.,.79) : ice,digits);
    } else {
        const bool upper = p.y<165;
        const float digits = readingFrom(float4(1282,600,60,0),float2(52,99),sheet,p-float2(663,upper ? 106 : 272),dx,dy,40,
                                         upper ? min(999.0,nav.z) : fmod(round(nav.x),360.0),3,upper && nav.z<99.95,false);
        light = lerp(light,ice,digits);
    }
#endif
    return light;
}

#include "SquallDisplay.hlsli"
#include "CayWet.hlsli"
#include "CayPanel.hlsli"

// Fixed readouts share their print with the keys and bezel. Only pixels
// inside the glass emit light. The game's automatic dimming is an estimate:
// follow the live panels from +2 to -8 degrees even when their chart sleeps.
// At night the directional light is the moon.
float instrumentDimmer() {
    return quenchFrame.sunGlow.w > .5 ? 1.0 : smoothstep(-sin(radians(2.0)),sin(radians(8.0)),-quenchFrame.sunDir.y);
}

bool inDisplay(float2 at, float4 bounds) {
    return all(at >= bounds.xy) && all(at < bounds.zw);
}

void radioLCD(inout QuenchSurface s, bool powered) {
    // The white backlight shines through the pale green polarizer and the
    // existing dark segments. Keep only a little diffuse light on the glass.
    const float3 print = s.albedo;
    s.albedo = powered ? .045*print : float3(.11,.14,.13);
    s.roughness = .18;
    if (powered) s.emissive = max(0.,print-.012)*lerp(1.65,.53,instrumentDimmer());
}

// Saltwind's squall_faces.py, in pixels. Bowrider uses the same stereo.
void fixedDials(inout QuenchSurface s, float2 at, bool powered) {
    if (inDisplay(at,float4(2455,91,2831,354))) {
        radioLCD(s,powered);
    } else if (inDisplay(at,float4(2465,639,2896,969))) {
        // OLED-style colour display. Subtract the printed blue-black field
        // in linear light so only type, badges and the divider shine.
        const float3 image = max(0.,s.albedo-float3(.004,.015,.022));
        s.albedo = float3(.002,.003,.004);
        s.roughness = .18;
        if (powered) s.emissive = image*lerp(2.15,.66,instrumentDimmer());
    } else if (inDisplay(at,float4(62,672,166,724))) {
        // The amber voltage reading sits between the printed emblem and VOLT.
        const float3 image = max(0.,s.albedo-float3(.008,.010,.012));
        s.albedo -= image;
        if (powered) s.emissive = image*lerp(2.15,.66,instrumentDimmer());
    }
}

QuenchSurface bridgePanel(QuenchSurfaceInput i) {
    QuenchSurface s = (QuenchSurface)0;
    s.albedo = float3(.011,.016,.022);
    s.roughness = .29;
    s.normal = i.normal;
    s.anisotropyDirection = i.tangent.xyz;
    s.occlusion = 1;
    s.opacity = 1;
    const uint settings = uint(i.custom.w+.5);
    const float gearPosition = float(settings & 3u)-1.;
    const bool powered = (settings & 4u) != 0u;
    float2 p = i.uv*4096;
#if QUENCH_SURFACE_HIT
    // Hit textures cover 16 artwork pixels per texel. Keep the powered glass,
    // map, sweep and controls, without rebuilding sub-texel glyphs for each ray.
    float2 dx = float2(16,0), dy = float2(0,16);
#else
    float2 dx = ddx(p), dy = ddy(p);
#endif
    [branch] if (!quenchHasTexture(0)) return s;
    [branch] if (quenchMaterial.params[1].w<-4.5) return cayPanel(s,i);
    [branch] if (quenchMaterial.params[1].w == -4.0) {
        s.albedo = quenchTexture0.SampleGrad(quenchSampler0,i.uv,dx*texel,dy*texel).rgb*i.color.rgb;
        s.roughness = .30;
        fixedDials(s,i.uv*squallSheet,(settings & SQUALL_POWER)!=0u);
        return s;
    }
    [branch] if (quenchMaterial.params[1].w<-2.5) return squallPanel(s,i);
    [branch] if (quenchMaterial.params[1].w<-1.5) {
        const bool pilot = quenchMaterial.params[1].w < -2.125;
        const float dimmer = quenchMaterial.params[2].z;
        // The hands are separate, jointed parts. Printed scales and radio
        // controls remain visible by reflected light with the power off.
        [branch] if (pilot && i.color.a > .125 && i.color.a < .5) {
            // Only the light guide on the moving pointer carries this code.
            s.albedo = i.color.rgb;
            s.roughness = .32;
            if (powered) s.emissive = i.color.rgb*lerp(.72,.96,dimmer);
        } else if (pilot && i.color.a < .5) {
            const float3 face = quenchTexture2.SampleGrad(quenchSampler2,i.uv,dx*texel,dy*texel).rgb;
            s.albedo = face;
            s.roughness = .41;
            if (powered) s.emissive = face*lerp(.62,.95,dimmer);
        } else if (pilot && i.uv.y<.5) {
            s.albedo = quenchTexture0.SampleGrad(quenchSampler0,i.uv,dx*texel,dy*texel).rgb;
            const float2 at = i.uv*float2(2048,1024);
            s.roughness = .47;
            // Angler and both stations on Gale 38 use this VHF. The separate
            // switch legends at the right of the sheet retain their own light.
            if (inDisplay(at,float4(346,79,670,307))) radioLCD(s,powered);
            else if (powered && at.x>=1376) s.emissive = s.albedo*(.15+.23*dimmer);
        } else if (powered) {
            s.emissive = plotter(i.uv,pilot)*lerp(1.25,.40,dimmer);
        }
        return s;
    }
    float3 light = quenchTexture0.SampleGrad(quenchSampler0,i.uv,dx*texel,dy*texel).rgb;
    [branch] if (p.y>=2048) {
        bool leather = p.y>3423 && p.x<1820;
        bool carbon = p.y>3423 && p.x>=1860 && p.x<3160;
        bool pad = p.y < 2723 && (p.x < 2048 || p.x > 3072);
        s.albedo = light * i.color.rgb;
        s.roughness = leather ? .397 : carbon ? .317 : pad ? .49 : .38;
        // Sport Cruiser and Motor Yacht. The radio has its own power bit
        // above the sliding roof position (HelmStation::pose).
        if (inDisplay(p,float4(3072,2064,4080,2568))) {
            if (inDisplay(p,float4(3111,2149,3641,2509))) radioLCD(s,(settings & 8192u)!=0u);
            return s;
        }
        if (leather || carbon) {
            // The embossed grip and fine weave are resolved by the same
            // prefiltered artwork. Use the local height to break up highlights.
            float grain = saturate(light.g*16.);
            s.roughness += (.47-grain) * (leather ? .17 : .086);
#if !QUENCH_SURFACE_HIT
            [branch] if (leather && quenchMaterial.params[3].w<0) {
                // The wheel's material holds a normal map in place of the
                // chart. A punched hole is darker than its shallow bowl.
                s.normal = quenchNormalFromMap(i,quenchTexture1.SampleGrad(quenchSampler1,i.uv,dx*texel,dy*texel).rgb);
                s.occlusion = lerp(.35,1.0,smoothstep(.1,.36,grain));
            } else {
                s = relief(s,i.world,(leather ? .00027 : .00009)*grain);
            }
#endif
            s.metallic = carbon ? .09 : 0.;
#if !QUENCH_SURFACE_HIT
            // The wheel of an open helm stands in the rain (BridgeDisplay::openGrip).
            [branch] if (leather && quenchMaterial.params[3].w<0 && quenchMaterial.params[3].x>0)
                boatWater(s,i,WATER_BEADS,float4(quenchMaterial.params[3].x,0,0,0),i.custom.yz);
#endif
        }
        // Only the translucent legends have instrument backlighting.
        [branch] if (powered && p.y<3390) {
            float dimmer = quenchMaterial.params[2].z;
            s.emissive = light*(.09+.30*dimmer);
            // The gear lamps are on the same drum as the two levers.
            // Their state comes from the signed engine command.
            float2 led = p - float2(2636-156*gearPosition,2910);
            float aa = max(1.0,max(length(dx),length(dy)));
            float3 gear = gearPosition<-.5 ? amber : float3(.04,.90,.68);
            s.emissive += gear*(1-smoothstep(12,21+aa,length(led)))*lerp(2.6,.7,dimmer);
            if ((settings & 8u)!=0u && p.x<2032 && p.y<2388) {
                float button = floor((p.x-16)/336);
                float2 offset = p-float2(184+336*button,2252);
                if (button==0 || button==2 || button==3)
                    s.emissive += float3(.04,.72,.56)*lineAA(length(offset)-87,5,aa);
            }
        }
        return s;
    }
    [branch] if (p.y>=1536) {
        // Printed compass strip. Visible without electricity, with a
        // low green binnacle light when the boat is powered at night.
        s.albedo = light;
        s.roughness = .49;
        if (powered && (settings & 8u)!=0u) s.emissive = light*float3(.28,.92,.72);
        return s;
    }
    [branch] if (!powered) return s;
    int index = int(p.x/1024)+4*int(p.y/512);
    p = p - float2((index%4)*1024, (index/4)*512);
    float4 nav = quenchMaterial.params[0];
    float4 aux = quenchMaterial.params[1];
    float4 pose = quenchMaterial.params[2];
    float aa = max(1.0,max(length(dx),length(dy)));
    if (index==3) {
        float2 q = p-float2(352,289);
        if (all(abs(q)<float2(308,180))) light = localChart(q,dx,dy,aa,nav.x);
    } else if (index==9) {
        float2 delta = p-float2(302,290);
        if (length(delta)<169) light = radar(light,delta,dx,dy,aa,pose.w,nav.x);
    }
#if !QUENCH_SURFACE_HIT
    bool upper = p.y<284, left = p.x<512;
    // The needles take the exact heading, the figures whole degrees.
    const float bearing = fmod(round(nav.x),360.0);
    float digits = 0;
    [branch] if (index==2) {
        light = steering(light,p,dx,dy,aa,nav.x,pose.y,nav.w);
        const bool heel = p.x<256;
        if (upper) digits = reading(p-float2(256,228),dx,dy,42,bearing,3,false,false);
        else digits = reading(p-float2(heel ? 76 : 421,470),dx,dy,20,abs(heel ? pose.y : nav.w),4,false,false);
    } else if (index==8 && aux.w<0) {
        // The three Angler windows sample the centre of one RPM face.
        // Saltwind stores port, centre and starboard in the red channel.
        float rpm = i.color.r<.85 ? aux.x : i.color.r<.95 ? aux.y : aux.z;
        digits = reading(p-float2(267,297),dx,dy,40,rpm,4,false,false);
    } else if (index==1 || index==8) {
        // The figures refresh a few times a second, the needle every frame.
        float2 q = p-float2(left ? 267 : 757,303);
        float rpm = frac(left ? aux.z : aux.w)*10000;
        digits = reading(q,dx,dy,48,10*floor(left ? aux.z : aux.w),4,false,false);
        light = lerp(light,amber,needle(q,(index==1?.1:.06)*rpm-120,107,177,aa));
    } else if (index==10) {
        if (left) {
            float2 q = p-float2(268,291);
            digits = reading(q,dx,dy,43,nav.y,3,true,false);
            light = lerp(light,amber,needle(q,7.5*min(nav.y,32)-120,84,171,aa));
        } else {
            digits = reading(p-float2(740,upper?211:399),dx,dy,60,
                             upper ? min(99.9,nav.z) : bearing,3,upper,false);
        }
    } else if (index==11) {
        if (p.x<775) {
            bool port = p.x<390;
            float2 q = p-float2(port ? 199 : 589,270);
            float rpm = frac(port ? aux.z : aux.w)*10000;
            digits = reading(q,dx,dy,39,10*floor(port ? aux.z : aux.w),4,false,false);
            light = lerp(light,amber,needle(q,.06*rpm-120,92,154,aa));
        } else {
            int row = p.y<232 ? 0 : p.y<347 ? 1 : 2;
            float value = row==0 ? nav.y : row==1 ? min(99.9,nav.z) : bearing;
            digits = reading(p-float2(872,194+117*row),dx,dy,44,value,3,row!=2,false);
        }
    } else if (index==5) {
        digits = reading(p-float2(512,235),dx,dy,93,nav.w,3,false,true);
        float x = 4.3*nav.w;
        float bar = max(abs(p.y-320)-10,abs(p.x-512-.5*x)-.5*abs(x));
        light = lerp(light,x>0 ? float3(.14,.86,.56) : float3(.93,.22,.17),1.0-smoothstep(-aa,aa,bar));
    } else if (index!=3 && index!=9) {
        const bool wind = index==0;
        float v = wind ? (upper ? aux.x : aux.y) : (upper ? pose.x : pose.y);
        digits = reading(p-float2(720,upper?211:399),dx,dy,wind?71:63,v,3,!wind || upper,!wind);
        float2 q = p-float2(274,289);
        if (wind) {
            light = lerp(light,amber,max(needle(q,aux.y,0,146,aa),lineAA(length(q),10,aa)));
        } else if (length(q)<156) {
            float y = dot(q,-course(-pose.y))-5.0*pose.x;
            light = lerp(float3(.025,.25,.43),float3(.37,.15,.05),smoothstep(-aa,aa,y));
            light = lerp(light,ice,lineAA(y,2.4,aa));
            if (abs(q.x)<57 && (abs(q.x)>14 || length(q)<8)) light = lerp(light,amber,lineAA(q.y,4,aa));
        }
    }
    light = lerp(light,ice,digits);
#endif
    s.emissive = light*lerp(2.15,.66,pose.z);
    return s;
}
#endif
#define QUENCH_SURFACE bridgePanel
#include "SolidEntries.hlsli"
