// Paint, pressed roofing, wharf timbers and night work at Saltwind.
// A flag is rigged at its left edge. The whole instance yaws to the
// local Weather::windAt vector. Here the folds travel towards the fly.
#define QUENCH_SURFACE_SUN_FILTER yardSun
#define QUENCH_SURFACE_TRACED_SUN yardRays
#define QUENCH_SURFACE_ENVIRONMENT yardEnvironment
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_VERTEX)
#include "ShoreLight.hlsli"

// The rope that holds a ship (ShipLines.h), as thick as her own. A piece takes as much of the catalog's four metres as it is long and
// ends there, so the lay keeps its pitch. custom.w 3: a span, custom.x its sag in the middle, custom.y its length, custom.z how much the
// splice at its end swells. custom.w 4: the eye, out from the splice, round the neck of a bollard and back. custom.x is the way from
// the splice to the middle of the neck, custom.y the radius of the eye. All in metres of the catalog.
void hawser(inout QuenchVertexIn v, InstanceData instance) {
    const float rise = .0541654;                     // of the catalog's ends, which hang .0437 m above its middle
    float s = v.position.z + 2.;
    float2 r = float2(v.position.x, v.position.y - rise + .0437*(1. - .25*v.position.z*v.position.z));
    float3 at, along, side = float3(1,0,0), up = float3(0,1,0);
    if (instance.custom.w > 3.5) {
        const float e = instance.custom.x, radius = min(instance.custom.y, .95*instance.custom.x);
        const float a = asin(radius/e), leg = sqrt(e*e - radius*radius), bow = radius*(3.14159265 + 2.*a);
        s = min(s, 2.*leg + bow);
        float turn = a - clamp((s - leg)/radius, 0., 3.14159265 + 2.*a);
        along = float3(sin(turn), 0, cos(turn));
        side = float3(cos(turn), 0, -sin(turn));
        at = s < leg ? s*along : s > leg + bow ? -(2.*leg + bow - s)*along : float3(0,0,e) + radius*side;
    } else {
        const float len = instance.custom.y, t = min(s, len)/len;
        along = normalize(float3(0, -4.*instance.custom.x*(1. - 2.*t)/len, 1));
        up = float3(0, along.z, -along.y);
        at = float3(0, -4.*instance.custom.x*t*(1. - t), t*len);
        r *= 1. + instance.custom.z*smoothstep(-.34, -.04, s - len);
    }
    v.position.xyz = at + r.x*side + r.y*up + float3(0, rise, -2);
    v.normal = normalize(v.normal.x*side + v.normal.y*up + v.normal.z*along);
    v.tangent.xyz = v.tangent.x*side + v.tangent.y*up + v.tangent.z*along;
}

