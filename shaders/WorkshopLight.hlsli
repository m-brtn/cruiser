// The outside sample is an upper bound on the light reaching an indoor
// finish. Use the same planes for the hull, paint, glazing, steel and floor.
// The room is axis-aligned in the bay, its door faces east (+X).
struct YardRoom {
    float x, y, z, halfWidth, depth, eave, rise, opening, lintel;
};
struct YardSeat {
    float x, y, z, halfWidth, halfDepth, radius;
};
#include "../assets_src/yard/openings.hlsli"

float3 yardRelative(float3 world) { return world - float3(-2310.,0.,-2750.); }
float3 roomPoint(float3 world,YardRoom room) {
    return yardRelative(world)-float3(room.x,room.y,room.z);
}

bool inWorkshop(float3 p,YardRoom room) {
    float roof=room.eave+room.rise*(1.-abs(p.z)/room.halfWidth);
    return p.x<-.045 && p.x>.045-room.depth && abs(p.z)<room.halfWidth-.045 &&
           p.y>.003 && p.y<roof+.018;
}

// For the shared fleet materials only the assembly shed contains hulls.
// No material parameters or per-instance boat state are borrowed here.
bool onStands(float3 world) {
    float3 p=roomPoint(world,assembly);
    return p.y<assembly.lintel && inWorkshop(p,assembly);
}

// A pair of through lights between the portal jambs and corner posts.
// The frame and any lowered shades occlude the beam in the shadow pass.
float workWindow(float2 yz,float unit,YardRoom room) {
    return min(.893*unit-abs(yz.x-4.62*unit),
               min(abs(yz.y)-(room.opening+1.07)*unit,
                   (room.halfWidth-1.07)*unit-abs(yz.y)));
}

float roomSun(float3 p,YardRoom room) {
    // At low sun the door admits a moving wedge of direct light. The
    // normal directional shadow pass still resolves equipment.
    // The white roof lights diffuse the beam, they do not pass it directly.
    float3 d=quenchFrame.sunDir.xyz;
    float2 at=p.yz*d.x-p.x*d.yz;
    float clearance=min(room.lintel*d.x-at.x,room.opening*d.x-abs(at.y));
    float cone=.00465*max(.3,-p.x);
    float pane=.69*smoothstep(-cone,cone,workWindow(at,d.x,room));
    return d.x>0. ? max(pane,smoothstep(-cone,cone,clearance)) : 0.;
}

