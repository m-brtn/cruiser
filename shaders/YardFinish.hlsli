// Break up repeats in a large, unmarked finish. Three translated copies of
// the same Saltwind scan meet on a triangular lattice. Keep their grain
// direction, their scale and the derivatives of the continuous surface.
float2 yardOffset(float2 node) {
    float3 h=frac(node.xyx*float3(.1031,.1030,.0973));
    h+=dot(h,h.yzx+33.33);
    return frac((h.xx+h.yz)*h.zy);
}

QuenchSurface yardStock(QuenchSurfaceInput i, float kind) {
    // All three sampled channels belong to one physical patch. Labels,
    // ropes, wires and the texture coordinates of instruments are exact.
    [branch] if (kind==27.) {
        // UVs retain shelf space across separate planks. The red plane
        // covers the small shelves, green the roll racks and blue the
        // machine bench. All three are read with the same sampler.
        bool table=i.uv.y>29.;
        bool fabric=i.uv.y>8. && !table;
        float row=fabric ? floor((i.uv.y-10.)*.25) : floor(.5*i.uv.y+.5);
        float tile=3.*i.custom.y+row;
        float2 offset=float2(tile-4.*floor(.25*tile),floor(.25*tile));
        float2 localBoard=(i.uv.yx-float2(table ? 32. : fabric ? 12.+4.*row : 2.*row,0.))*.61;
        float2 rate=fabric ? float2(.25,.5)/1.85 : .25/float2(.96,.48);
        float2 centre=fabric ? float2(.25,.5)*(float2(row,i.custom.y)+.5) : .25*(offset+.5);
        if(table){rate=1./float2(2.05,1.025);centre=.5;}
        float2 uv=centre+rate*localBoard;
        float3 visibility=quenchTexture1.SampleGrad(quenchSampler1,uv,rate*.61*ddx(i.uv.yx),rate*.61*ddy(i.uv.yx)).rgb;
        float clear=table ? visibility.b : fabric ? visibility.g : visibility.r;
        float plank=floor(table ? (localBoard.y+.375)*4./.75 : (localBoard.y+(fabric ? .8375 : .2196))*(fabric ? 8./1.675 : 3./.4392));
        float2 oak=localBoard.yx/float2(.637,.817)+yardOffset(centre*67.+plank);
        // Keep the growth direction. Alternate two sections of the same
        // scan along the board to break up the repeating knots.
        float blend=smoothstep(.15,.83,.5+.5*sin(3.83*localBoard.x+plank));
        float2 alt=oak+float2(.239,.081);
        float2 dx=ddx(i.uv)*float2(.61/.637,.61/.817);
        float2 dy=ddy(i.uv)*float2(.61/.637,.61/.817);
        float3 grain=lerp(quenchTexture0.SampleGrad(quenchSampler0,oak,dx,dy).rgb,
                          quenchTexture0.SampleGrad(quenchSampler0,alt,dx,dy).rgb,blend);
        float3 relief=lerp(quenchTexture2.SampleGrad(quenchSampler2,oak,dx,dy).rgb,
                           quenchTexture2.SampleGrad(quenchSampler2,alt,dx,dy).rgb,blend);
        QuenchSurface board=(QuenchSurface)0;
        board.albedo=grain*quenchMaterial.baseColor.rgb*i.color.rgb*(.34+1.54*clear);
        board.occlusion=saturate(.07+1.15*clear);
        board.normal=quenchNormalFromMap(i,relief);
        board.roughness=clamp(.897-.78*grain.r,.58,.96);
        board.opacity=1.;
        board.anisotropyDirection=i.tangent.xyz;
        board.backlightTint=1.;
        return board;
    }
    const bool coating = kind == 5. || kind == 6. || kind == 7. ||
                         (kind >= 10. && kind <= 14.) || (kind >= 17. && kind <= 19.) || kind==21. || kind==22. ||
                         kind==31.; // The footway and bank already have a unique site map.
    const bool rolled = kind == 0. && quenchMaterial.params[0].z == 1.;
    const bool floorPlate = kind==25.;
    [branch] if (!coating && !rolled && !floorPlate) return quenchStandardSurface(i);

    // Resolve the patchy scale between the studs even at boot height.
    float2 source=floorPlate ? .507*i.uv : i.uv;
    float2 dx=ddx(source), dy=ddy(source);
    float2 grid=float2(source.x-.57735027*source.y,1.15470054*source.y)*1.76;
    float2 cell=floor(grid);
    float2 f=grid-cell;
    float stepToNeighbour=f.x+f.y>1. ? -1. : 1.;
    if (stepToNeighbour<0.) { cell+=1.; f=1.-f; }
    float3 weight=max(0.,float3(1.-f.x-f.y,f));
    // First derivatives vanish at the perimeter of each patch.
    weight*=weight;
    weight/=dot(weight,float3(1.,1.,1.));
    float2 uv0=source+yardOffset(cell);
    float2 uv1=source+yardOffset(cell+float2(stepToNeighbour,0.));
    float2 uv2=source+yardOffset(cell+float2(0.,stepToNeighbour));
    float3 albedo=weight.x*quenchTexture0.SampleGrad(quenchSampler0,uv0,dx,dy).rgb
                 +weight.y*quenchTexture0.SampleGrad(quenchSampler0,uv1,dx,dy).rgb
                 +weight.z*quenchTexture0.SampleGrad(quenchSampler0,uv2,dx,dy).rgb;
    float3 n;
    float2 mr=1.;
    float cavity=1.;
    // The mill repeats every 26 mm. Sample the relief and polished
    // crowns together, independently of the broad marks in the metal.
    [branch] if (floorPlate) {
        float3 mill=quenchTexture1.Sample(quenchSampler1,i.uv).rgb;
        n=quenchTexture2.Sample(quenchSampler2,i.uv).rgb;
        mr=mill.gb;
        // A compressed block of the scan is about three millimetres.
        // Pull the deepest scratches up out of black. Varying polish
        // changes the highlight more than the colour on a worn crown.
        float bare=smoothstep(.43,.91,mr.y);
        float oxide=saturate(1.37-2.67*albedo.b);
        mr.x=mr.x*.67+.231+.103*oxide;
        mr.y*=1.-.49*oxide;
        cavity=mill.r;
        albedo=lerp(albedo,float3(.421,.407,.389),.13+.14*bare);
        albedo*=lerp(.90,1.19,bare)*lerp(.61,1.,cavity);
    } else {
        n=weight.x*quenchTexture2.SampleGrad(quenchSampler2,uv0,dx,dy).rgb
         +weight.y*quenchTexture2.SampleGrad(quenchSampler2,uv1,dx,dy).rgb
         +weight.z*quenchTexture2.SampleGrad(quenchSampler2,uv2,dx,dy).rgb;
    }
    [branch] if (rolled && quenchHasTexture(1))
        mr=weight.x*quenchTexture1.SampleGrad(quenchSampler1,uv0,dx,dy).gb
          +weight.y*quenchTexture1.SampleGrad(quenchSampler1,uv1,dx,dy).gb
          +weight.z*quenchTexture1.SampleGrad(quenchSampler1,uv2,dx,dy).gb;
    QuenchSurface s=(QuenchSurface)0;
    s.albedo=albedo*quenchMaterial.baseColor.rgb*i.color.rgb;
    s.opacity=1.;
    s.roughness=quenchMaterial.surface.x*mr.x;
    s.metallic=quenchMaterial.surface.y*mr.y;
    s.normal=quenchNormalFromMap(i,n);
    s.anisotropyDirection=i.tangent.xyz;
    s.occlusion=cavity;
    s.backlightTint=1.;
    return s;
}