void yardFly(inout QuenchVertexIn v, InstanceData instance) {
    if (instance.custom.w > 2.5) {
        hawser(v, instance);
        return;
    }
    if (instance.custom.w < -.5) {
        // Each end stays on its fitting. Carry the strand normals and the
        // tangent of the yarn with the two reaches of the supported line.
        // The four-metre catalog span is centred on its length. The eye
        // is at +2 and the cleat at -2. Match WarpGuide::bend.
        float t = saturate((2.-v.position.z)*.25);
        float2 h = instance.custom.xy*float2(t,1.-t);
        float bridge = instance.custom.z*t-1.-instance.custom.w;
        float slope = bridge < min(h.x,h.y) ? -.25*instance.custom.z :
                       .25*(h.x<h.y ? -instance.custom.x : instance.custom.y);
        v.position.y += min(min(h.x,h.y),bridge);
        v.normal.z -= slope*v.normal.y;
        v.normal = normalize(v.normal);
        v.tangent.y += slope*v.tangent.z;
        v.tangent.xyz = normalize(v.tangent.xyz);
        return;
    }
    if (instance.custom.w < .5) return;
    if (instance.custom.w > 1.5) {
        // The summit towers carry their optical card and physical lens
        // together. Only the four signed unit corners turn towards the eye.
        if (all(abs(v.uv) == 1.)) shoreLight(v,instance);
        return;
    }
    float u = saturate((v.position.x + 1.8) / 3.6);
    float h = v.position.y / 2.1;
    // Estimated opening in light air through a gentle breeze. Fold the
    // hanging cloth about the upper cringle. Keeping the radius of every
    // point preserves the diagonal length to the lowest free corner.
    float pull = smoothstep(.55, 4.65, instance.custom.y);
    float3 du = float3(3.6,0,0), dh = float3(0,2.1,0);
    if (pull < 1.) {
        float2 offset = float2(3.6*u,2.1*(1.-h));
        float a = atan2(offset.x,max(1.e-5,offset.y));
        float open = lerp(.105,1.,pull);
        float fold = .102*sqrt(max(0.,1.-open*open));
        float theta = a*open, phi = fold*sin(9.6*a);
        float3 r = float3(sin(theta)*cos(phi),-cos(theta)*cos(phi),sin(phi));
        // Tangent as the material turns away from the fixed hoist.
        float3 t = open*float3(cos(theta)*cos(phi),sin(theta)*cos(phi),0.) +
                   9.6*fold*cos(9.6*a)*float3(-sin(theta)*sin(phi),cos(theta)*sin(phi),cos(phi));
        v.position = float3(-1.8,2.1,0) + length(offset)*r;
        du = 3.6*(sin(a)*r + cos(a)*t);
        dh = 2.1*(sin(a)*t - cos(a)*r);
    }

    // As the cloth opens, pay for travelling folds out of the flat span.
    // The hem moves little at the pole. Keep wave phase through gusts.
    float p = quenchFrame.cameraPos.w * 7.6 + instance.custom.z;
    float a = u*10.4 - p + .8*h;
    float b = u*17. - p*1.35 - h*1.7;
    float d = a*.86 - h;
    float fly = .236*pull;
    float wave = fly*(sin(a) + .43*sin(b));
    float x = -.24545*pull*pull, y = -.19142*pull;
    v.position += u*float3(x, y + fly*.31*sin(d), wave);
    du += float3(x, y + fly*.31*(sin(d)+u*8.944*cos(d)),
                 wave + u*fly*(10.4*cos(a)+7.31*cos(b)));
    dh += float3(0, -u*fly*.09672*cos(d), u*fly*(.8*cos(a)-.731*cos(b)));
    v.normal = normalize(cross(du,dh));
}
#endif

#if defined(QUENCH_STAGE_FRAGMENT)
#include "RoadMix.hlsli"
#include "SurfaceRelief.hlsli"
#include "WorkshopLight.hlsli"
#include "YardFinish.hlsli"

// Sky blocked by the cabinet and service post seals. Let the moving sun cast
// the longer shadow. The footprint comes from the same pressings as the
// mesh and stays fixed on the pontoon through detail changes.
float shoeContact(float3 p, YardSeat shoe) {
    float2 q = abs(p.xz - float2(shoe.x,shoe.z)) - float2(shoe.halfWidth,shoe.halfDepth) + shoe.radius;
    float d = max(0., length(max(q,0.)) + min(max(q.x,q.y),0.) - shoe.radius);
    float gap = abs(p.y-shoe.y);
    return (1.-smoothstep(.012,.05,gap)) * (.67*(1.-smoothstep(0.,.042,d)) + .33*(1.-smoothstep(0.,.21,d)));
}

