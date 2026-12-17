"""Generate the Cruiser floatplane in a fresh Blender background session.
blender -b -t 8 --factory-startup --python-exit-code 1 -P tools/assets/floatplane.py -- [view ...]
Views: Lagoon, Profile, Overhead, Stern, Port, Number, Harbour, Interior, Panel,
Floats, Cockpit, Elevation, Front, PortLight, StarboardLight, AftLight, BeaconDetail, LandingDetail.
Pass 'final' for production samples.
"""
import bpy, bmesh, sys, subprocess, shutil
from pathlib import Path
from math import sin, cos, radians, pi, sqrt, atan2
from mathutils import Vector as V, Matrix
assert bpy.app.background, 'Run in a separate background process'
bpy.ops.wm.read_factory_settings(use_empty=True)
root=Path(__file__).resolve().parents[2]
src=root/'assets_src/aircraft'
out=root/'build/floatplane'
for d in (src,out): d.mkdir(parents=True,exist_ok=True)
args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
sc=bpy.context.scene
sc.unit_settings.system='METRIC'
bpy.context.preferences.filepaths.save_version=0
def mat(name,hexcol,metal=0.,rough=.32,a=1.,light=0.):
    m=bpy.data.materials.new(name)
    c=tuple((v/255.)**2.2 for v in bytes.fromhex(hexcol))+(a,)
    m.diffuse_color=c
    m.use_nodes=True
    shader=m.node_tree.nodes.get('Principled BSDF')
    for k,v in [('Base Color',c),('Metallic',metal),('Roughness',rough),('Alpha',a)]:
        shader.inputs[k].default_value=v
    if a<1:
        m.surface_render_method='DITHERED'
        shader.inputs['Coat Weight'].default_value=.65
    if light:
        shader.inputs['Emission Color'].default_value=c
        shader.inputs['Emission Strength'].default_value=light
    return m
# Rasterize the editable artwork if librsvg is available. The packed PNG
# also lets Blender recreate the aircraft without a separate SVG tool.
atlas=src/'Cay172-Livery.png'
rsvg=shutil.which('rsvg-convert')
if rsvg:
    subprocess.run([rsvg,'-o',str(atlas),str(root/'art/Cay172-Livery.svg')],check=True)
paint=mat('00 | Cay 172 livery','FFFFFF',.27,.237)
nt=paint.node_tree
image=nt.nodes.new('ShaderNodeTexImage')
image.location=(-430,300)
image.image=bpy.data.images.load(str(atlas))
image.image.pack()
image.image.filepath='//../assets_src/aircraft/Cay172-Livery.png'
nt.links.new(image.outputs['Color'],nt.nodes.get('Principled BSDF').inputs['Base Color'])
white=mat('01 | Porcelain pearl','F6F5ED',.27,.237)
gold=mat('02 | Champagne','CAA77D',.54,.34)
blue=mat('03 | Deep petrol','07434B',.28,.25)
metal=mat('04 | Stainless steel','A6B1B6',.81,.22)
dark=mat('05 | Graphite','19242A',.14,.42)
black=mat('06 | Rubber','0E161B',0,.62)
glass=mat('07 | Sea glass','173940',.32,.095,.56)
seat=mat('08 | Cognac leather','B87F57',0,.52)
ivory=mat('15 | Parchment','DFCAAA',0,.54)
walnut=mat('16 | Espresso welt','532F22',0,.48)
pad=mat('09 | Slate','455761',.16,.65)
seam=mat('10 | Flush joints','758285',.45,.41)
port=mat('11 | Port','FF0E03',.09,.135,1,3.8)
green=mat('12 | Starboard','00EF64',.09,.135,1,3.4)
lamp=mat('13 | Landing','FFEAC5',.12,.14,1,8.)
red=mat('17 | Beacon','FF0B01',.08,.14,1,3.7)
strobe=mat('18 | Strobe','DBF1FF',.08,.13,1,9.)
clear=mat('19 | Tail position','FFFAEC',.08,.13,1,3.)
emerald=mat('20 | Emerald lens','009D43',.18,.11,1,.38)
ruby=mat('21 | Ruby lens','BA0605',.18,.11,1,.46)
def collection(name,parent=None):
    c=bpy.data.collections.new(name)
    (parent or sc.collection).children.link(c)
    return c
plane=collection('CAY 172  /  Floatplane')
body=collection('01  •  Airframe',plane)
wings=collection('02  •  Mainplanes',plane)
tail=collection('03  •  Empennage',plane)
cabin=collection('04  •  Cabin',plane)
gear=collection('05  •  Twin floats',plane)
trim=collection('06  •  Livery and hardware',plane)
prop=collection('07  •  Propeller',plane)
lights=collection('08  •  Exterior lights',plane)
studio=collection('PREVIEW  /  excluded from GLB')
batches={}
pivots={}
def add(c,n,m,verts,faces,smooth=False):
    vs,fs,ms,idx,sm=batches.setdefault((c,n),([],[],[],[],[]))
    if m not in ms: ms.append(m)
    base=len(vs)
    vs.extend(tuple(v) for v in verts)
    for f in faces:
        fs.append(tuple(i+base for i in f))
        idx.append(ms.index(m))
        sm.append(smooth)
def grid(c,n,m,rows,wrap=False,caps=False,smooth=True):
    rows=[list(r) for r in rows]
    W=len(rows[0]); end=W*(len(rows)-1)
    faces=[]
    for j in range(0,end,W):
        for i in range(W if wrap else W-1):
            a=j+i; b=j+(i+1)%W
            faces.append((a,b,b+W,a+W))
    if caps: faces.extend([tuple(reversed(range(W))),tuple(range(end,end+W))])
    add(c,n,m,[v for r in rows for v in r],faces,smooth)
def angles(k):
    return [2*pi*i/k for i in range(k)]
X,Y,Z=V((1,0,0)),V((0,1,0)),V((0,0,1))
def rod(c,n,m,a,b,r,t=None,k=8,oval=1):
    a=V(a); b=V(b); d=(b-a).normalized()
    u=d.cross(Y if abs(d.y)<.96 else X).normalized()
    v=d.cross(u)
    grid(c,n,m,[[p+R*(u*cos(g)+oval*v*sin(g)) for g in angles(k)] for p,R in [(a,r),(b,t or r)]],True,True)
def wire(c,n,m,pts,r=.003,k=5,loop=False):
    pts=list(map(V,pts))
    if loop: pts.append(pts[0])
    rows=[]; u=None
    for i,p in enumerate(pts):
        d=(pts[min(i+1,len(pts)-1)]-pts[max(i-1,0)]).normalized()
        if u is None: u=d.orthogonal()
        v=d.cross(u).normalized(); u=v.cross(d)
        rows.append([p+r*(u*cos(g)+v*sin(g)) for g in angles(k)])
    grid(c,n,m,rows,True)
def ball(c,n,m,p,s,k=10,j=6):
    grid(c,n,m,[[(p[0]+s[0]*cos(a)*cos(g),p[1]+s[1]*cos(a)*sin(g),p[2]+s[2]*sin(a)) for g in angles(k)]
            for a in [-1.56+3.12*i/j for i in range(j+1)]],True,True)