YardRoom roomAt(float index) {
    if (index<.2) return joinery;
    if (index>.32) return outfitting;
    return assembly;
}

float yardSun(QuenchSurfaceInput i,float outside) {
    // The glazing sits inboard of the cladding. Its outer face still
    // sees the sun. The head and bars cast ordinary directional shadows.
    if (quenchMaterial.params[0].x==36. && i.front) return outside;
    [branch] if (i.custom.w<=0. || i.custom.w>.26 || outside<=0.) return outside;
    YardRoom room=roomAt(i.custom.w);
    float3 p=roomPoint(i.world,room);
    return inWorkshop(p,room) ? outside*roomSun(p,room) : outside;
}

float3 yardRays(QuenchSurfaceInput i,float3 outside) {
    return outside*yardSun(i,1.);
}

float4 yardEnvironment(QuenchSurfaceInput i,QuenchSurface s,float3 R,float roughness,
                       float3 sun,inout float3 ambient) {
    if (quenchMaterial.params[0].x==36. && i.front) return 0.;
    [branch] if (i.custom.w<=0. || i.custom.w>.26) return 0.;
    YardRoom room=roomAt(i.custom.w);
    float3 p=roomPoint(i.world,room);
    [branch] if (!inWorkshop(p,room)) return 0.;
    return workshopLight(p,room,s.normal,R,roughness,sun,ambient);
}

// The same survey gives both the cladding and the concrete their damp line.
// Dimensions in metres. Only evaluate the close contact details near a wall.
float toeDistance(float2 p,YardRoom room) {
    float2 q=p-float2(room.x,room.z);
    float span=abs(q.y);
    float side=span-room.halfWidth;
    float back=-q.x-room.depth;
    float frontGap=span-room.opening;
    float rearGap=span-4.355;
    float front=abs(q.x-.15);
    float end=abs(back-.249);
    float longSide=abs(side-.126);
    // Stop at the personnel doors. Their thresholds are set back from the flashing.
    float kiosk=abs(span-.5*(room.halfWidth+room.opening));
    front+=.086*(1.-smoothstep(.495,.599,kiosk));
    end+=.104*(1.-smoothstep(.495,.599,abs(q.y-room.halfWidth+3.)));
    longSide+=.09*(1.-smoothstep(.495,.599,abs(q.x+.5625*room.depth)));
    float a=max(max(-frontGap,side),front);
    float b=max(max(-rearGap,side),end);
    float c=max(max(q.x,back),longSide);
    // The white door post and the L guard stand separately, fore and aft.
    float2 post=abs(float2(q.x-.123,frontGap-.048))-float2(.239,.19);
    float2 guard=abs(float2(q.x-.419,frontGap+.154))-.08;
    float2 rearGuard=abs(float2(back-.419,rearGap+.154))-.08;
    float tower=max(post.x,post.y);
    return min(min(max(guard.x,guard.y),max(rearGuard.x,rearGuard.y)),min(tower,min(a,min(b,c))));
}

float sillDistance(float2 p,YardRoom room) {
    float2 q=p-float2(room.x,room.z);
    float front=max(abs(q.x+.005),abs(q.y)-room.opening+.35);
    float rear=max(abs(q.x+room.depth-.005),abs(q.y)-4.);
    return min(front,rear);
}

// The depth of shade under the hood and the length of the runoff vary along each edge.
// Signed distances are positive outside a frame. Gravity sets the direction of the streaks.
float underEdge(float2 q, float2 halfExtent,float grain) {
    float2 e=abs(q)-halfExtent;
    float gap=max(e.x,e.y);
    float edge=exp2(-max(0.,gap)*17.)*.52;
    float h=-q.y-halfExtent.y;
    float wash=saturate(.67+grain*.56)*exp2(-max(0.,h)*(2.1-grain*1.35));
    wash*=smoothstep(-.037,.018,h)*(1.-smoothstep(-.041,.051,e.x));
    return max(edge,.67*wash);
}