// The whole wearing course is laid out in the catalog. It runs under
// the markings and across the crown, continuously through every repair.
QuenchSurface yardPaving(QuenchSurface s, QuenchSurfaceInput i) {
    const float2 p = i.world.xz - float2(-2310,-2750);
    // Looking along the street a pixel can span several metres.
    const float w = pixelAcross(p);
    const float centre = p.x+100.5;
    const float edge = min(centre+3.931,15.4-centre);
    const float lane = s.albedo.r / max(.01,i.color.r);
    const float wash = valueNoise(p*float2(2.6,.55))-.5;
    const float stain = valueNoise(p*.68)-.5;

    // Filter pits, crushed rock and patches of exposed aggregate at
    // different scales. Only the finest features use an explicit fade.
    // Disturb the small aggregate phases continuously. Keep the
    // derivatives in that frame to retain stable mips in motion.
    float2 feed=p+float2(.287*wash+.72*stain,.58*stain-.051*wash);
    float2 crossGrain = float2(.89*feed.x+.456*feed.y,.89*feed.y-.456*feed.x);
    const float4 rake = roadSample(crossGrain/7.14);
    const float grit = rake.b-.44;
    const float attrition = saturate(.52+.64*stain+1.6*(lane-.46)+.45*wash);
    float gravel, stone, bloom;
    float2 slope;
    crushedStone(feed,grit,wash,gravel,stone,bloom,slope);
    const float rut = abs(abs(centre)-2.08);
    const float track = 1.-smoothstep(.09,.49,abs(rut-.79)+.14*wash+.13*stain);
    const float rough = smoothstep(-.33,.21,.76*stain+.54*wash+.3*gravel+.16*grit);
    const float damage = rough*(1.-smoothstep(.03,1.04,edge));
    const float seam = edge+.013*grit+.009*stain+damage*(.033*grit+.041*wash+.026*stone);
    const float aa = min(.16,.5*fwidth(seam));
    const float caulk = (1.-smoothstep(.006,.026+aa,abs(seam)))*.023/(.023+aa);
    const float2 frost=p+float2(.88*stain,.53*valueNoise(p*.374+1.57));
    const float large = fractureDepth(frost,wash,grit);
    const float small = fractureDepth(float2(.821*frost.x+.57*frost.y,.57*frost.x-.821*frost.y)*1.48+3.46,stain,grit);
    const float block = smoothstep(-.17,.23,stain+.39*bloom+.18*wash);
    // The alpha mips already carry subpixel coverage. Do not mask out
    // a lengthwise crack when only the depth axis becomes subpixel.
    const float split = saturate(max(large*(.24+.84*block+.33*damage),
        small*(.12+.40*rough+.63*damage))*smoothstep(.23,.492,lane));
    const float quartz = smoothstep(.20,.51,gravel+.12*wash)*(1.-smoothstep(.017,.062,w));
    const float pit = 1.-smoothstep(-.31,-.17,gravel+.16*grit);
    const float toe = exp(-max(0.,edge)*23.);
    const float dust = (.19+.42*rough)*(1.-smoothstep(.04,.47,edge));
    const float fleck = max(.23,.99+.051*bloom+.047*stain+.029*wash
                          +(.946+.374*attrition)*stone+(.088+.16*damage)*grit-.079*track);
    const float binder = max(.048,lane*(1.-.25*pit));
    float3 tar = float3(.172,.159,.140)*binder*fleck+float3(.101,.089,.073)*quartz;
    tar = lerp(tar,float3(.175,.127,.089)*(.81+.59*stone+.36*grit),dust);
    const float flake = smoothstep(.21,.578,.61*grit-.88*stone+.232*wash+.17*track+.21*rough+.13*(attrition-.5));
    const float life = saturate(.711+.42*lane+.39*stone+.129*wash-.164*track-.058*rough-.98*flake);
    const float paint = step(.5,i.color.r)*life*(1.-.42*split);
    s.albedo = lerp(tar,i.color.rgb*(.43+.414*lane+.31*stone+.13*wash+.11*grit),paint);
    s.albedo *= (1.-.7*split)*(1.-.54*caulk)*(1.-.56*toe);
    s.roughness = clamp(lerp(.666+.219*lane-.106*track+.09*caulk+.143*stone-.136*quartz,.63+.17*stone,paint),.43,.97);
    s.occlusion *= (1.-.66*toe)*(1.-.55*split);
    s.normal=i.normal;
    aggregateNormal(s,slope*(.94-.22*track+.22*attrition+.28*damage-.37*paint),float3(1,0,0),float3(0,0,1));
    return relief(s,i.world,.00115*stone+.00076*grit+.0021*paint+.006*lane-.006*split-.003*caulk);
}