def box(c,n,m,p,s,b=0):
    bm=bmesh.new()
    bmesh.ops.create_cube(bm,size=1)
    for v in bm.verts: v.co=V([v.co[i]*s[i]+p[i] for i in range(3)])
    if b: bmesh.ops.bevel(bm,geom=list(bm.edges)+list(bm.verts),offset=min(b,min(s)*.47),segments=3 if b>.017 else 1,profile=.5,affect='EDGES')
    bm.verts.index_update()
    add(c,n,m,[v.co for v in bm.verts],[[v.index for v in f.verts] for f in bm.faces])
    bm.free()
def interp(table,val):
    for a,b in zip(table,table[1:]):
        if val<=b[0]:
            f=max(0.,(val-a[0])/(b[0]-a[0]))
            return [x+(y-x)*f for x,y in zip(a[1:],b[1:])]
    return table[-1][1:]
def rounded(poly,t=.13):
    res=[]
    for i,v in enumerate(poly):
        a,b,d=V(poly[i-1]),V(v),V(poly[(i+1)%len(poly)])
        for u in (0,.25,.5,.75,1):
            res.append(b+t*((a-b)*(1-u)**2+(d-b)*u*u))
    return res
def between(a,b,num):
    return [a+(b-a)*i/num for i in range(num+1)]
# Station, keel, max half breadth, sill, crown. The glass shares the loft boundary.
stations=[
 (-2.25,1.469,.306,1.68,1.841),(-2.222,1.418,.36,1.68,1.871),
 (-2.16,1.343,.436,1.68,1.912),(-2.05,1.24,.473,1.68,1.943),
 (-1.88,1.111,.498,1.68,1.964),(-1.63,.994,.52,1.68,1.98),
 (-1.42,.952,.531,1.68,1.987),(-1.277,.93,.542,1.68,1.99),
 (-1.17,.92,.549,1.68,2.079),(-1.03,.909,.559,1.68,2.19),
 (-.85,.898,.57,1.68,2.32),(-.68,.892,.575,1.68,2.39),
 (-.42,.886,.58,1.68,2.405),(.02,.886,.584,1.68,2.41),
 (.32,.897,.578,1.68,2.407),(.62,.916,.563,1.68,2.4),
 (.91,.935,.54,1.68,2.355),(1.095,.95,.524,1.68,2.243),
 (1.3,.974,.504,1.68,2.105),(1.49,.995,.482,1.68,1.987),
 (1.62,1.01,.466,1.67,1.946),(1.85,1.032,.441,1.66,1.915),
 (2.31,1.089,.394,1.64,1.883),(2.86,1.157,.339,1.625,1.845),
 (3.45,1.228,.277,1.61,1.81),(3.98,1.289,.224,1.6,1.781),
 (4.45,1.346,.175,1.59,1.75),(4.92,1.394,.127,1.575,1.72),
 (5.14,1.436,.099,1.57,1.685),(5.24,1.488,.066,1.57,1.646),(5.295,1.553,.018,1.57,1.591)]
def ring(y):
    l,w,h,r=interp(stations,y)
    f=interp([(-2.25,.04),(-1.277,.18),(-.68,1),(.91,1),(1.49,.15),(2.31,0)],y)[0]
    pts=[(0,l),(.34,l+.011*(h-l)),(.61,l+.055*(h-l)),(.805,l+.14*(h-l)),
         (.92,l+.254*(h-l)),(.977,l+.405*(h-l)),(.996,l+.635*(h-l)),(1,h)]
    for i in range(1,10):
        a=pi*.5*i/9
        pts.append(((1-f)*cos(a)**.74+f*(1-.106*i/9-.894*(i/9)**20),
                    h+(r-h)*((1-f)*sin(a)**.80+f*(i/9*.88+.12*sin(a)))))
    # Flat cabin sides turn in towards the wing root.
    if f>.01:
        for i,(u,v) in enumerate([(.918,.805),(.898,.898),(.811,.965),(.548,.993),(0,1)]):
            old=pts[12+i]
            pts[12+i]=(old[0]*(1-f)+f*u,old[1]*(1-f)+f*(h+(r-h)*v))
    pts[-1]=(0,r)
    return [(w*x,y,z) for x,z in pts]
def skin(s,y,z,d=0):
    sec=ring(y)
    return (s*(interp([(k,i) for i,j,k in sec],z)[0]+d),y,z)
ys=[r[0] for r in stations]
for s,side in [(-1,'R'),(1,'L')]:
    rows=[[(s*x,y,z) for x,_,z in ring(y)] for y in ys]
    grid(body,'Pressure shell',white,[r[:8] for r in rows])
    for a,b,start in [(0,7,7),(11,16,12),(19,len(ys)-1,7)]:
        grid(body,'Pressure shell',white,[r[start:] for r in rows[a:b+1]])
    for indices,belt,name in [([7,8,9,10,11],[13,10,8,7.3,7],'Windscreen'),
                              ([19,18,17,16],[13,10,8,7],'Rear screen')]:
        lower=[]; upper=[]
        for i,k in zip(indices,belt):
            def at(q):
                j=min(15,int(q))
                return V(rows[i][j]).lerp(V(rows[i][j+1]),q-j)
            lower.append([at(q) for q in between(7,k,6)])
            upper.append([at(q) for q in between(k,16,10)])
        grid(body,'Pressure shell',white,lower)
        grid(body,name,glass,upper)
        wire(body,'Screen seals',black,[row[0] for row in upper],.011)
        wire(body,'Painted sills',white,[row[0]+V((s*.005,0,-.013)) for row in upper],.013)
        for seg in (upper[0],upper[-1]):
            wire(body,'Screen seals',black,seg,.012)
            wire(body,'Painted pillars',white,[(x*1.013,y,z+.006) for x,y,z in seg],.018)
    # Constrain the door and rear quarter to the same sections as the roof.
    for a,b,pane,radius in [(-.68,.32,[(-.609,1.751),(.249,1.751),(.249,2.159),(-.535,2.197)],.058),
                            (.32,.91,[(.38,1.751),(.859,1.751),(.85,1.936),(.703,2.128),(.38,2.15)],.058)]:
        def bend(i):
            v=V(pane[i]); p=V(pane[i-1]); q=V(pane[(i+1)%len(pane)])
            return [v+radius*((p-v).normalized()*(1-u)**2+(q-v).normalized()*u*u) for u in between(0,1,6)]
        rim=[]; outer=[]
        border=[(a,1.68),(b,1.68),(b,ring(b)[12][2]),(a,ring(a)[12][2])]
        if len(pane)==5: border.insert(3,(.705,ring(.705)[12][2]))
        for i,v in enumerate(border):
            corner=bend(i)
            rim.extend(corner)
            outer.extend([V(v)]*len(corner))
            end=bend((i+1)%len(pane))[0]
            for f in between(0,1,7)[1:-1]:
                rim.append(corner[-1].lerp(end,f))
                outer.append(V(v).lerp(V(border[(i+1)%len(border)]),f))
        def surf(p,d=0): return [skin(s,y,z,d) for y,z in p]
        for j in range(len(rim)):
            nxt=(j+1)%len(rim)
            pts=[outer[j],rim[j],rim[nxt]]
            if outer[j]!=outer[nxt]: pts.append(outer[nxt])
            add(body,'Pressure shell',white,surf(pts),[tuple(range(len(pts)))],True)
        cen=sum(rim,V((0,0)))/len(rim)
        add(body,'Door windows '+side,glass,surf(rim,-.009)+surf([cen],-.001),[(i,(i+1)%len(rim),len(rim)) for i in range(len(rim))],True)
        grid(body,'Window reveals',ivory,[surf(rim),surf(rim,-.031)],True)
        wire(body,'Window gaskets',black,surf(rim,-.006),.0085,7,True)
        wire(body,'Interior gaskets',walnut,surf(rim,-.029),.008,6,True)
        wire(body,'Window surrounds',white,surf(rim,.002),.006,6,True)
    door=rounded([(-.709,1.091),(.303,1.091),(.303,2.209),(-.606,2.236)],.095)
    def panel(path):
        pts=[]
        for a,b in zip(path,path[1:]+path[:1]):
            for f in between(0,1,1+int((a-b).length/.048))[:-1]:
                y,z=a.lerp(b,f)
                pts.append(skin(s,y,z,.004))
        return pts
    wire(trim,'Door joints',seam,panel(door),.0032,5,True)
    for y,z in [(.206,1.649),(1.337,1.38)]:
        x=skin(s,y,z)[0]
        box(trim,'Recesses',dark,(x,y,z),(.019,.104,.049),.007)
        box(trim,'Latch handles',metal,(x+s*.015,y-.015,z),(.022,.115,.019),.008)
    for z in [1.207,1.619]:
        rod(trim,'Door hinges',metal,skin(s,-.68,z,.007),skin(s,-.68,z+.064,.007),.011)
    hatch=rounded([(.956,1.123),(1.501,1.16),(1.501,1.469),(.956,1.456)],.099)
    wire(trim,'Luggage hatch',seam,panel(hatch),.003,5,True)
    for i in (2,7,20,23,26):
        wire(trim,'Skin joints',seam,rows[i][:8 if i==7 else 17],.0018)
    for i in [2,7]:
        for x,y,z in rows[i][2:15:2]:
            ball(trim,'Cowl screws',metal,(x*1.002,y+.016,z),(.006,)*3,6,3)