QuenchSurface sheetExposure(QuenchSurface s,QuenchSurfaceInput i,float kind) {
    YardRoom room=roomAt(i.custom.w);
    float3 q=roomPoint(i.world,room);
    float h=q.y;
    float span=abs(q.z);
    float left=room.halfWidth-span;
    float back=room.depth+q.x;
    bool side=left<min(-q.x,back);
    bool rear=back<-q.x;
    float edge=side ? left : min(-q.x,back);
    // Only the outside liners carry rain tracks. Keep the corrugation on both faces.
    if (edge>.023) return s;
    float along=side ? q.x : q.z;
    float pitch=room.depth*.125;
    float bay=floor(-q.x/pitch);
    float centre=q.x+(bay+.5)*pitch;
    float cornice=side ? room.eave : room.eave+room.rise*left/room.halfWidth;
    float2 loc=float2(side?i.world.x+2310.:i.world.z+2750.,h);
    float2 p=float2(along+(side ? 91. : 17.),h);
    float pixel=length(fwidth(i.world));
    float fine=1.-smoothstep(.009,.058,pixel);
    float moss=valueNoise(p*float2(1.46,2.52));
    float rain=valueNoise(loc*float2(8.7,1.42)+moss*.52)-.5;
    float rivulet=(valueNoise(loc*float2(52.4,2.8)+.82*rain)-.5)*fine;
    float tone=dot(s.albedo/max(.004,i.color.rgb),float3(.213,.715,.072));
    float grain=clamp(1.34*rain+1.55*rivulet+.56*(moss-.5)+.47*(tone-.4),-1.,1.);
    float3 warm=float3(.94,.854,.734);
    if (kind==18.) {
        // Formed concrete, a thin damp band above the sealant and a protected arris.
        float stain=valueNoise(loc*float2(.71,2.7)+float2(53.8,14.4));
        float grunge=saturate(.045+.36*moss+.35*stain+.157*grain+.15*(tone-.44));
        float bottom=h-.008-.044*grunge*grunge-.012*rivulet-.026*fine*(tone-.44);
        float damp=1.-smoothstep(-.005,.014,bottom);
        float film=exp2(-max(0.,bottom)*18.)*(.44+.43*moss);
        float hem=exp2(-abs(h-.148)*54.);
        s.albedo=i.color.rgb*(.226+.175*tone+.04*rain+.051*moss);
        s.albedo*=lerp(float3(1.,.992,.963),warm,film)*max(.15,1.-.28*hem-.32*damp-.28*film);
        s.occlusion*=1.-.53*hem-.55*exp2(-max(.0,h-.008)*59.);
        s.roughness=clamp(.895-.17*film+.075*grain,.57,.97);
        return relief(s,i.world,.00066*grunge-.00061*damp);
    }
    float panel=abs(span-.5*(room.halfWidth+room.opening));
    float strip=side ? abs(centre) : panel;
    float frame=side ? .5*pitch-.535 : .5*(room.halfWidth-room.opening)-1.;
    if (kind==19.) {
        // Lower painted steel. Splash from the slab fades above the first line of screws.
        float header=rear && !side ? 2.42 : 2.68;
        float offset=h-.216;
        float hem=exp2(-abs(header-h)*22.);
        float dirt=saturate(.41+.37*rain+.45*moss+.14*rivulet);
        float damp=exp2(-max(0.,offset-.012*grain)*(7.8-4.2*dirt))*dirt;
        float dark=side && (bay==2. || bay==6.) ?
            underEdge(float2(centre,h-1.87),float2(1.,.56),grain) : 0.;
        float corner=side ? abs(abs(centre)-pitch*.5)-.082 :
            min(abs(left)-.23,abs(span-(rear?4.355:room.opening))-.135);
        float lip=exp2(-max(0.,corner)*10.);
        float age=.794+.128*moss+.054*grain;
        s.albedo=min(.93,.354*i.color.rgb+s.albedo*float3(1.25,1.09,1.18))*age;
        s.albedo*=lerp(1.,warm,damp)*(1.-.45*damp-.13*hem)*(1.-.47*dark)*(1.-.21*lip);
        s.occlusion*=(1.-.3*lip)*(1.-.4*exp2(-max(.0,offset)*39.))*(1.-.65*dark);
        s.roughness=clamp(s.roughness-.11*damp+.058*grain,.38,.91);
        return s;
    }
    // Light sheeting. Tie the marks under the vents, window rails and barge to their actual sizes.
    float mark=0.;
    if (side) {
        mark=underEdge(float2(strip,h-room.eave+2.58),float2(frame,1.12),grain);
        mark=max(mark,.5*exp2(-max(0.,pitch*.5-strip-.076)*16.));
    } else if (rear) {
        float inlet=i.custom.w<.2 ? 5.18 : i.custom.w<.32 ? 7. : 5.14;
        mark=max(underEdge(float2(span-inlet,h-room.eave+2.295),float2(1.055,.78),grain),
                 underEdge(float2(span-10.13,h-room.eave+2.42),float2(1.055,.78),grain));
    } else {
        mark=underEdge(float2(strip,h-4.62),float2(frame,.97),grain);
        float2 box=q.z<0. ? float2(1.31,.715) : float2(1.405,1.27);
        mark=max(mark,underEdge(float2(panel,h-room.eave+3.11),box,grain));
    }
    float roof=exp2(-max(.0,cornice-h)*(2.7-1.45*grain))*saturate(.68+.56*grain);
    float drip=saturate(.24*roof+.57*mark);
    s.albedo*=float3(.96,.961,.956)*(.993+.087*grain-.045*rain);
    s.albedo*=1.-float3(.888,.943,1.)*drip;
    s.occlusion*=1.-.37*mark-.25*roof;
    return s;
}

// Slot 3 on the slab finishes shares the crushed stone in RoadMix.
// Coordinate this field across panels, saw cuts and stencilled areas.
float4 yardStone(float2 uv) {
    return quenchTexture3.SampleGrad(quenchSampler3,frac(uv),ddx(uv),ddy(uv));
}