QuenchSurface saltwindYard(QuenchSurfaceInput i) {
    float kind = quenchMaterial.params[0].x;
    QuenchSurface s = yardStock(i,kind);
    [branch] if (kind == 43.) {
        // A ray to the yard crosses the flutes on the far side as well.
        // Spread the transmitted colour across the prism field. The tube
        // and the leads occlude this return before the outer pass.
        float angle=i.uv.x*96.;
        float glint=(1.-smoothstep(.07,.61,fwidth(angle)))*cos(angle*6.2831853);
        float scatter=.92+.077*glint+.058*valueNoise(i.uv*float2(96.,21.));
        s.albedo=i.color.rgb*float3(.94,.89,.103)*scatter;
        s.opacity=.966;
        s.roughness=.396;
        return s;
    }
    [branch] if (kind == 38.) {
        // The amber moulding over the stopped truck has a clear belt between
        // two prism fields. Let the actual tube show through at the centre.
        // Fade the vertical flutes before they beat against the pixel grid.
        float y=i.uv.y;
        float through=abs(dot(i.normal,i.view));
        float crown=smoothstep(.116,.123,y);
        float belt=smoothstep(.073,.076,y)*(1.-smoothstep(.088,.091,y));
        float collar=1.-smoothstep(.032,.036,y);
        float frequency=i.uv.x*96.;
        float resolved=1.-smoothstep(.16,.66,fwidth(frequency));
        float grooved=resolved*(1.-crown)*(1.-.68*belt);
        float returnFace=smoothstep(.35,.8,i.normal.y)*(1.-crown);
        float ridge=cos(6.2831853*frequency);
        float fleck=valueNoise(i.uv*float2(128.,347.))-.5;
        float seat=1.-smoothstep(.021,.034+.002*fleck,y);
        float edge=pow(1.-saturate(through),2.6);
        float3 across=cross(i.normal,float3(0,1,0));
        s.normal=normalize(i.normal+across*(grooved*(.275+.19*returnFace)*sin(6.2831853*frequency)));
        // One traversal between the visible cartridge and the eye.
        float transmission=.21+.169*belt+.135*crown-.036*collar-.078*grooved*ridge-.118*seat;
        s.opacity=lerp(1.-transmission,.952,edge);
        s.albedo=i.color.rgb*float3(.96,.684,.113)*(1.-.33*seat+.138*grooved*ridge+.043*fleck);
        // Amber return from the moulded steps. Use incident daylight only,
        // so the parked truck never supplies a pool of light.
        float3 incident=quenchFrame.skyAmbient.rgb+.24*quenchFrame.sunColor.rgb*
            (saturate(quenchFrame.sunDir.y)*quenchFrame.sunDir.w/QUENCH_PI);
        float wrap=(1.-seat)*(.136+.114*grooved*ridge+.161*returnFace+.096*belt);
        s.emissive=incident*float3(.82,.152,.003)*wrap;
        s.roughness=clamp(.205+.05*collar+.027*fleck+.11*seat+.102*returnFace,.14,.42);
        s.coat=.18;
        s.coatRoughness=.081+.12*seat;
        s.coatReflectance=.040;
        return s;
    }
    [branch] if (kind == 36.) {
        // The two faces share one sheet. The lower seal retains a little
        // salt after drying. Use the actual pane UVs, even on a tilted sash.
        float2 rim = min(i.uv,1. - i.uv);
        float along = dot(i.world.xz,float2(.91,1.13));
        float trace = valueNoise(float2(along*19.,i.world.y*5.));
        float seal = (1.-smoothstep(.004,.033,min(rim.x,rim.y))) * (.26+.74*trace);
        float deposit = max(seal,(1.-smoothstep(.003,.060*trace+.02,i.uv.y)) * trace);
        float incidence = saturate(abs(dot(i.view,i.normal)));
        float grazing = pow(1.-incidence,4.);
        s.opacity = lerp(s.opacity+.15*deposit,.92,grazing);
        s.roughness += .22*deposit;
        s.albedo = lerp(s.albedo, float3(.25,.25,.23), .39*deposit);
        // The sky and workshop supply their own reflection and light.
        s.coat = 1.;
        s.coatRoughness = s.roughness;
        s.coatReflectance = .074;
        return s;
    }
    // The lens (4), steelwork (46) and glare (0) share the tower instance.
    if (i.custom.w > 1.5 && i.custom.w < 2.5 && kind == 0.) { // from 3 on it is a rope
        // A small core with a softer skirt. Most of the light lands in a
        // pixel even at low resolution, without covering the dark gaps.
        float d2 = dot(i.uv, i.uv);
        s.opacity = i.custom.x * i.color.a * (.21*exp2(-37.*d2) + .023*exp2(-6.*d2));
        s.albedo = 0.;
        s.emissive = i.color.rgb*9.5;
        return s;
    }
    if (kind == 15.) {
        // The opaque sign plate carries coverage in RGB and distance in
        // the unused alpha. Use the filtered colour at a distance. Only
        // sharpen the edge when a texel covers several screen pixels.
        float2 footprint = fwidth(i.uv) * quenchMaterial.params[0].zw;
        float useField = 1.-smoothstep(.42,1.05,max(footprint.x,footprint.y));
        float paper = saturate(.5+(s.opacity-.5)/max(.002,fwidth(s.opacity)));
        // The teal sail and the navy type share a plate. Select the ink
        // by chroma, keeping a single sample for light and dark signs.
        float teal = step(.12,s.albedo.g-s.albedo.r);
        float3 ink = lerp(quenchMaterial.params[1].rgb,quenchMaterial.params[2].rgb,teal);
        // Correct coverage only in the edge texels. Keep the chalking
        // and runoff baked into the colour at full magnification.
        float3 colour = sqrt(max(0., s.albedo));
        float3 span = (1.-sqrt(ink))*sqrt(i.color.rgb);
        colour += (paper-s.opacity)*span*useField;
        s.albedo = saturate(colour)*saturate(colour);
        s.opacity = 1.;
    }
    // Restore normalTexture.scale in the tangent plane without sampling
    // the map twice. The macroscopic folds of the cladding follow below.
    float strength = quenchMaterial.params[0].y;
    float3 detail = s.normal - i.normal*dot(s.normal, i.normal);
    s.normal = normalize(s.normal+(strength-1.)*detail);
    if (kind == 46.) return s;
    [branch] if (kind==28.) {
        // Sailcloth luminance covers two metres. The shared yarn relief
        // covers only 21 cm. Keep the two pitches independent.
        float2 grain=i.uv*(2./.21);
        s.normal=quenchNormalFromMap(i,quenchTexture2.Sample(quenchSampler2,grain).rgb);
        s.normal=normalize(lerp(i.normal,s.normal,strength));
        return s;
    }
    [branch] if (kind==26.) {
        // The large chart is two full curtains. The reinforcement under
        // the coloured laminate has a much finer, shallow basket weave.
        // Fade before individual yarns drop below the pixel footprint.
        float2 p=float2(i.uv.x,frac(i.uv.y*2.))*float2(14.3048,4.856)-.142;
        float hem=min(min(p.x+.019,14.0398-p.x),min(p.y,4.572-p.y));
        float distance=min(abs(hem-.048),min(abs(p.y-1.511),abs(p.y-3.033)));
        float2 weave=p/float2(.00169,.00185);
        // Slight wandering of the scrim where the stock has stretched.
        weave+=s.normal.zy*.71+s.roughness*1.41;
        float2 width=fwidth(weave);
        float resolve=1.-smoothstep(.18,.5,max(width.x,width.y));
        float filter=max(.0004,.68*fwidth(distance));
        float fringe=1.-smoothstep(.0012-filter,.0012+filter,abs(distance-.011));
        float pressed=1.-smoothstep(.011-filter,.011+filter,distance);
        float contact=(1.-smoothstep(.003,.019,filter));
        s.albedo*=1.-contact*(.286*fringe+.127*pressed);
        s.roughness+=contact*(.041*fringe-.068*pressed);
        [branch] if (resolve>0.) {
            float2 xy=frac(weave)*6.2831853;
            float2 w=sin(xy);
            float2 turn=cos(xy);
            float2 slope=w*(.057+.024*turn.yx)*resolve;
            float3 woven=quenchNormalFromMap(i,float3(.5+.5*slope,1.));
            s.normal=normalize(s.normal+woven-i.normal);
            float rib=turn.x+turn.y-.46*turn.x*turn.y;
            s.albedo*=1.+.029*rib*resolve;
            s.roughness=clamp(s.roughness+.019*rib*resolve,.24,.89);
        }
        return s;
    }
    [branch] if (kind==25.) {
        // The hinge plates on the floating landing and outer heads
        // share the tread, but sit outside the workshop visibility map.
        if (i.custom.w <= 0.) return s;
        // Traffic turns out of the stair opening and follows the aisle.
        // Leave mill scale under the kick rail and along the far wall.
        YardRoom room=roomAt(i.custom.w);
        float3 p=roomPoint(i.world,room);
        float2 at=float2(-p.z,p.x+room.depth);
        float variation=clamp(s.albedo.g*3.-.43,-.41,.4);
        float throat=length(float2(at.x-10.367,min(0.,at.y-3.84)));
        float walk=length(float2(max(0.,at.x-10.01),at.y-3.27));
        float distance=p.y>4. ? min(throat,walk) :
            length(float2(max(0.,abs(at.x-9.662)-.693),max(0.,at.y-10.53)));
        float pass=1.-smoothstep(.087,.96,distance+.17*variation);
        float toe=p.y>4. ? min(min(at.y-.195,13.139-abs(at.x)),length(float2(
            max(0.,.49-abs(at.x-10.367)),at.y-6.026))) :
            min(1.195-abs(at.x-9.662),11.339-at.y);
        float dust=1.-smoothstep(.03,.46,toe+.11*variation);
        float covered=1.-smoothstep(.02,.197,toe);
        s.albedo*=lerp(float3(.82,.83,.827),float3(1.12,1.15,1.16),pass);
        s.albedo*=lerp(float3(1.,1.,1.),float3(.78,.608,.481),dust)*(1.-.49*covered);
        s.roughness=clamp(s.roughness+.141*dust-.071*pass-.076*variation,.25,.93);
        s.metallic=saturate(s.metallic+.112*pass-.33*dust);
        s.occlusion*=1.-.39*covered;
        [branch] if (p.y>4.) {
            // The alpha plane contains both stores decks. Each pair of
            // strips overlaps by half a metre at the centre of the aisle.
            float right=step(0.,at.x);
            float band=(i.custom.w<.2?0.:2.)+right;
            float2 uv=float2(.5+(at.x-(right-.5)*13.25)/13.75,.25*(band+at.y/6.5));
            float2 rate=1./float2(13.75,26.);
            float clear=quenchTexture1.SampleGrad(quenchSampler1,uv,rate*ddx(at),rate*ddy(at)).a;
            s.albedo*=.32+.68*clear;
            s.occlusion*=saturate(.07+1.17*clear);
            s.roughness=lerp(.75,s.roughness,clear);
        }
        return s;
    }
    [branch] if (kind==23. || kind==24.) {
        // A stock wiper and a wiper carrying pump parts share the same
        // weave. Only the latter receives their baked local visibility.
        float clear=kind==23. ? s.opacity : 1.;
        float oil=1.-smoothstep(.07,.38,dot(s.albedo,float3(.21,.72,.07)));
        s.albedo*=.19+.81*clear;
        s.occlusion*=saturate(.06+1.25*clear);
        s.roughness=lerp(.91,.55,oil);
        s.opacity=1.;
        return s;
    }
    float3 p = i.world;
    float night = i.custom.x;
    // The print is on the rolled surface itself. Saltwind traces the
    // cabinet, boots, rain lips and hose against each receiving plane.
    // The red channel is their visibility to the sky. A backlit pane
    // still receives the sun and its shadows like any other material.
    [branch] if (kind == 33. || kind == 34.) {
        float open = quenchTexture1.Sample(quenchSampler1,i.uv).r;
        s.occlusion = open;
        s.albedo *= .78 + .22 * open;
        if (kind == 33.)
            s.emissive += night * s.albedo * (s.albedo + .19) * float3(1.17,1.13,1.01);
        return s;
    }
    // The production hall and stock room also run a day shift.
    if (kind == 16.) {
        // Keep the optical face separate from the pool of light. The four
        // trays have satin reflectors and recessed lens cups. Integrate each
        // row to its mean radiance before the cells can alias in motion.
        float2 footprint = fwidth(i.uv);
        float power = 2.4;
        if (i.uv.x >= 2.) {
            float2 uv = i.uv - float2(2.,0.);
            float2 tray = abs(uv - float2(12.,8.));
            float2 edge = min(tray, float2(12.,8.) - tray);
            float2 cell = frac(uv) - .5;
            float radius = length(cell);
            float filter = max(footprint.x,footprint.y);
            float lens = 1.-smoothstep(.143-.42*filter,.193+.42*filter,radius);
            float bezel = 1.-smoothstep(.27-.33*filter,.38+.33*filter,radius);
            float spread = saturate(1. - 2.75*radius);
            float light = .23 + .66*bezel + .7*spread + 12.8*lens;
            float gap = smoothstep(.032-.5*filter,.115+.5*filter,min(edge.x,edge.y));
            power = lerp(light,1.56,smoothstep(.15,.55,filter));
            power *= lerp(.13 + .87*gap,.956,smoothstep(.28,1.29,filter));
            // Compensate for coverage loss as an entire module approaches
            // a few pixels. Do not flare the panel in a glancing close-up.
            power += 8.6*smoothstep(.41,1.61,min(footprint.x,footprint.y));
            s.albedo *= .40;
        }
        s.emissive += i.color.b<.62 ? 17.*float3(1.,.73,.46) : power*float3(.921,.969,1.);
    }
    [branch] if (kind == 29.) {
        // Pressed glass, with narrow ribs around the bell. Remove the
        // unresolved modulation before it can sparkle during a pass.
        float width = fwidth(i.uv.x) * 112.;
        float rib = cos(703.71675 * i.uv.x) * (1.-smoothstep(.15,.55,width));
        float facet = .93 + .07 * rib;
        s.albedo *= facet;
        s.roughness = .245 + .058 * rib;
        float3 lamp = i.color.b > i.color.r ? float3(7.6,9.3,11.) : float3(11.,8.1,5.3);
        s.emissive += night * lamp * facet * (1. - .31 * i.uv.y);
    }
    if (kind > 0. && kind < 5.) {
        float3 lamp = kind == 1. ? float3(1.22,.93,.61) :
                      kind == 2. ? float3(1.61,.71,.22) :
                      kind == 3. ? float3(11.,8.1,5.3) : float3(16.,.48,.08);
        if (kind == 3. && i.color.b > i.color.r * 1.5) {
            // The marine post has a clear blue core and four paler opal
            // ribs. Carry the light on the ribs through oblique views and
            // use their mean output on the single distant diffuser.
            float clear = 1. - smoothstep(.45,.58,i.color.r / max(.001,i.color.b));
            lamp = lerp(float3(.038,.43,1.29), float3(.135,1.63,4.95), clear);
        }
        // Warm blocks of working light behind the alternating dark panes.
        // Leave the blinds and steel glazing bars opaque against the glass.
        if (kind < 3.) {
            float across = abs(s.normal.z)>.65 ? p.x : p.z;
            float pane = valueNoise(float2(floor(across*.82),floor(p.y*.54)));
            float ceiling = .65 + .35 * smoothstep(.1,.93,frac(p.y*.48));
            lamp *= (.44 + .35*pane) * ceiling;
        }
        s.emissive += night * lamp;
    }
    // Keep the colours of the works through the weathered enamel and
    // zinc maps. The catalog far batch has the same mean reflectance.
    if (kind == 5. || kind == 6. || kind == 10. || kind == 11. || kind == 14.) {
        s.albedo = min(.94, .18*i.color.rgb + s.albedo*float3(1.70,1.93,2.36));
    }
    if (kind == 12. || kind == 17.) {
        s.albedo = min(.92, .23*i.color.rgb + s.albedo*float3(3.02,3.27,3.78));
    }
    if (kind == 17.) {
        // A rolled lock seam. The axial pitch is an estimate.
        float phase=i.uv.y/.137-.5*i.uv.x;
        float amount=1.-smoothstep(.059,.54,fwidth(phase));
        float fold=amount*(1.-smoothstep(.009,.049,abs(frac(phase)-.5)));
        s.albedo*=1.-.26*fold;
        s=relief(s,i.world,.0027*fold);
    }
    if (kind == 20.) {
        float top=saturate(-i.normal.y);
        float3 sun=quenchFrame.sunColor.rgb*(saturate(quenchFrame.sunDir.y)*quenchFrame.sunDir.w/QUENCH_PI);
        float dust=.92+.116*valueNoise(p.xz*.87)+.04*valueNoise(p.xy*8.6);
        s.emissive+=(quenchFrame.skyAmbient.rgb+sun*(.23+.46*top))*dust*(1.12+.32*top);
    }
    if (kind == 5. || kind == 6.) {
        bool roof = kind == 6.;
        float3 along = roof || abs(i.normal.z)>.65 ? float3(1,0,0) : float3(0,0,1);
        float q = dot(p,along) * (roof ? 1.64 : 3.32);
        float show = 1. - smoothstep(.18,.56,fwidth(q));
        float a = frac(q);
        float fold = smoothstep(.33,.446,a) * (1.-smoothstep(.555,.671,a));
        float lip = smoothstep(.18,.426,a)*(1.-smoothstep(.426,.5,a)) -
                    smoothstep(.5,.574,a)*(1.-smoothstep(.574,.82,a));
        s.normal = normalize(s.normal + along * lip * show * .38);
        float marks = valueNoise(float2(dot(p,along)*2.1, roof ? p.z*.19 : p.y*.16));
        s.albedo *= (1.-.17*show*fold)*(.85+.2*marks);
    }
    if ((kind==5. || kind==18. || kind==19.) && i.custom.w>0. && i.custom.w<=.375)
        return sheetExposure(s,i,kind);
    if (kind == 9.) return yardPaving(s,i);
    // Zinc lids in the channel, one gunmetal strip in the distance.
    // The soft edge of the seal also reaches the concrete shoulders.
    if (kind == 37.) s = yardPontoon(s,i);
    if (kind == 37. || kind == 12. || kind == 0.) {
        if (i.normal.y>.84 && abs(p.y-fuelSeat.y)<.05) {
            float3 deck = yardRelative(p);
            float foot = shoeContact(deck,fuelSeat);
            if (kind == 37.) {
                [unroll] for (int j = 0; j < 6; ++j)
                    foot = max(foot,shoeContact(deck,serviceSeats[j]));
            }
            s.occlusion *= 1.-.76*foot;
            s.albedo *= 1.-.17*foot;
        }
        return s;
    }
    if (kind == 39.) return yardRubTimber(s,i);
    if (kind == 40.) return yardLaunching(s,i);
    if (kind == 41.) return yardRampLantern(s,i);
    if (kind == 42.) return yardEdgePaint(s,i);
    if (kind == 44.) return yardWheelPath(s,i);
    if (kind == 45.) return yardGravel(s,i);
    if (kind >= 30. && kind <= 32.) return yardWalk(s,i,kind);
    if ((kind == 7. || kind == 13. || kind==21. || kind==22.) && i.normal.y>.84)
        return yardSlab(s,i,kind==13. || ((kind==21. || kind==22.) && i.color.b<i.color.r*.25));
    if (kind == 7. || kind == 8. || kind == 35.) {
        float2 at = p.xz - float2(-2310,-2750);
        float rough = valueNoise(at*.41);
        float fine = valueNoise(at*3.1);
        if (kind == 35.) {
            // Keep the scan's colour and shallow grain between the joints.
            s.roughness = clamp(.57 + .23*s.roughness + .06*(rough - .5), .58, .81);
        }
        s.albedo *= .82 + .17*rough + .11*fine;
        float damp = 1.-smoothstep(.04,.77,p.y+fine*.21);
        s.albedo *= lerp(1.,.38,damp);
        s.roughness *= 1.-.38*damp;
    }
    return s;
}
#endif
#define QUENCH_SURFACE_VERTEX yardFly
#define QUENCH_SURFACE saltwindYard
#include "quench/SurfaceEntries.hlsli"