for y in (ys[0],ys[-1]):
    sec=ring(y)
    pts=sec+[(-x,y,z) for x,_,z in sec[1:-1][::-1]]
    add(body,'Pressure shell',white,pts,[tuple(range(len(pts)))])
# Split control surfaces with hinge origins. The thickest section is near 30% chord.
main=[(.424,-.817,1.687,2.328,.115),(.55,-.84,1.72,2.334,.122),
      (.69,-.841,1.721,2.338,.125),(2.19,-.826,1.705,2.373,.125),
      (3.,-.716,1.586,2.395,.12),(4.33,-.527,1.384,2.431,.115),
      (5.16,-.414,1.249,2.451,.114),(5.27,-.37,1.18,2.448,.097),
      (5.36,-.28,1.01,2.43,.063),(5.41,-.137,.695,2.414,.027)]
stab=[(0,3.825,1.325,1.544,.10),(.25,3.855,1.293,1.544,.10),
      (1.63,4.14,.91,1.56,.096),(1.72,4.182,.845,1.56,.09),
      (1.785,4.244,.712,1.552,.061),(1.81,4.328,.496,1.55,.026)]
fin=[(1.59,2.927,2.30,0,.088),(1.751,3.025,2.235,0,.082),(1.82,3.61,1.666,0,.096),
     (1.88,3.855,1.44,0,.102),(1.99,4.026,1.292,0,.103),
     (2.18,4.197,1.152,0,.102),(2.93,4.745,.742,0,.099),
     (3.071,4.855,.653,0,.099),(3.114,4.947,.564,0,.074),(3.132,5.044,.455,0,.031)]
def foil(tab,s,r,t,f,offset=0):
    le,ch,z,th=interp(tab,r)
    dz=5*th*(.2969*sqrt(t)-.126*t-.3516*t*t+.2843*t**3-.1015*t**4)
    h=(dz*ch+offset+.0016)*f
    if tab==fin: return V((h,le+t*ch,r))
    return V((s*r,le+t*ch,z+h+(ch*(.057*t*(1-t)-.034*t) if tab==main else 0)))
def foilpart(c,n,m,tab,s,rs,ts):
    grid(c,n,m,[[foil(tab,s,r,t,f) for f,T in [(1,ts),(-1,ts[::-1])] for t in T] for r in rs],True,True)
def split(tab,s,name,a,b,h,num):
    c=wings if tab==main else tail
    rs=sorted(set([a,b]+[r[0] for r in tab if a<r[0]<b]))
    foilpart(c,name,white,tab,s,rs,[h+.003,h+.035,(1+h)/2,.984,1])
    pivots[name]=foil(tab,s,a,h,0)
    for f in (1,-1):
        wire(c,name,seam,[foil(tab,s,r,h,f) for r in rs],.0032,5)
    for r in between(a+.037,b-.037,num):
        p,q=foil(tab,s,r,h+.042,1),foil(tab,s,r,.982,1)
        rod(c,name,white,p,q,.007,.0045,5)
        if tab==main: rod(c,name,white,foil(tab,s,r,h+.042,-1),foil(tab,s,r,.982,-1),.006,.004,5)
    for r in between(a+.09,b-.09,3):
        p=foil(tab,s,r,h,-1)
        ball(c,name,metal,p,(.017,.043,.015),8,4)
# Each fixture is a single loft. Adjacent steps share a ring, so neither the
# metal lip nor the active lens needs a transparent overlapping surface.
def optic(name,origin,axis,u,v,profile,count=20,power=1):
    def curve(x):
        return (1 if x>=0 else -1)*abs(x)**power
    def ring(d,w,h):
        return [origin+axis*d+u*(w*curve(cos(a)))+v*(h*curve(sin(a))) for a in angles(count)]
    rows=[ring(*section[:3]) for section in profile]
    for i,(_,_,_,finish) in enumerate(profile[1:]):
        grid(lights,name,finish,rows[i:i+2],True)
    add(lights,name,profile[0][3],rows[0],[tuple(reversed(range(count)))])
    add(lights,name,profile[-1][3],rows[-1],[tuple(range(count))])