// The front and the rounded lip are one pour. Use the same response
// on every normal, including the near-vertical faces beside a drain.
QuenchSurface yardWalk(QuenchSurface s, QuenchSurfaceInput i, float kind) {
    const bool gutter=kind==31., turf=kind==32.;
    float2 p=float2(-2750.-i.world.z,i.world.x+2310.);
    float2 q=float2(p.x,p.y-.81*i.world.y);
    float ground=valueNoise(q*.84)-.5;
    float mark=valueNoise(q*float2(2.62,3.8)+ground*.64)-.5;
    float band=valueNoise(q*float2(8.7,12.3)+mark*.8)-.5;
    float2 st=q+float2(ground,mark)*.071;
    float4 fine=yardStone(st*1.723);
    float4 coarse=yardStone(float2(.467*st.x-.211*st.y,.467*st.y+.211*st.x));
    float stone=fine.b-.44,chip=coarse.b-.44;
    float shoulder=smoothstep(.0,.32,-107.335-p.y+.053*mark+.037*band);
    float aggregate=stone+.46*chip;
    float peaks=smoothstep(.22,.48,aggregate+.11*band);
    float pits=1.-smoothstep(-.42,-.22,aggregate+mark*.23+ground*.15);
    float speck=valueNoise(st*13.4)-.5;
    // The survey spans the width of the concrete and continues onto
    // the bank. Use it as pigment on both, never as a lit photograph.
    float3 scan=s.albedo/max(.004,i.color.rgb);
    float sand=dot(scan,float3(.21,.72,.07));
    float lichen=1.-smoothstep(-.28,.08,ground+.59*mark+.34*band+.17*speck+.18*aggregate);
    float soot=1.-smoothstep(-.34,-.03,.86*stone+.61*chip+.30*speck);
    float polish=smoothstep(.22,.37,stone+.18*chip-.31*mark);
    float3 fineTint=float3(.133,.098,.067)*max(.23,.99+.33*ground+.38*mark+.31*band+.72*aggregate);
    [branch] if (turf) {
        float grit=clamp(.949+.167*mark+.156*band+.54*aggregate+.073*peaks,.42,1.42);
        // Keep the sand continuous across the last visible concrete
        // edge. On the high side it grades into the dry island grass.
        float dry=smoothstep(.65,1.5,-p.y-107.33+.18*mark+.05*chip+.11*ground);
        float3 native=float3(.251,.174,.086)*(.834+.264*ground+.34*mark+.38*chip+.27*stone);
        s.albedo=max(.003,lerp(s.albedo,native,.89*dry)*grit);
        s.albedo*=lerp(float3(.659,.64,.692),float3(.856,.89,.954),shoulder);
        s.roughness=clamp(.94-.16*lichen+.095*mark,.64,.98);
        return relief(s,i.world,.002*chip+.005*sand+.002*stone+.002*mark);
    }
    // Hairlines in the slab run from its own edges. Rotate their
    // field independently of the wider cuts in the wearing course.
    float2 fracture=float2(.756*q.x-.655*q.y,.655*q.x+.756*q.y);
    float cracks=yardStone((fracture+float2(mark*.053,ground*.284))/6.714).a;
    float split=cracks*smoothstep(-.046,.23,ground+.45*mark+.11*speck);
    float dirt;
    if(gutter) {
        // Accumulation at the kerb's foot tapers across the pan.
        float d=p.y+104.896;
        float bed=(1.-smoothstep(.056,.319,d+.063*mark+.048*band))*smoothstep(-.094,-.02,d);
        dirt=(.086+.219*lichen)+bed*(.35+.44*lichen);
        float cast=.308+.067*ground+.061*mark+.029*band+.085*(sand-.44);
        s.albedo=i.color.rgb*max(.04,cast)*float3(.986,1.,1.046);
        s.normal=normalize(lerp(i.normal,s.normal,.183));
        split*=.34;
    } else {
        // The tint tapers from the bank. Avoid darkening the cast
        // joint on the street side with the same earth colour.
        float edge=saturate(6.6*(1.-1.174*i.color.b/max(.02,i.color.r)));
        float lap=edge-.38+.52*ground+.36*mark+.19*band+.21*chip+.17*speck;
        dirt=smoothstep(.06,.57,lap)*saturate(edge*1.52);
        s.albedo*=float3(.99,.967,.937)*(.939+.074*mark+.053*band);
    }
    float pepper=smoothstep(.266,.429,chip-.74*stone+.13*band+.27*mark);
    float rake=max(.38,1.+.247*aggregate+.037*peaks-.105*pits-.061*soot-.147*pepper);
    // Faint broom grooves catch light across each walking surface.
    float sweepPhase=827.*(q.x+.0017*mark+.017*ground+.004*chip);
    float comb=gutter ? 0. : sin(sweepPhase)*(1.-smoothstep(.48,2.52,fwidth(sweepPhase)));
    rake+=.019*comb;
    s.albedo=max(.003,lerp(s.albedo,fineTint,saturate(.49*dirt))*rake*(1.-.76*split)
                    +float3(.023,.021,.018)*polish);
    s.roughness=clamp(.736+.102*band+.12*ground+.131*chip+.112*dirt-.17*polish,.449,.96);
    s.occlusion*=1.-.41*split-.13*pits;
    return relief(s,i.world,.00053*aggregate+.0004*sand-.00097*pits-.0027*split+.0008*dirt-.00074*pepper+.000069*comb);
}