float4 workshopLight(float3 p,YardRoom room,float3 n,float3 R,float roughness,
                   float3 sun,inout float3 ambient) {
    // Low-frequency diffuse transfer. Project the aperture onto the
    // receiving hemisphere, softening grazing angles by its angular size.
    // The two runs of roof lights and clerestories pass diffuse light.
    float3 sky=quenchFrame.skyAmbient.rgb;
    float3 ground=quenchFrame.groundAmbient.rgb;
    float3 direct=sun*(saturate(quenchFrame.sunDir.y)/QUENCH_PI);
    float3 portal=float3(-p.x,.55*room.lintel-p.y,clamp(-p.z,-room.halfWidth,room.halfWidth));
    float size=max(1.,room.opening*room.lintel*.637);
    float d2=dot(portal,portal);
    float invRange=rsqrt(d2+size);
    float open=size*invRange*invRange;
    float facing=saturate(dot(portal,n)*invRange+.60*open+.10);
    float wings=1.-smoothstep(room.opening-.2,room.opening+.25-p.x*.75,abs(p.z));
    float3 fromDoor=(sky*.85+ground*.63+.36*direct)*open*(.13+.87*facing)*(.23+.77*wings);
    float height=saturate(p.y/room.eave);
    float upward=saturate(.38+.62*n.y);
    float wallGap=room.halfWidth-abs(p.z);
    float side=saturate(.34+n.z*sign(p.z)*.66)/(1.+.045*wallGap*wallGap);
    float3 day=sky+direct*.70;
    float3 through=day*(.041+.168*upward+.147*side);
    // High bays face down. Their fill comes back from the slab beneath
    // them, not from an unoccluded sky. The liner above a pool and the
    // undersides of beams catch more of this than a flat deck does.
    float down=.5-.5*n.y;
    float toFloor=saturate(.5+.5*dot(n,normalize(float3(-.25*room.depth-p.x,-p.y-2.,-p.z))));
    float bank=saturate((room.halfWidth-abs(p.z))*.14);
    float along=smoothstep(.15,6.,-p.x)*smoothstep(.75,6.,room.depth+p.x);
    float fill=(.050+.083*down+.049*toFloor)*(.62+.38*along)*(.78+.22*bank);
    // Warm grey floor, cool lining. These are scene-linear estimates
    // for the installed lamps, independent of outdoor time and weather.
    float3 bounce=(ground+.21*sky)*(.130+.14*open)+float3(.935,.967,1.)*fill;
    float ends=min(room.depth+p.x,lerp(-p.x,room.halfWidth,wings));
    float wall=min(ends,wallGap);
    float base=min(p.y,wall);
    float joined=1.-.56*exp2(-max(.0,base)*4.3);
    float edge=(1.-.27*exp2(-max(0.,wall)*.96))*(abs(n.y)>.75 ?
        1.-.67*exp2(-max(0.,wall)*18.) : joined);
    float3 field=(fromDoor+through+bounce)*edge;
    // Keep a populated irradiance grid or a screen-space hit in charge.
    float grid=(uint(quenchFrame.options.w)&32u)!=0u ?
        saturate(5.-5.*quenchFrame.rayLighting.z*length(quenchFrame.cameraPos.xyz-
            (p+float3(room.x-2310.,room.y,room.z-2750.)))) : 0.;
    ambient=lerp(field,ambient,grid);

    // Parallax-correct projection to both roof slopes, four walls and
    // the floor. A bright sky reflection needs a path through the door.
    float g=room.rise/room.halfWidth;
    float2 slopes=float2(-g,g);
    float2 roof=(room.eave+room.rise-p.y-p.z*slopes)/max(.0001,R.y+R.z*slopes);
    float2 walls=float2(R.x>0. ? -p.x : room.depth+p.x,room.halfWidth-sign(R.z)*p.z);
    walls/=max(.0001,abs(R.xz));
    float floor=p.y/max(.0001,-R.y);
    float hit=max(0.,min(min(roof.x,roof.y),min(floor,min(walls.x,walls.y))));
    float3 q=p+R*hit;
    float blur=.065+.67*roughness*roughness*hit;
    float edgeDoor=min(min(q.y,room.lintel-q.y),room.opening-abs(q.z));
    float front=max(smoothstep(-blur,blur,edgeDoor),.72*smoothstep(-blur,blur,workWindow(q.yz,1.,room)));
    float throughDoor=R.x>0. ? front*smoothstep(-blur,.0,q.x) : 0.;
    float3 exterior=lerp(ground+.18*direct,sky*1.78,smoothstep(-.1,.14,R.y));
    // Reflect the surface at the end of the ray. A steel roof is much
    // darker than a lit concrete floor behind the camera.
    float floorView=1.-smoothstep(.06,.3+blur,q.y);
    float3 lining=(field*(.29+.17*height)+bounce*.63)*(.8+.53*floorView);
    float2 roofPoint=float2(abs(abs(q.z)-(.5*room.halfWidth+.29)),
                             abs(frac(-3.*q.x/room.depth-.04)-.5)*room.depth/3.);
    float kerb=min(.254*(room.halfWidth+.58)-roofPoint.x,1.36-roofPoint.y);
    float pane=min(kerb, q.y-room.eave);
    float strip=min(1.09-abs(q.y-room.eave+2.58),abs(q.z)-room.halfWidth+.4);
    float milky=smoothstep(-blur,blur,max(pane,strip))/(1.+.83*blur);
    float3 finish=lerp(lining,day*.94,milky);
    return float4(lerp(finish,exterior,throughDoor),1.);
}