def tip_lights(s,side):
    # The tangent runs aft along the swept nose of the wingtip. Roll the
    # fixture with the droop of the cap and bury its shoe in the airfoil.
    normal=V((s*.85,-.526,0)).normalized()
    along=V((s*.526,.85,-.16)).normalized()
    up=normal.cross(along)*s
    p=foil(main,s,5.36,0,0)-along*.022
    optic('Wingtip fairing '+side,p,normal,along,up,[
        (-.077,.085,.014,blue),(-.045,.115,.033,blue),(-.012,.108,.038,blue),
        (.002,.098,.036,blue),(.005,.096,.035,metal),(.006,.091,.032,dark)],24,.84)
    lens=port if s>0 else green
    rim=ruby if s>0 else emerald
    optic('Position '+side,p,normal,along,up,[
        (.004,.068,.029,black),(.008,.068,.029,black),(.011,.066,.027,metal),
        (.012,.063,.025,metal),(.021,.059,.024,rim),
        (.031,.049,.020,rim),(.037,.037,.015,lens),(.043,.017,.007,lens)])
    for end in (-1,1):
        bolt=p+along*(end*.080)
        rod(lights,'Wingtip fairing '+side,metal,bolt+normal*.005,bolt+normal*.008,.0038,.003,k=8)
    # Outboard domes clear the full span so a flash is visible from aft.
    q=foil(main,s,5.41,.148,0)
    optic('Strobe '+side,q,X*s,Y,Z,[
        (-.064,.065,.016,blue),(-.035,.090,.027,blue),(-.009,.070,.031,blue),
        (.003,.048,.029,blue),(.006,.040,.028,black),(.011,.038,.027,metal),
        (.012,.034,.024,seam),(.024,.031,.023,strobe),(.033,.023,.017,strobe),
        (.037,.012,.009,strobe)],16)

def approach_lights():
    # Paired sealed beams share a recessed, swept mounting plate.
    u=(foil(main,1,4.24,0,0)-foil(main,1,4.,0,0)).normalized()
    n=u.cross(Z).normalized()
    up=n.cross(u)
    p=foil(main,1,4.124,0,0)
    optic('Approach fairing',p,n,u,up,[
        (-.074,.146,.039,white),(-.035,.156,.059,white),(-.005,.148,.060,white),
        (.002,.142,.058,metal),(.004,.139,.054,dark)],32,.58)
    for i,name in [(-1,'Landing'),(1,'Taxi')]:
        optic(name,p+u*(i*.060),n,u,up,[
            (.002,.046,.046,black),(.008,.046,.046,black),(.012,.044,.044,metal),
            (.013,.040,.040,metal),(.010,.037,.037,dark),(.006,.031,.031,metal),
            (.009,.027,.027,ivory),(.013,.024,.024,lamp),(.016,.014,.014,lamp)],24)
        bolt=p+u*(i*.122)
        rod(lights,'Approach fairing',metal,bolt+n*.003,bolt+n*.006,.004,.003,k=8)

def fin_lights():
    optic('Beacon pedestal',V((0,5.136,3.132)),Z,X,Y,[
        (-.026,.018,.076,white),(-.010,.041,.102,white),(.005,.046,.088,white),
        (.012,.043,.058,white),(.014,.042,.049,black),(.021,.040,.045,metal)])
    optic('Beacon',V((0,5.136,3.152)),Z,X,Y,[
        (0,.037,.042,dark),(.005,.037,.042,dark),(.008,.036,.041,ruby),
        (.016,.036,.041,ruby),(.018,.034,.039,ruby),(.021,.036,.041,red),
        (.031,.035,.040,red),(.033,.033,.038,ruby),(.036,.035,.040,ruby),
        (.044,.031,.036,ruby),(.049,.021,.026,ruby)])
    optic('Tail position',V((0,5.49,3.137)),Y,X,Z,[
        (-.135,.006,.007,white),(-.115,.010,.011,white),(-.056,.022,.023,white),(.004,.024,.026,white),
        (.011,.022,.023,metal),(.012,.019,.020,dark),(.020,.017,.018,clear),
        (.026,.011,.012,clear)],16)

front=[0,.004,.015,.039,.08,.14,.23,.32,.45,.58]
for s,side in [(-1,'R'),(1,'L')]:
    for c,tab,b,h,n in [(wings,main,5.16,.727,'Wing '),(tail,stab,1.63,.628,'Stabilizer ')]:
        rr=[v[0] for v in tab if v[0]<=b]
        foilpart(c,n+side,white,tab,s,rr,front+[h-.002])
        foilpart(c,n+'tip '+side,blue if tab==main else white,tab,s,[r[0] for r in tab if r[0]>=b],front+[h,.87,1])
        for r in rr[1:]:
            wire(c,n+'skin joints',seam,[foil(tab,s,r,t,1) for t in front+[h-.002]],.0019)
    split(main,s,'Inboard flap '+side,.49,2.995,.727,32)
    split(main,s,'Aileron '+side,3.003,5.158,.727,28)
    split(stab,s,'Elevator '+side,.128,1.626,.628,18)
    a=V((s*.518,-.784,1.132)); b=foil(main,s,2.81,.264,-1)
    rod(wings,'Lift struts',white,a,b,.032,.029,12,2.55)
    for p in (a,b): ball(wings,'Strut fairings',white,p,(.091,.139,.064),12)
    tip_lights(s,side)
    p=foil(main,s,.992,.357,1)
    rod(wings,'Fuel caps',metal,p,p+Z*.012,.061,k=18)
    box(wings,'Fuel caps',blue,p+Z*.017,(.078,.019,.01),.003)
    p=foil(main,s,.708,.653,1)
    ball(wings,'Comms aerials',white,p,(.033,.085,.044))
    rod(wings,'Comms aerials',white,p,p+V((0,.241,.318)),.009,.004)
    for r in (1.42,2.19,3.22,4.33):
        for t in (.175,.31,.52,.685):
            ball(wings,'Wing fasteners',metal,foil(main,s,r,t,1),(.005,.005,.003),6,3)
    if s>0:
        p=foil(main,s,3.27,.14,-1)
        wire(wings,'Pitot',metal,[p,p-Z*.126,p-Z*.126-Y*.13],.011,8)
        approach_lights()
foilpart(tail,'Swept fin',white,fin,1,[r[0] for r in fin],front+[.681])
split(fin,1,'Rudder',1.604,3.104,.684,10)
foilpart(tail,'Fin cap',white,fin,1,[3.104,3.114,3.132],[.681,.82,1])
fin_lights()
rod(tail,'HF antenna',dark,(0,1.637,1.929),(0,4.971,3.116),.0025,k=5)
rod(tail,'HF aerial base',white,(0,1.637,1.929),(0,1.74,2.1),.015,.007)
# Cowling scoops, two-tone laminated propeller and separate spinner pivot.
for s in (-1,1):
    for i,(y,w,h,m) in enumerate([(-2.22,.116,.107,white),(-2.231,.102,.091,dark),(-2.235,.092,.082,black)]):
        box(body,'Cooling intakes',m,(s*.244,y,1.685),(.202-i*.013,.057,h*2),.028)
    for i in range(3):
        box(body,'Radiator vanes',pad,(s*.244,-2.265,1.65+i*.036),(.138,.006,.004))
    a=V((s*.266,-1.69,1.125)); b=a+V((s*.092,.184,-.172))
    rod(body,'Exhaust tips',metal,a,b,.035,.038,12)
    rod(body,'Exhaust tips',black,b,b+(b-a)*.014,.031,k=12)
    for i in range(4):
        p=V(skin(s,-1.51+i*.05,1.275))
        rod(body,'Oil cooler vents',dark,p,p+V((s*.012,.029,.103)),.012,.007,7)