QuenchSurface yardSlab(QuenchSurface s, QuenchSurfaceInput i, bool paint) {
    float2 p=i.world.xz-float2(-2310,-2750);
    float pixel=length(fwidth(p));
    float near=1.-smoothstep(.032,.16,pixelAcross(p));
    float outline=1.-smoothstep(.032,.16,pixel);
    float wash=valueNoise(p*.139)-.5;
    float pour=valueNoise(p*float2(.65,.923)+wash*.45)-.5;
    float drag=valueNoise(p*float2(7.5,1.42)+pour*.59)-.5;
    float4 grains=yardStone(p*1.72);
    float4 coarse=yardStone(float2(.613*p.x-.257*p.y,.257*p.x+.613*p.y));
    float gravel=grains.b-.44, chips=coarse.b-.44;
    float2 panel=floor((p.yx+float2(84.,0.))/float2(8.,9.));
    float2 fracture=(p.yx+.36*float2(pour,wash)+drag*.018)/7.27;
    float crack=quenchTexture3.SampleGrad(quenchSampler3,frac(fracture+yardOffset(panel)),
                                          ddx(fracture),ddy(fracture)).a;
    // The hoist crosses the sill on a 5.79 m track. Scuffing and
    // polished strips build up gradually on the concrete and its paint.
    float straight=abs(abs(p.y-8.+.11*sin(p.x*.19))-2.895);
    float arc=abs(abs(length(p+float2(31.,-22.))-14.1)-2.895);
    float track=(1.-smoothstep(.06,.43,straight+.05*drag))*smoothstep(-52.,-27.,p.x);
    track+= (1.-smoothstep(.04,.39,arc+.064*drag))*smoothstep(-34.,-25.,p.x)*smoothstep(3.,11.,p.y);
    track*=saturate(.55+.51*drag+.65*pour+.39*chips);
    // Dry, steel-trowelled shop floor. The door line separates it
    // from the exposed broom finish on the approach.
    bool inside=quenchMaterial.params[0].x==21. || quenchMaterial.params[0].x==22.;
    float polish=1.,edge=2.;
    [branch] if (!inside) {
        float sill=min(sillDistance(p,assembly),min(sillDistance(p,joinery),sillDistance(p,outfitting)));
        polish=.84*(1.-smoothstep(.06,.68,sill+.16*pour+.065*drag));
        edge=min(toeDistance(p,assembly),min(toeDistance(p,joinery),toeDistance(p,outfitting)));
    }
    float split=crack*near*smoothstep(-.12,.34,wash+.78*pour+.16*drag)*(1.-polish);
    float3 scan=s.albedo/max(.004,i.color.rgb);
    float grit=dot(scan,float3(.21,.72,.07))-.44;
    float quartz=smoothstep(.22,.51,gravel-.19*chips)*near;
    float mixGrey=.305+.058*wash+.057*pour+.024*drag+
                   lerp(.318,.136,polish)*grit+.146*gravel+.073*chips+.064*quartz;
    float3 cement=lerp(float3(1.052,1.043,.938),float3(.911,.976,1.029),polish);
    float3 tint=paint ? (.72+.29*polish) : i.color.rgb;
    float3 colour=cement*tint*max(.058,mixGrey);
    float cover=0.;
    if (paint) {
        float wear=.57*gravel+.3*drag+.5*chips+.42*pour-.25*grit+.13*wash+.28*track;
        cover=1.-smoothstep(.16,.39,wear);
        if (inside) {
            // Flecks of paint are left in deep pores after the wheel
            // paths have worn through the surface of an aisle marking.
            cover*=.93-.88*smoothstep(.22,.38,.77*grit+.29*pour+.27*wash+.11*drag+.34*chips);
        }
        colour=lerp(colour,i.color.rgb*(.54+.34*grit+.15*gravel+.086*drag),cover);
    }
    s.albedo=max(0.,colour)*(1.-.57*split)*(1.-.28*track);
    s.roughness=saturate(.806-.415*polish-.103*track+.084*gravel+.159*pour+.119*wash);
    s.roughness=lerp(s.roughness,.64+.14*gravel,cover);
    // Keep fine aggregate at arm's length. A power float closes the
    // exposed pores and leaves broad changes of gloss across passes.
    s.normal=normalize(lerp(i.normal,s.normal,.78-.5*polish));
    float2 slope=(.49*(grains.rg-.5)+.27*(coarse.rg-.5))*(1.-.62*polish);
    aggregateNormal(s,slope,float3(1,0,0),float3(0,0,1));
    s.occlusion*=1.-.51*split;
    [branch] if (inside) {
        YardRoom room=roomAt(i.custom.w);
        float3 local=roomPoint(i.world,room);
        float2 at=float2(.5-.5*local.z/room.halfWidth,-local.x/room.depth);
        float4 visibility=quenchTexture1.SampleGrad(quenchSampler1,clamp(at,.003,.997),ddx(at),ddy(at));
        // The roughness channel follows the actual jobs and trolley
        // routes. Break the edges up in the same grain as the slab.
        float residue=1.-visibility.g;
        float pitting=near*(.42*grit+.14*gravel+.21*chips)+.13*pour+.075*drag;
        float smudge=saturate(residue*(1.38+1.6*pitting)-.043);
        float film=smoothstep(.21,.49,residue-pitting*saturate(4.*residue));
        float faded=smoothstep(.21,.38,.46*wash+.4*pour+.27*grit);
        s.albedo*=1.+.117*faded-float3(.51,.55,.57)*smudge-float3(.23,.27,.31)*film;
        s.roughness=clamp(s.roughness+.132-.233*smudge-.071*film+.12*pitting,.21,.9);
        chips+=.22*film;
        // The soft penumbrae of all installed fixtures, the daylight
        // apertures and the local cosine hemisphere are separate. A
        // moving patch of direct sun is already shadowed by the sun map.
        float through=roomSun(local,room)*saturate(quenchFrame.sunDir.w*quenchFrame.sunDir.y);
        float lamps=lerp(.39+.61*visibility.r,1.,through);
        float indirect=.30+.70*visibility.b;
        // A wall that blocks the direct light still returns a little fill.
        // Do not count the hemisphere twice in a contact shadow.
        s.albedo*=lamps*(.43+.57*visibility.a);
        s.occlusion*=saturate(indirect/lamps);
    } else if (edge<1.1) {
        float d=max(.0,edge);
        float mud=saturate(.49+.76*pour+.46*chips+.39*wash+.47*drag);
        float dirty=.035+.17*mud*mud+.027*gravel+.045*chips+.015*drag;
        float tide=(1.-smoothstep(.002,.032,d-dirty))*outline;
        float fan=exp2(-d*(3.92-1.42*mud))*mud;
        float lip=exp2(-d*43.);
        float dark=saturate(.27*tide+.37*fan+.41*lip);
        s.albedo*=1.-float3(.88,.96,1.)*dark;
        s.roughness=clamp(s.roughness+.064*fan-.137*tide,.38,.96);
        s.occlusion*=1.-.52*lip-.32*exp2(-d*6.28);
        chips+=.67*tide;
    }
    return relief(s,i.world,.00082*chips+.00033*gravel+.00034*cover-.0036*split);
}