ball(body,'Chin scoop',white,(0,-2.052,1.363),(.188,.112,.111))
ball(body,'Chin grille',dark,(0,-2.136,1.365),(.127,.045,.068))
centre=V((0,-2.312,1.679))
hub='Spinner and blades'
pivots[hub]=centre
rod(prop,hub,metal,(0,-2.247,1.679),(0,-2.37,1.679),.148,.156,24)
grid(prop,hub,white,[[(r*cos(a),y,1.679+r*sin(a)) for a in angles(32)]
    for y,r in [(-2.371,.159),(-2.378,.158),(-2.407,.154),(-2.457,.141),(-2.519,.117),(-2.582,.083),(-2.644,.034),(-2.665,.005)]],True,True)
for s in (-1,1):
    B=V((.655*s,0,.7556*s)).normalized(); A=B.cross(Y)
    def blade(r,w,angle,sweep):
        t=radians(angle)
        return [centre+B*r+A*(sweep+w*cos(a)*cos(t)-.012*sin(a)*sin(t))+Y*(w*cos(a)*sin(t)+.012*sin(a)*cos(t)) for a in angles(10)]
    profile=[(.12,.031,46,0),(.204,.045,41,0),(.31,.065,35,.003),(.5,.072,27,.013),(.72,.058,21,.022),(.874,.048,16,.035),(.891,.047,16,.038),(.924,.045,15,.041),(.991,.036,14,.05),(1.006,.03,14,.05),(1.012,.016,14,.052)]
    for a,b,m in [(0,5,dark),(5,6,gold),(6,7,dark),(7,10,white)]:
        grid(prop,hub,m,[blade(*p) for p in profile[a:b+1]],True,b==10)
# Upholstery sections: height, half-width, depth, recline, exponent.
# Superelliptic cross-sections taper at the shoulders and wrap around the seat.
def signed(t,e): return (1 if t>=0 else -1)*abs(t)**e
def upholstery(n,m,x,y,loft,k=20):
    def patch(r,t):
        z,w,d,dy,e=r
        return V((x+w*signed(cos(t),e),y+dy+d*signed(sin(t),e),z))
    grid(cabin,n,m,[[patch(row,t) for t in angles(k)] for row in loft],True,True)
    return patch
def line(c,n,m,path,r):
    wire(c,n,m,path,r,5)
cloth=mat('14 | Saddle hide','A16643',0,.49)
box(cabin,'Cabin floor',pad,(0,.07,1.022),(.772,2.25,.048),.015)
box(cabin,'Parcel shelf',dark,(0,1.17,1.534),(.846,.49,.038),.015)
box(cabin,'Firewall',dark,(0,-.988,1.328),(.875,.056,.61),.02)
box(cabin,'Cabin liner',ivory,(0,.01,2.298),(.913,1.404,.06),.026)
for s in (-1,1):
    x=.253*s
    box(cabin,'Side bolsters',walnut,(s*.506,-.059,1.502),(.06,1.377,.204),.027)
    box(cabin,'Padded armrests',cloth,(s*.489,-.178,1.468),(.095,.434,.062),.026)
    for y in (.026,.708):
        n=('Pilot' if s>0 else 'Copilot') if y<.1 else ('Passenger '+('L' if s>0 else 'R'))
        box(cabin,n+' pedestal',dark,(x,y-.08,1.154),(.319,.34,.23),.019)
        for h in (-.148,.148):
            box(cabin,'Tracks',metal,(x+h,y-.143,1.068),(.032,.508,.038),.005)
        base=[(1.235,.183,.199,-.091,.39),(1.251,.211,.224,-.095,.395),
              (1.285,.217,.234,-.098,.39),(1.31,.209,.232,-.102,.425),
              (1.325,.188,.213,-.102,.445),(1.328,.158,.197,-.101,.458)]
        padpos=upholstery(n+' cushion',cloth,x,y,base)
        wire(cabin,n+' seams',walnut,[padpos(base[3],g) for g in angles(24)],.003,5,True)
        back=[(1.272,.166,.046,.069,.61),(1.314,.2,.068,.071,.54),
              (1.394,.209,.081,.082,.48),(1.486,.202,.078,.099,.46),
              (1.627,.196,.067,.123,.45),(1.703,.191,.065,.132,.52),
              (1.756,.165,.062,.141,.56),(1.782,.142,.054,.143,.61),
              (1.795,.115,.041,.144,.67),(1.80,.087,.028,.143,.75)]
        pos=upholstery(n+' back',cloth,x,y,back)
        for sign in (-1,1):
            t=3.63 if sign<0 else 5.795
            line(cabin,n+' seams',walnut,[pos(v,t) for v in back],.0035)
            line(cabin,n+' stitches',ivory,[pos(v,t+sign*.055)-Y*.001 for v in back[1:-1]],.0012)
        insert=[(z,w*.682,.014,dy-d+.005,e) for z,w,d,dy,e in back[1:-1]]
        upholstery(n+' insert',seat,x,y,insert,12)
        for j in range(5):
            z=1.41+.065*j
            w,d,dy,e=interp(insert,z)
            line(cabin,n+' quilting',walnut,[(x+w*u,y+dy-d+.0015,z+.01*u*u) for u in (-.9,-.6,0,.6,.9)],.0018)
        head=[(1.832,.079,.034,.15,.65),(1.839,.11,.053,.151,.59),
              (1.86,.13,.067,.151,.55),(1.953,.128,.071,.153,.56),
              (1.987,.112,.061,.16,.58),(2.006,.082,.047,.165,.61),(2.013,.044,.025,.165,.74)]
        pos=upholstery(n+' headrest',cloth,x,y,head)
        for d in (-1,1):
            wire(cabin,n+' headrest piping',walnut,[pos(r,3.8 if d<0 else 5.625) for r in head],.0024,5)
            p=V((x+d*.061,y+.145,1.787))
            rod(cabin,'Headrest posts',metal,p,p+Z*.077,.0085)
            rod(cabin,'Post collars',black,p,p+Z*.015,.0145)
        # Webbing follows the outside shoulder.
        belt=[(1.31,.187,-.01),(1.488,.186,.035),(1.61,.172,.051),(1.721,.146,.064),
              (1.77,.135,.081),(1.789,.13,.134),(1.768,.144,.216),(1.62,.174,.198)]
        grid(cabin,n+' harness',dark,[[(x+(u+i)*s,y+v,z) for i in (-.022,.022)] for z,u,v in belt])
        box(cabin,n+' buckle',metal,(x+s*.173,y+.047,1.609),(.053,.014,.047),.006)