// Tide, spray and the occasional wet rope leave different marks on a
// marine slab. Cool and warm patches follow the drain and fittings in
// the exported concrete. Keep their outlines uneven at walking distance.
// The hoist runs on two 1.32 m beams. Only their wearing courses have
// this finish. The 21 m colour field in each lane locates the actual
// cold joints and the partial imprints of the 16.5 inch tyres.
// The colour sheet carries the fall from each outlet and the swept walk.
// Loose chips catch light on two scales. The path has separate fired faces.
QuenchSurface yardGravel(QuenchSurface s, QuenchSurfaceInput i) {
    float2 q=i.world.xz-float2(-2310.,-2750.);
    float4 grains=yardStone(q*1.593);
    float4 grit=yardStone(float2(dot(q,float2(.481,.247)),dot(q,float2(-.247,.481))));
    float close=1.-smoothstep(.007,.071,pixelAcross(q));
    float fines=grains.b-.44, chips=grit.b-.44;
    float loose=smoothstep(.03,.25,chips+.46*fines)*close;
    float damp=1.-smoothstep(.054,.18,s.albedo.g);
    s.albedo*=1.+.32*fines+.27*chips+.105*loose;
    s.roughness=clamp(.85+.12*chips+.055*fines-.139*damp,.62,.97);
    aggregateNormal(s,.246*(grains.rg-.5)+.182*(grit.rg-.5),float3(1,0,0),float3(0,0,1));
    return relief(s,i.world,.00034*fines+.00081*chips+.00039*loose);
}

QuenchSurface yardWheelPath(QuenchSurface s, QuenchSurfaceInput i) {
    float2 q=i.world.xz-float2(-2310.,-2750.);
    float4 stone=yardStone(q*1.593);
    float4 grit=yardStone(float2(dot(q,float2(.576,.293)),dot(q,float2(-.293,.576))));
    float pores=stone.b-.44, chips=grit.b-.44;
    float patch=valueNoise(2.94*q+.24*chips)-.5;
    float fine=1.-smoothstep(.006,.061,pixelAcross(q));
    float ink=s.albedo.g/max(.02,i.color.g);
    float wear=1.-smoothstep(.076,.223,ink+.009*chips);
    float middle=abs(abs(q.y-8.)-2.895);
    float polished=wear*(1.-smoothstep(.206,.4,middle));
    float water=wear*(1.-smoothstep(.09,.17,ink+.013*patch));
    float coarse=smoothstep(.03,.31,pores+.261*chips);
    float pit=(1.-smoothstep(-.44,-.211,pores+.31*chips))*fine;
    float salt=smoothstep(.019,.065,i.color.r-i.color.b);
    float gritTone=.23*chips+.18*pores+.112*patch-.113*pit;
    s.albedo*=max(.53,1.02+gritTone+polished*.18*(coarse-.36)*fine-.069*salt);
    s.roughness=clamp(.839-.183*polished-.243*water+.073*chips+.057*patch,.38,.94);
    float flatten=1.-.4*polished-.18*water;
    aggregateNormal(s,flatten*(.167*(stone.rg-.5)+.086*(grit.rg-.5)),float3(1,0,0),float3(0,0,1));
    return relief(s,i.world,flatten*(.00022*pores+.00017*chips-.00026*pit));
}

QuenchSurface yardPontoon(QuenchSurface s, QuenchSurfaceInput i) {
    float3 q=i.world-float3(-2310.,0.,-2750.);
    float3 n=abs(i.normal);
    bool top=n.y>=max(n.x,n.z);
    float3 axis=top || n.z>=n.x ? float3(1,0,0) : float3(0,0,1);
    float3 across=top ? float3(0,0,1) : float3(0,1,0);
    float2 p=float2(dot(q,axis),dot(q,across));
    float fine=1.-smoothstep(.012,.077,pixelAcross(p));
    float4 a=yardStone(p*1.613);
    float4 b=yardStone(float2(.467*p.x-.232*p.y,.232*p.x+.467*p.y));
    float pebbles=a.b-.44, chips=b.b-.44;
    float mottle=valueNoise(.67*p)-.5;
    float curl=valueNoise(3.21*p+mottle)-.5;
    float grain=dot(s.albedo/max(.004,i.color.rgb),float3(.21,.72,.07))-.44;
    float edge=.63*curl+.74*chips+.61*pebbles+.23*grain;
    float local=top ? i.color.b-i.color.r : 0.;
    // The vertices mark where water can gather. Break the drying
    // front along capillaries. Leave an uneven tide line and islands
    // of dry cement inside a stain, even at the same distance from a drain.
    float patch=valueNoise(7.21*p+float2(2.84*curl,3.54*chips))-.5;
    float shore=.42*patch+.56*curl+.74*chips+.36*pebbles+.14*grain;
    float runoff=saturate(local*30.);
    float spread=local+runoff*(.084*shore+.045*patch);
    float blur=.0025+.011*(1.-fine);
    float damp=smoothstep(.006,.072,spread);
    float stain=smoothstep(.028-blur,.031+blur,spread);
    float dryingEdge=1.-smoothstep(.003,.009+blur,abs(spread-.032));
    // Keep chalk near ironwork. The white spots leave space between
    // each other and show the colour of the underlying pour.
    float crust=saturate(-local*33.);
    float salt=smoothstep(.036,.073,-local+crust*(.061*edge+.055*patch+.033*curl));
    float wash=1.-smoothstep(.025,.386,q.y+.108*curl+.065*chips+.14*mottle);
    float tide=1.-smoothstep(-.109,.064,q.y+.055*edge+.092*mottle);
    float wet=max(.92*wash,.41*damp+.59*stain);
    float freckle=smoothstep(.205,.416,pebbles-.19*chips)*fine;
    // A steel mould leaves fine pores on the risers. Keep the aggregate
    // exposed on the walked surface and subdued on the formed face.
    float grit=.248+.088*mottle+.037*curl+.064*grain+.029*pebbles+.032*chips+.009*freckle;
    float finish=top ? .57 : .36;
    if (!top) {
        float pour=valueNoise(p*float2(1.37,19.)+.017*curl)-.5;
        float run=valueNoise(p*float2(5.21,2.1)+float2(.54*pebbles+.14*curl,.55*chips))-.5;
        float bleed=smoothstep(.04,.44,run+.42*curl+.31*mottle+.58*pebbles+.4*chips);
        float joints=valueNoise(p*float2(.713,3.54))-.5;
        float contact=1.-smoothstep(.027,.37,q.y+.147*curl+.102*pebbles);
        grit=.269+.093*mottle+.056*curl+.062*grain+.029*pebbles+.032*pour-.011*freckle;
        grit+=.036*joints+.038*chips;
        grit*=1.-.135*bleed-.199*contact;
    }
    float3 body=i.color.rgb*float3(1.038,1.008,.946)*max(.062,grit);
    // Below the cap the piles have no drying face. Keep the concrete
    // scan, with a broken belt of shell and darker growth down the shaft.
    // Use a continuous projection around the octagon for the growth.
    if (!top && q.y < .28) {
        float2 wall=float2(q.x+.73*q.z,q.y);
        float4 pores=yardStone(wall*2.83);
        float bio=valueNoise(wall*float2(6.7,3.8)+.39*curl)-.5;
        float speck=pores.b-.44;
        float mark=q.y+.075*bio+.042*edge+.031*speck;
        float dampFace=1.-smoothstep(.028,.275,mark);
        float water=1.-smoothstep(-.32,.08,mark);
        float crustBand=1.-smoothstep(.06,.68,abs(mark+.17+.28*bio));
        float colonies=smoothstep(.02,.31,.71*patch+bio+.43*chips+.48*speck);
        float shell=smoothstep(.11,.34,speck+.39*pebbles+.14*patch)*fine;
        float film=saturate(.23+.94*bio+.66*curl+.74*speck+.47*chips);
        float3 concrete=max(.025,s.albedo)*float3(1.35,1.32,1.26);
        float3 cast=lerp(body,concrete,.70);
        cast*=saturate(.85+.28*grain+.39*pebbles+.28*mottle);
        float3 patina=lerp(float3(.060,.071,.032),float3(.136,.082,.043),colonies);
        cast=lerp(cast,patina*(.84+.63*speck+.44*patch),film*(.29+.54*water));
        float scale=colonies*(.13+.59*crustBand+.18*water);
        cast=lerp(cast,float3(.31,.28,.21),scale*(.15+.85*shell));
        s.albedo=lerp(body,cast,dampFace);
        s.roughness=clamp(.79-.21*dampFace+.18*film+.14*shell,.46,.94);
        aggregateNormal(s,dampFace*(.36*(a.rg-.5)+.22*(b.rg-.5)+.31*scale*(pores.rg-.5)),axis,across);
        return relief(s,i.world,dampFace*fine*(.00068*pebbles+.00061*chips+.0024*shell*scale));
    }
    float bloom=saturate(salt*(.45+.49*edge+.17*mottle+.29*grain+.41*patch));
    // Pale, feathered salt dries beyond the darker outline of a shoe.
    // Avoid a uniform white peppering in the shadow of the hardware.
    float rust=top ? smoothstep(.024,.068,-local) : 0.;
    body*=1.-rust*float3(.136,.214,.279);
    body=lerp(body,float3(.355,.321,.274),.57*bloom);
    float3 dank=lerp(float3(.663,.638,.592),float3(.413,.454,.287),tide);
    s.albedo=max(0.,body*lerp(1.,dank,wet)*(1.-.103*dryingEdge));
    s.roughness=clamp(.827+.071*mottle+.081*chips+.05*pebbles-.202*wet+.079*tide,.38,.96);
    s.normal=normalize(lerp(i.normal,s.normal,(.317-.127*wet)*finish));
    aggregateNormal(s,finish*(.157*(a.rg-.5)+.113*(b.rg-.5))*(1.-.41*wet),axis,across);
    return relief(s,i.world,finish*(.00019*pebbles+.00023*chips+.00017*bloom));
}

// The grooves and their softened arrises belong to the Saltwind casting.
// Use the lane in metres for water that tyres bring back up the slope.
// Only the long stains survive the last two levels where the channels
// fall below a pixel. Do not draw another set of slots over the mesh.
QuenchSurface yardLaunching(QuenchSurface s, QuenchSurfaceInput i) {
    float3 q=yardRelative(i.world);
    float2 p=float2(-q.z-20.,q.x);
    float footprint=max(.0006,length(fwidth(p)));
    float fade=1.-smoothstep(.012,.148,footprint);
    float2 washed=p*float2(.58,.41);
    float a=valueNoise(washed)-.5;
    float b=valueNoise(2.84*p+a*.921)-.5;
    float4 rock=yardStone(.652*p+.163*a);
    float sediment=rock.b-.44;
    float grit=dot(s.albedo/max(.004,i.color.rgb),float3(.21,.72,.07))-.44;
    float scatter=.082*grit+.107*b+.181*sediment;
    float exposure=smoothstep(-.12,.37,q.y+scatter);
    float water=1.-smoothstep(.184,.96,q.y+.12*a+.17*b+.08*grit);
    float rim=1.-smoothstep(.04,.44,abs(q.y-.133+scatter+.094*a));
    float face=smoothstep(.42,.91,i.normal.y);
    // Each trailer can pull slightly off centre as the water shallows.
    float lane=abs(p.x)-2.1;
    float left=p.x<0.?-1.:1.;
    float drift=.093*sin(p.y*.54+left*2.1)+.057*sin(.175*p.y-1.6*left);
    float track=abs(abs(lane-drift)-.91+.036*b+.042*sediment);
    float polish=1.-smoothstep(.074,.41,track);
    float contact=1.-smoothstep(.016,.118+.13*footprint,track);
    float tyre=(.161*polish+.174*contact)*(.91+.451*a+.38*b)*smoothstep(-2.,.96,q.y);
    // The tongue holds water after each launch. A wheel wandering to
    // either side leaves the dry central crown and a broken parallel trail.
    float rut=valueNoise(p*float2(7.87,1.56)+float2(2.6*drift,.11*b))-.5;
    float hollow=1.-smoothstep(.049,.46,abs(lane+.189*left-.084*drift)+.16*scatter);
    float path=smoothstep(.023,.367,.73*rut+.49*b+.27*sediment+.41*a+.14*contact);
    float boot=saturate(.49*hollow+.74*polish+.164*contact);
    float wheelWater=abs(lane-.684*drift)+.24*a+.27*b+.43*sediment;
    float returnFlow=(1.-smoothstep(.61,1.64,wheelWater))*(1.-smoothstep(.61,1.78,q.y+.44*a+.272*b));
    float rinse=saturate(water+.36*returnFlow+.2*polish*returnFlow+.34*path*boot);
    float channel=1.-smoothstep(.03,.46,abs(abs(lane)-2.1)+scatter);
    float3 dry=i.color.rgb*(.274+.105*a+.081*b+.087*grit+.072*sediment);
    dry*=1.-.317*path*boot;
    dry=lerp(dry,dry*float3(.733,.708,.642),
             smoothstep(.11,.35,.216*boot+.21*path+.121*b+.18*sediment+.28*a));
    dry*=float3(1.026,1.011,.976)*(1.-tyre-.187*channel);
    float3 film=lerp(float3(.571,.645,.47),float3(.618,.611,.588),exposure);
    dry*=lerp(1.,film,rinse);
    dry*=lerp(1.,float3(.57,.631,.517),rim*(.7+.36*b));
    // The thin line where pours meet ends at a saw-cut, not at every
    // trough. Keep the aggregate in the cleaned strip beside the seam.
    float split=abs(frac(.25*(p.y+.024*scatter)+.5)-.5)*4.;
    float construction=(1.-smoothstep(.003,.011+footprint,split))*min(1.,.016/footprint);
    float scuff=(1.-smoothstep(.026,.12,split+.081*b+.124*sediment))*fade;
    s.albedo=max(0.,dry*(1.-.44*construction-.112*scuff)*lerp(.72,1.,face));
    s.normal=normalize(lerp(i.normal,s.normal,.31));
    aggregateNormal(s,(rock.rg-.5)*.064*(1.-smoothstep(.012,.148,pixelAcross(p))),float3(0,0,-1),float3(1,0,0));
    s.roughness=clamp(.809-.273*rinse-.079*polish+.12*sediment+.056*a,.38,.926);
    return s;
}