# Escutcheon, dashboard overhang and windscreen compass.
box(cabin,'Instrument binnacle',dark,(0,-.927,1.594),(.975,.379,.455),.045)
box(cabin,'Glare shield',black,(0,-.916,1.813),(.993,.405,.037),.017)
wire(cabin,'Coaming edge',pad,[(x,-.711-.035*abs(x)**2,1.818-.034*abs(x)**3) for x in between(-.472,.472,16)],.011,8)
rod(cabin,'Compass',black,(0,-.98,1.83),(0,-.98,1.855),.029)
rod(cabin,'Compass',dark,(0,-1.035,1.878),(0,-.943,1.878),.04,k=16)
rod(cabin,'Compass',metal,(0,-.943,1.878),(0,-.939,1.878),.036,k=16)
rod(cabin,'Compass',black,(0,-.939,1.878),(0,-.935,1.878),.031,k=16)
# The coaming rises towards the base of the windscreen.
grid(cabin,'Firewall cap',pad,[[(x,y,h-.125*(x/.49)**4) for x in between(-.497,.497,21)] for y,h in [(-1.296,1.975),(-1.245,1.973),(-1.15,1.92),(-1.052,1.825),(-.859,1.821)]])
dial_uv={}
for j,x in enumerate((-.396,-.284,-.172,.172,.284,.396)):
    for z in (1.613,1.725):
        p=V((x,-.74,z))
        face=[1,3,0,0,2,1][j] if z>1.7 else [0,1,3,1,3,0][j]
        rod(cabin,'Dial rims',metal,p,p+Y*.018,.047,k=24)
        rod(cabin,'Dial bezels',black,p+Y*.018,p+Y*.021,.044,k=24)
        name='Gauge %02d'%len(dial_uv)
        dial_uv[name]=(p,face)
        add(cabin,name,paint,[p+Y*.022+.041*(X*cos(a)+Z*sin(a)) for a in angles(24)],[tuple(range(24))])
        if face!=2:
            a=(.7 if z<1.7 else 1.4)*sin(j*3.93+z)
            rod(cabin,'Needles',ivory,p+Y*.023,p+V((.035*sin(a),.023,.035*cos(a))),.0015,.00055,k=5)
            rod(cabin,'Dial hubs',metal,p+Y*.023,p+Y*.025,.004,k=8)
for x in (-.267,.267):
    rod(cabin,'Yokes',metal,(x,-.76,1.518),(x,-.498,1.518),.018)
    wire(cabin,'Yokes',black,[(x+dx,-.498,z) for dx,z in [(-.124,1.611),(-.116,1.513),(-.096,1.486),(0,1.515),(.096,1.486),(.116,1.513),(.124,1.611)]],.014,8)
for i in range(13):
    p=V((-.427+i*.028,-.737,1.419))
    rod(cabin,'Switch collars',metal,p,p+Y*.019,.009)
    rod(cabin,'Toggle bank',dark,p+Y*.019,p+Y*.038+Z*(.01 if i%3 else -.01),.0035,.0045)
for x in [-.042,.042]:
    p=V((x,-.744,1.456))
    rod(cabin,'Throttle',metal,p,p+Y*.122,.01)
    ball(cabin,'Throttle',black if x>0 else seat,p+Y*.127,(.024,.027,.024))
for j,z in enumerate([1.71,1.638,1.566]):
    box(cabin,'Radio stack',black,(0,-.729,z),(.202,.026,.064),.007)
    name='Receiver %.3f'%z
    dial_uv[name]=(V((0,-.707,z)),4+j)
    add(cabin,name,paint,[(x,-.707,z+d) for x,d in [(-.066,-.019),(.066,-.019),(.066,.019),(-.066,.019)]],[(0,1,2,3)])
    for x in (-.084,.084): rod(cabin,'Radio stack',metal,(x,-.719,z),(x,-.696,z),.012)
# 5.36 m straight floats, 740 mm beam, 580 mm from deck crown to keel.
# Station, beam/2, deck, chine, keel. A sharp step breaks the planing surface.
floats=[(-2.94,.035,.373,.338,.301),(-2.882,.089,.389,.286,.232),
        (-2.72,.157,.394,.214,.118),(-2.44,.233,.389,.134,.003),
        (-2.038,.311,.38,.04,-.11),(-1.59,.357,.37,-.012,-.164),
        (-1.09,.37,.37,-.04,-.2),(-.58,.37,.37,-.046,-.21),
        (.072,.37,.37,-.046,-.21),(.075,.37,.37,.011,-.081),
        (.6,.35,.37,.059,-.019),(1.22,.31,.37,.116,.044),
        (1.91,.261,.37,.182,.123),(2.42,.206,.37,.231,.179)]
def pontoon(s,v):
    y,w,d,h,l=v; x=1.08*s
    pts=[(0,l),(.45,l+(h-l)*.32),(.91,h),(.984,h-.018),(1,h+.007),
         (.815,d-.054),(.769,d-.002),(.731,d),(0,d)]
    return [(x+u*w,y,z) for u,z in pts+[(-u,z) for u,z in pts[1:-1][::-1]]]
foot=.912
for y in (-1.423,.556):
    box(gear,'Spreader beams',white,(0,y,.345),(2*foot,.098,.082),.016)
    for s in (-1,1):
        rod(gear,'Cross wires',metal,(s*foot,y,.379),(-s*.36,y+.044,.973),.0042,k=5)
for s,side in [(-1,'R'),(1,'L')]:
    x=1.08*s
    fp=[pontoon(s,v) for v in floats]
    for a,b,m in [(0,2,dark),(2,13,white)]:
        grid(gear,'Float '+side,m,fp[a:b+1],True,False,False)
    for row in [fp[0],fp[-1]]: add(gear,'Float '+side,white,row,[tuple(range(len(row)))])
    for i in [3,-3,6,-6]:
        wire(gear,'Spray rails',metal,[r[i] for r in fp],.008,6)
    # The upper faces of the float itself form a continuous walkway.
    # A thin painted lip and low turn fasteners flank the flush panels.
    for sign in (-1,1):
        wire(gear,'Deck edges',white,[V(r[sign*7])+Z*.0008 for r in fp[2:]],.006,6)
    for yi in (-2.32,-1.92,-1.51,-1.065,-.61,-.197,.025,.51,.824,1.172,1.515,1.865,2.211):
        w,d,_,_=interp(floats,yi)
        v=V((x+s*(w*.73-.034),yi,d))
        rod(gear,'Inspection plugs',dark,v,v+Z*.006,.012,k=8)
        rod(gear,'Plug caps',metal,v+Z*.006,v+Z*.011,.009,k=6)
    for yi in (-2.01,-.116,1.64):
        w,d,_,_=interp(floats,yi)
        box(gear,'Flush latches',seam,(x+s*(w*.73-.04),yi,d+.002),(.027,.063,.005))
    for j in (-1,1):
        rod(gear,'Mooring cleats',metal,(x,2.26+.034*j,.37),(x,2.26+.034*j,.401),.007)
    rod(gear,'Mooring cleats',metal,(x,2.19,.402),(x,2.33,.402),.009)
    for a,b in [((-1.423,.39),(-1.336,.994)),((-1.423,.39),(.429,.993)),((.556,.39),(.429,.993))]:
        p=V((s*foot,*a)); q=V((s*.371,*b))
        rod(gear,'Float struts',white,p,q,.028,.027,10,1.65)
    for v in [V((s*foot,y,.39)) for y in (-1.423,.556)]+[V((s*.371,y,.993)) for y in (-1.336,.429)]:
        box(gear,'Strut shoes',metal,v,(.092,.127,.044),.008)
        rod(gear,'Lock nuts',dark,v-X*.05,v+X*.05,.013,k=6)
    rod(gear,'Tension rods',metal,(s*foot,.556,.39),(s*.371,-1.336,.991),.004,k=5)
    box(gear,'Strut tie',white,(s*(foot+.371)*.5,-.4435,.692),(.072,1.883,.026),.006)
    n='Water rudder '+side
    pivots[n]=(x,2.467,.309)
    rod(gear,'Pintles',metal,(x,2.368,.31),(x,2.498,.31),.033)
    rod(gear,n,metal,(x,2.467,.112),(x,2.467,.482),.019)
    coords=[(2.46,.394),(2.552,.387),(2.646,.236),(2.655,-.085),(2.622,-.146),(2.51,-.146),(2.46,.056)]
    grid(gear,n,blue,[[(x+d,y,z) for y,z in coords] for d in (-.012,.012)],True,True,False)
    wire(gear,'Steering cables',metal,[(x,2.467,.477),(x,.59,.409),(s*.386,.46,.953)],.003)
rod(gear,'Rudder tie bar',metal,(-1.08,2.46,.403),(1.08,2.46,.403),.009)
# Panel laps on the cowling, flap ribs and the float access panels.
for s in [-1,1]:
    def hood(y,t):
        i=int(t)
        v=V(ring(y)[i]).lerp(V(ring(y)[i+1]),t-i)
        return V((s*v.x,y,v.z+.001))
    for t in (11.8,14.4):
        wire(trim,'Bonnet seams',seam,[hood(y,t) for y in ys[2:8]],.0018)
        for y in ys[2:7]:
            ball(trim,'Cowl screws',metal,hood(y+.041,t),(.006,)*3,6,3)
    for r in between(.82,5.11,21):
        for t in (.111,.692):
            ball(wings,'Wing fasteners',metal,foil(main,s,r,t,1,.001),(.005,.005,.0035),6,3)
    for tab,n,a,b,h in [(main,'Inboard flap',.53,2.97,.727),(main,'Aileron',3.04,5.13,.727),(stab,'Elevator',.215,1.59,.628)]:
        for i in (0,1):
            t=h+.025+.217*i
            wire(wings if tab==main else tail,n+(' L' if s>0 else ' R'),seam,[foil(tab,s,r,t,1,-.0003) for r in between(a,b,24)],.00165)
    for yi in (-2.44,-1.59,-1.09,-.58,.6,1.22,1.91):
        row=pontoon(s,[yi]+interp(floats,yi))
        wire(gear,'Panel seams',seam,row[4:13],.0018)
        for d in (-1,1):
            for f in (.1,.24,.41,.58,.75,.9):
                v=V(row[5*d]).lerp(V(row[4*d]),f)
                ball(gear,'Panel fasteners',metal,v+V((.001*d,.015,0)),(.004,.004,.004),6,3)
# Roof lights and their gaskets.
for xp in [-.212,.212]:
    def roof(u,y):
        return interp([(x,z) for x,_,z in ring(y)[::-1]],abs(u))[0]
    def oval(t,r):
        x=xp+.124*cos(t)*r
        y=-.134+.315*sin(t)*r
        return (x,y,roof(x,y)+.007+.009*(1-r*r))
    grid(body,'Roof lenses',blue,[[oval(t,r) for t in angles(24)] for r in (.005,.42,.8,1)],True)
    wire(body,'Roof seals',black,[oval(t,1) for t in angles(24)],.006,6,True)
    wire(body,'Roof surrounds',white,[oval(t,1.08) for t in angles(24)],.009,6,True)
# Convert design groups to meshes in local pivot coordinates.
meshes=[]
for (c,n),(vs,fs,ms,idx,sm) in batches.items():
    me=bpy.data.meshes.new(n)
    pivot=V(pivots.get(n,(0,0,0)))
    me.from_pydata([V(v)-pivot for v in vs],[],fs)
    for m in ms: me.materials.append(m)
    for i,f in enumerate(me.polygons):
        f.material_index=idx[i]; f.use_smooth=sm[i]
    bm=bmesh.new(); bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.000035)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    for f in bm.faces:
        if len(f.verts)>6: f.smooth=False
    for e in bm.edges:
        if e.is_manifold and e.calc_face_angle()>radians(59): e.smooth=False
    bm.to_mesh(me); bm.free()
    me.validate(); me.update()
    # Discontinuous UVs on centre lines give the opposite faces independent
    # lettering while preserving smooth, continuous geometry.
    fin_panel=n in {'Swept fin','Rudder','Fin cap'}
    pontoon_panel=n in {'Float L','Float R'}
    if n=='Pressure shell' or fin_panel or pontoon_panel:
        nt.nodes.active=image
        uv=me.uv_layers.new(name='Cay172')
        me.materials[ms.index(white)]=paint
        for f in me.polygons:
            for i in f.loop_indices:
                x,y,z=me.vertices[me.loops[i].vertex_index].co+pivot
                if fin_panel:
                    u,v=2052+y*360,2368.74-z*238
                elif pontoon_panel:
                    s=1 if n=='Float L' else -1
                    if f.normal.z>.96 and f.center.z>.35:
                        u,v=3230+y*340,115+(s*x-1.08)*340
                    elif abs(f.normal.y)>.91:
                        u,v=32,1600
                    else:
                        u=1470+y*480
                        v=1724.96-z*284+(210 if f.center.x<s*1.08 else 0)
                else:
                    u,v=1248+y*480,1195.2-z*480+(800 if f.center.x<0 else 0)
                uv.data[i].uv=(u/4096,1-v/2048)
    if n in dial_uv:
        origin,tile=dial_uv[n]
        uv=me.uv_layers.new(name='Cay172')
        for i,loop in enumerate(me.loops):
            x,y,z=me.vertices[loop.vertex_index].co-origin
            if tile<4: u,v=90+tile*165-x*1820,85-z*1820
            else: u,v=128+230*(tile-4)-x*1570,879-z*1950
            uv.data[i].uv=(u/4096,1-v/2048)
    ob=bpy.data.objects.new(n,me)
    c.objects.link(ob); ob.location=pivot; meshes.append(ob)
    ob.select_set(True)
bpy.context.view_layer.update()
print('AIRFRAME',len(meshes),'meshes',sum(len(o.data.loop_triangles) for o in meshes),'triangles')
bpy.ops.export_scene.gltf(filepath=str(src/'Cay172.glb'),export_format='GLB',use_selection=True,
                          export_yup=True,export_animations=False,export_cameras=False,export_lights=False)