// Long-grained rub timber is dressed where a hull might touch it.
// On the top edge the bleached band is wider than on the damp heel.
QuenchSurface yardRubTimber(QuenchSurface s, QuenchSurfaceInput i) {
    float2 grain=i.uv;
    float dye=valueNoise(grain*float2(12.,2.52));
    float top=smoothstep(.04,.89,i.normal.y);
    float damp=1.-smoothstep(.04,.81,i.world.y+.179*dye);
    float3 base=i.color.rgb*float3(.233,.22,.19)*(.842+.288*dye);
    float3 hue=lerp(base,s.albedo,.52);
    float bright=saturate(dot(hue,float3(.21,.72,.07))*1.59);
    s.albedo=lerp(hue,float3(.265,.213,.16),.094*top+.084*bright)*(1.-.55*damp);
    s.roughness=clamp(.73+.073*dye-.186*damp-.064*top,.46,.86);
    s.normal=normalize(lerp(i.normal,s.normal,.72));
    return s;
}

// A powder-coated lantern in the splash zone has salt at the lower
// joints and rain stains from the retaining bolts, not speckles over
// every face. The mounting and inspection cover have their own metals.
QuenchSurface yardRampLantern(QuenchSurface s,QuenchSurfaceInput i) {
    float3 q=yardRelative(i.world);
    float h=q.y-1.65;
    float along=q.z-.78*q.x;
    float2 drip=float2(along,h);
    float slow=valueNoise(drip*4.76);
    float run=valueNoise(drip*float2(49.,4.7)+.251*slow);
    float3 scan=s.albedo/max(.001,i.color.rgb);
    float mottling=saturate(dot(scan,float3(.205,.711,.084)));
    float floorMark=1.-smoothstep(.065,.236,h+.069*run+.042*slow);
    float cap=smoothstep(1.096,1.154,h);
    float ledge=max(i.normal.y,0.);
    float edge=max(1.-smoothstep(.002,.016,abs(h-1.129)),
                   1.-smoothstep(.002,.015,abs(h-.125)));
    float oxidized=(.045+.135*floorMark+.102*cap+.127*ledge)*(.29+.27*run+.89*mottling);
    float scratch=smoothstep(.14,.86,edge)*smoothstep(.446,.633,.52*mottling+.29*run+.28*slow);
    float corners=(1.-max(abs(i.normal.x),abs(i.normal.z)))*saturate(1.-abs(i.normal.y));
    float capDust=valueNoise(q.xz*32.)-.5;
    float deposit=smoothstep(.072,.32,.24*floorMark+.17*step(.6,ledge)+.23*corners
                                      +.33*(slow-.5)+.31*(run-.5)+.24*capDust);
    float rain=smoothstep(.414,.781,run+.254*slow+.14*capDust);
    float seam=max(1.-smoothstep(.0,.072,abs(h-.84)),1.-smoothstep(.001,.061,abs(h-.1)));
    float streak=saturate((1.-ledge)*seam*rain);
    float3 paint=i.color.rgb*(.703+.252*run+.346*slow+.254*mottling);
    s.albedo=lerp(paint,float3(.187,.187,.178),oxidized+.28*scratch);
    s.albedo*=1.-.26*streak;
    s.albedo=lerp(s.albedo,float3(.213,.184,.146),deposit*(.34*floorMark+.118*cap+.26*corners));
    s.metallic=lerp(.105,.57,scratch);
    s.roughness=saturate(.431+.219*oxidized+.16*slow+.132*floorMark+.164*deposit);
    return s;
}

QuenchSurface yardEdgePaint(QuenchSurface s, QuenchSurfaceInput i) {
    float3 q=yardRelative(i.world);
    // The albedo sheet contains all four runs of the roller. Its neutral
    // concrete and ochre film filter together, even across a drain slot.
    float3 swatch=s.albedo/max(.004,i.color.rgb);
    float film=saturate((swatch.r-swatch.b)*1.24);
    s.albedo=(.431+.25*(swatch.b-.2))*i.color.rgb;
    s=yardPontoon(s,i);
    float tide=1.-smoothstep(.04,.71,q.y);
    float salt=valueNoise(q.xz*float2(2.77,14.4))-.5;
    float clean=1.-.27*tide+.13*salt;
    // Transfer only the pigment difference, retaining the same relief
    // inside the lifted paint, at its edge and on the bare cement.
    float3 colour=swatch*float3(.952,.91,.856)*(.951+.084*salt);
    s.albedo=lerp(s.albedo,colour*clean*saturate(i.color.g*1.41),saturate(1.03*film));
    s.roughness=lerp(s.roughness,.665-.186*tide+.11*salt,film);
    return s;
}