bpy.ops.object.select_all(action='DESELECT')
# Preview rig. Separate collection for ocean surface, photographic lights and lenses.
sc.render.engine='CYCLES'
sc.cycles.samples=36 if 'final' in args else 6
sc.cycles.use_denoising=True
sc.cycles.max_bounces=5
sc.cycles.transparent_max_bounces=8
sc.cycles.sample_clamp_indirect=4
sc.render.resolution_x=2160 if 'final' in args else 1140
sc.render.resolution_y=int(sc.render.resolution_x*.6)
sc.render.resolution_percentage=100
sc.view_settings.view_transform='AgX'
sc.view_settings.look='AgX - Medium High Contrast'
sc.view_settings.exposure=-.42
sc.world=bpy.data.worlds.new('Trade winds')
sc.world.use_nodes=True
world=sc.world.node_tree
bg=world.nodes.get('Background')
bg.inputs[0].default_value=(.36,.546,.82,1)
bg.inputs[1].default_value=.405
# Graduated sky with a bright horizon reflected in the aircraft paint.
wn=world.nodes
tex=wn.new('ShaderNodeTexCoord')
sep=wn.new('ShaderNodeSeparateXYZ')
ramp=wn.new('ShaderNodeValToRGB')
ramp.color_ramp.elements[0].color=(1.68,1.95,2.16,1)
ramp.color_ramp.elements[1].color=(.124,.297,.61,1)
ramp.color_ramp.elements.new(.235).color=(.475,.723,1.081,1)
world.links.new(tex.outputs['Normal'],sep.inputs[0])
world.links.new(sep.outputs['Z'],ramp.inputs[0])
world.links.new(ramp.outputs[0],bg.inputs[0])
def light(name,typ,p,target,power,col,size):
    data=bpy.data.lights.new(name,typ); data.energy=power; data.color=col
    if typ=='SUN': data.angle=radians(size)
    else: data.shape='DISK';data.size=size
    ob=bpy.data.objects.new(name,data);studio.objects.link(ob);ob.location=p
    ob.rotation_euler=(V(target)-V(p)).to_track_quat('-Z','Y').to_euler()
light('Cabin bounce','AREA',(0,-.398,2.214),(0,.414,1.49),6,(1,.91,.77),.608)
light('Instrument fill','AREA',(0,-.112,2.181),(0,-.764,1.46),6,(.89,.93,1),.501)
light('Afternoon','SUN',(3.21,-4.13,4.82),(0,0,0),5.24,(1,.868,.695),3.8)
light('Sky strip','AREA',(2,4,8),(0,0,1),820,(.85,.94,1),5.5)
light('Horizon','AREA',(-5,-5,3),(0,0,1),125,(1,.94,.87),4.6)
water=mat('Lagoon | Preview only','064A54',.24,.087)
nodes=water.node_tree.nodes; link=water.node_tree.links.new
shader=nodes.get('Principled BSDF')
tc=nodes.new('ShaderNodeTexCoord')
noise=nodes.new('ShaderNodeTexNoise')
link(tc.outputs['Object'],noise.inputs['Vector'])
noise.inputs['Scale'].default_value=1.27
noise.inputs['Detail'].default_value=3.8
noise.inputs['Roughness'].default_value=.51
bump=nodes.new('ShaderNodeBump')
link(noise.outputs['Fac'],bump.inputs['Height'])
bump.inputs['Strength'].default_value=.48
bump.inputs['Distance'].default_value=.098
link(bump.outputs[0],shader.inputs['Normal'])
shelf=nodes.new('ShaderNodeTexNoise')
link(tc.outputs['Object'],shelf.inputs['Vector'])
shelf.inputs['Scale'].default_value=.18
shelf.inputs['Detail'].default_value=4.
variation=nodes.new('ShaderNodeValToRGB')
variation.color_ramp.elements[0].position=.25
variation.color_ramp.elements[0].color=(.003,.022,.053,1)
variation.color_ramp.elements[1].position=.81
variation.color_ramp.elements[1].color=(.013,.29,.26,1)
link(shelf.outputs['Fac'],variation.inputs[0])
link(variation.outputs[0],shader.inputs['Base Color'])
me=bpy.data.meshes.new('Preview sea')
me.from_pydata([(-500,-500,0),(500,-500,0),(500,500,0),(-500,500,0)],[],[(0,1,2,3)])
sea=bpy.data.objects.new('Preview sea',me);studio.objects.link(sea);me.materials.append(water)
def cam(n,p,t,lens):
    data=bpy.data.cameras.new(n)
    data.lens=lens
    ob=bpy.data.objects.new(n,data);studio.objects.link(ob);ob.location=p
    ob.rotation_euler=(V(t)-V(p)).to_track_quat('-Z','Y').to_euler()
    return ob
cams=[cam('Lagoon',(-15.9,-8.9,6.65),(0,.61,1.42),58),
      cam('Profile',(18,1.15,1.85),(0,1.1,1.49),62),
      cam('Overhead',(9.9,-9,10.6),(0,.47,1.6),45),
      cam('Stern',(-13.1,10.7,6.41),(0,1,1.7),54),
      cam('Floats',(-6.34,-3.22,2.58),(-1.08,-.42,.36),36),
      cam('Port',(14,-4.75,2.978),(0,.93,1.47),54),
      cam('Number',(-4.65,4.87,2.658),(0,3.065,1.84),50),
      cam('Harbour',(13.32,-10.65,7.85),(0,.47,1.57),54),
      cam('Interior',(-1.825,-1.334,2.103),(.035,.187,1.735),45),
      cam('Panel',(0,.036,1.799),(0,-.851,1.616),24),
      cam('Cockpit',(-4.72,-5.43,2.16),(0,-.624,1.696),54)]
for s,label in [(1,'PortLight'),(-1,'StarboardLight')]:
    cams.append(cam(label,(s*6.16,-.54,2.66),(s*5.375,-.17,2.424),54))
cams.extend([cam('AftLight',(5.86,.52,2.56),(5.41,-.04,2.414),64),
             cam('BeaconDetail',(-.79,5.86,3.40),(0,5.27,3.148),57),
             cam('LandingDetail',(4.42,-1.265,2.56),(4.124,-.56,2.427),54)])
sc.camera=cams[3]
for nm,pt in [('Elevation',(17,1.164,1.461)),('Front',(0,-16,1.46))]:
    obj=cam(nm,pt,(0,1.164,1.461),52)
    obj.data.type='ORTHO'
    obj.data.ortho_scale=9.6 if nm=='Elevation' else 11.74
    cams.append(obj)
studio.hide_select=True
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        sp=area.spaces.active; sp.overlay.show_overlays=False
        sp.shading.color_type='MATERIAL'; sp.shading.light='STUDIO'; sp.shading.type='MATERIAL'
        sp.shading.show_cavity=True; sp.shading.cavity_type='WORLD'
        sp.region_3d.view_distance=15.45
        sp.region_3d.view_location=(0,.59,1.4)
        sp.region_3d.view_rotation=sc.camera.rotation_euler.to_quaternion()
sea.hide_set(True)
sc.render.filepath='//Cay172.png'
bpy.ops.wm.save_as_mainfile(filepath=str(root/'art/Cay172.blend'),compress=True)
for camera in cams:
    if camera.name not in args: continue
    if 'final' in args:
        detail=camera.name in ('Stern','Port','Interior','Floats')
        sc.render.resolution_percentage=100 if detail else 65
        sc.cycles.samples=28 if detail else 12
    sc.camera=camera
    sea.hide_render=camera.data.type=='ORTHO'
    sc.render.filepath=str(out/(camera.name+'.png'))
    bpy.ops.render.render(write_still=True)
