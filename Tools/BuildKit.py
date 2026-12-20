"""Run in Arena's Unreal Python editor. Author the rigid art in rifle space.
Positive Y points downrange. Each part retains its own pivot and can be replaced.
"""
from math import sin, cos, tau, sqrt
from pathlib import Path
import unreal as ue

# Linear base colour, metallic. M_Kit uses vertex colours so each component
# needs one material slot and one draw regardless of the number of inlays.
sand=(.369,.295,.201,.05)
edge=(.465,.378,.274,.08)
tan=(.207,.159,.109,.05)
shadow=(.091,.068,.046,.06)
steel=(.075,.083,.093,.68)
alloy=(.145,.153,.166,.72)
gun=(.033,.038,.046,.52)
black=(.015,.018,.024,.22)
rubber=(.023,.026,.03,.02)
dark=(.006,.008,.012,.04)
ink=(.64,.634,.555,.16)
brass=(.58,.299,.082,.58)
glass=(.018,.094,.121,.65)
meshes={}

def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def add(a,b): return tuple(x+y for x,y in zip(a,b))
def mul(a,k): return tuple(x*k for x in a)
def cross(a,b):
    x,y,z=a
    i,j,k=b
    return (y*k-z*j,z*i-x*k,x*j-y*i)
def norm(v): return mul(v,1/sqrt(sum(x*x for x in v)))

def part(name):
    global out
    out=meshes['SM_'+name]=[]

def face(pts,col,ns=None):
    # The static mesh vertex buffer stores sRGB channels.
    col=tuple(v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4 for v in col[:3])+col[3:]
    if ns is None:
        n=norm(cross(sub(pts[1],pts[0]),sub(pts[2],pts[0])))
        ns=[n]*len(pts)
    for k in range(2,len(pts)):
        for i in (0,k-1,k):
            out.append(' '.join('%.6g'%x for x in pts[i]+ns[i]+col))

def loft(rings,c):
    face(rings[0][::-1],c)
    face(rings[-1],c)
    for a,b in zip(rings,rings[1:]):
        for i in range(len(a)):
            face([a[i-1],a[i],b[i],b[i-1]],c)

def octagon(w,h,r):
    a,b=w/2,h/2
    return [(-a+r,-b),(a-r,-b),(a,-b+r),(a,b-r),(a-r,b),(-a+r,b),(-a,b-r),(-a,-b+r)]

def body(c,*rows):
    # y, bottom, top, width, corner chamfer
    loft([[(x,y,(lo+hi)*.5-z) for x,z in octagon(w,hi-lo,r)] for y,lo,hi,w,r in rows],c)

def upright(c,*rows):
    # z, rear, front, width, corner chamfer
    loft([[(x,(a+b)*.5+y,z) for x,y in octagon(w,b-a,r)] for z,a,b,w,r in rows],c)

def block(c,x,y,z,w,d,h,r=.05):
    r=min(w*.44,d*.44,h*.44,r)
    rings=[]
    for off,s in [(-d/2,r*.55),(-d/2+r*.55,0),(d/2-r*.55,0),(d/2,r*.55)]:
        rings.append([(x+u,y+off,z-v) for u,v in octagon(w-2*s,h-2*s,r-s)])
    loft(rings,c)

def turn(c,p,axis,profile,n=32,closed=False):
    # A sequence of (axial offset, radius), wound around the selected axis.
    def orient(a,u,v): return ((a,u,v),(u,a,-v),(u,v,a))[axis]
    circle=[(cos(i*tau/n),sin(i*tau/n)) for i in range(n)]
    rings=[ [add(p,orient(a,u*r,v*r)) for u,v in circle] for a,r in profile]
    if not closed:
        face(rings[0][::-1],c)
        face(rings[-1],c)
    pairs=list(zip(rings,rings[1:]))
    if closed: pairs.append((rings[-1],rings[0]))
    for j,(a,b) in enumerate(pairs):
        da,dr=sub(profile[(j+1)%len(profile)],profile[j])
        normals=[norm(orient(-dr,u*da,v*da)) for u,v in circle]
        for i in range(n):
            l,r=normals[i-1],normals[i]
            face([a[i-1],a[i],b[i],b[i-1]],c,[l,r,r,l])

def drum(c,p,axis,d,r,b=.035,n=32):
    a=d/2
    b=min(a*.8,r*.5,b)
    turn(c,p,axis,[(-a,r-b),(-a+b,r),(a-b,r),(a,r-b)],n)

def ring(c,p,axis,d,r,inside,b=.04,n=48):
    a=d/2
    b=min(a*.8,(r-inside)*.4,b)
    turn(c,p,axis,[(-a,r-b),(-a+b,r),(a-b,r),(a,r-b),(a,inside),(-a,inside)],n,True)

def pin(x,y,z,r=.37):
    for s in [-1,1]:
        drum(black,(s*x,y,z),0,.15,r,.03,16)
        drum(steel,(s*(x+.07),y,z),0,.07,r*.79,.02,16)
        drum(dark,(s*(x+.105),y,z),0,.025,r*.41,.01,6)

def rail(y,z,count):
    block(black,0,y,z,2.25,count*.97,.43,.09)
    for k in range(count):
        block(steel,0,y+(k-(count-1)*.5)*.97,z+.36,2.45,.57,.49,.11)

# Main action, rounded dust cover, charging handle, rail teeth and trigger guard.
part('Action')
body(gun,(-7,9.5,12,3.7,.5),(-5,9,13.15,4.35,.6),(17,9,13.15,4.35,.5),(20,9,12.5,3.8,.42))
turn(steel,(0,0,11.72),1,[(-6.6,1.18),(-6,1.75),(-5,1.93),(6.5,1.93),(7,1.81)])
block(black,0,1,13.71,2.36,12,.64,.11)
drum(steel,(0,-6.7,11.8),1,.43,.73)
drum(black,(0,-6.96,11.8),1,.16,.39)
rail(1.7,14.18,15)
block(dark,0,11.7,12.95,3.73,9.6,1.13,.21)
body(alloy,(7,12.57,13.73,3.3,.32),(13.1,12.57,13.73,3.3,.32),(15.1,12.57,13.4,3.2,.24))
turn(steel,(0,11.6,13.2),0,[(1.3,.38),(3.4,.36),(3.9,.66),(4.58,.69),(4.7,.58)])
block(gun,0,19.3,13.45,3.48,6.2,1.2,.26)
block(steel,0,18.4,14.12,2.06,4.2,.29,.06)
for i in range(6): block(ink,0,17+.46*i,14.27,1.15 if i%2 else .68,.058,.019,.007)
pin(1.79,18.1,13.6,.34)
for s in [-1,1]:
    block(gun,s*2.13,3,11.91,.18,14,.52,.07)
    block(alloy,s*2.18,-3.9,12.33,.09,1.8,.085,.02)
    for y in [-4,1.9,6]: drum(black,(s*2.17,y,11.28),0,.09,.23,.018,14)
body(black,(-1,1.36,2.5,1.27,.13),(.4,.85,1.43,1.34,.16),(6.5,.85,1.43,1.34,.16),(7.55,1.7,2.42,1.34,.16))
upright(black,(1.74,6.89,7.53,1.35,.16),(5.7,7.75,8.63,1.76,.18))
upright(steel,(1.89,3.15,3.64,.85,.14),(2.3,2.65,3.2,.85,.14),(3.55,2.45,3.08,.85,.14),(5.9,3.5,4.56,1.05,.17))
# Curved box magazine with stamped side ribs.
upright(gun,(-10.6,15.6,23.35,3.25,.48),(-10,15.1,23.05,3.44,.47),(-5.3,11.66,20,3.48,.52),(-1.1,9.77,18,3.51,.52),(5.98,8.4,16.62,3.59,.5))
upright(black,(-11,15.37,23.78,3.58,.33),(-10.25,14.85,23.54,3.62,.34))
for s in [-1,1]:
    for k in (0,2.25,4.5):
        def rib(z,y): return [(s*1.62,y+k,z),(s*1.84,y+k,z),(s*1.84,y+.42+k,z),(s*1.62,y+.42+k,z)][::s]
        loft([rib(-10.28,16.35),rib(-5.3,12.97),rib(-1.1,11.05),rib(4.9,9.99)],steel)
drum(black,(0,-10.1,8.65),1,7.45,1.64,.08)
for i in range(4): drum(steel,(0,-8.5-i*1.14,8.65),1,.25,1.73,.04)

for advanced in (False,True):
    part('Advanced' if advanced else 'Basic')
    base,trim=(sand,tan) if advanced else (gun,black)
    body(base,(-7.5,5.3,10.38,4.26,.59),(-6.5,4.81,10.92,4.87,.78),
         (9,4.55,10.92,4.99,.71),(18,4.57,10.66,4.73,.57),(24,5.26,10.47,4.45,.55),
         (39.58,5.47,10.5,4.39,.63),(42,6.37,10.13,3.94,.58))
    upright(base,(-6.05,-6.42,-.6,3.36,.68),(-5.32,-6.15,-.44,3.57,.78),(3.7,-2.5,2.33,3.79,.84),(6,-2.7,2.55,3.86,.78))
    upright(trim,(-6.49,-6.57,-.53,3.58,.62),(-6,-6.52,-.52,3.62,.61))
    for i in range(12):
        block(trim,0,-3.12+.26*i,-4.94+.64*i,3.65,3.55,.13,.05)
    body(base,(22.32,10.03,13.58,3.46,.4),(23.19,10.03,14.39,3.96,.65),(39.5,10.1,14.39,3.96,.65),(40.21,10.07,13.68,3.77,.36))
    for y in (22,40.43): block(steel,0,y,11.7,4.07,.62,4.24,.49)
    for y in (25,27.37,29.74,32.11,34.48,36.85):
        block(black,0,y,10.77,4.04,1.51,.6,.23)
        if advanced: block(tan,0,y,13.82,3.8,.2,1.22,.08)
    for y in (-5.63,-3.51,6.36,16.4,36.3): pin(2.43 if y<10 else 2.29 if y<20 else 2.15,y,8.73,.33)
    for s in (-1,1):
        block(trim,s*2.49,1,8.1,.06,6.7,1.36,.02)
        for j in range(4): block(edge if advanced else steel,s*2.53,-1.45+.48*j,8.1,.035,.26,.84,.01)
        for j in range(3): block(trim,s*2.2,35.2+j*1.86,7.13,.13,1.36,.62,.06)
    rail(30,4.92,14)
    block(black,0,29.86,5.31,2.13,13.3,.49,.11)

for long in (False,True):
    part('Long' if long else 'Barrel')
    end=62 if long else 55
    turn(steel,(0,0,9.94),1,[(39.7,1.4),(42.4,1.42),(43,1.23),(end-7,1.16),(end-6.66,1.03),(end,1.03)])
    drum(black,(0,(40+end-8)/2,12.22),1,end-48,1.1,.11)
    block(gun,0,end-8,11.21,2.86,2.63,4.27,.52)
    drum(gun,(0,end-8.3,9.94),1,3.62,1.51,.11)
    pin(1.45,end-8,11.64,.29)
    for y in (end-6.6,end-5.8,end-1): drum(black,(0,y,9.94),1,.42,1.19)
    ring(gun,(0,end,9.94),1,.61,1.1,.54)
    drum(dark,(0,end+.02,9.94),1,.05,.59)

part('Butt')
body(gun,(-27,.08,11.55,3.7,.79),(-26.44,.05,11.9,4.1,.72),(-21,4,11.97,3.7,.42),(-11.85,6.5,11.21,3.48,.51))
block(rubber,0,-27.65,5.83,4.09,1.64,12.42,.54)
part('Tactical')
body(sand,(-30,-.12,11.62,4.79,.7),(-28.42,-.65,12.18,4.98,.76),(-26.9,2.26,12.28,4.84,.65),(-25.5,5.39,12.38,4.92,.71),(-12.94,5.68,12.21,4.87,.66),(-12.45,6.14,11.82,4.71,.56))
body(tan,(-28,.54,2.55,3.23,.32),(-24.67,1.75,3.16,2.4,.31),(-17.3,5.19,6.31,2.4,.29))
block(rubber,0,-30.51,5.78,4.79,1.7,12.58,.56)
for i in range(13): block(black,0,-31.36,.47+i*.88,4.18,.17,.32,.06)
for i in range(5): block(tan,0,-24.11,6.6+i*.8,5,7.75,.29,.08)
for s in (-1,1):
    block(tan,s*2.47,-16.72,8.63,.13,5.57,1.92,.06)
    block(shadow,s*2.54,-16.72,8.63,.07,5.02,1.36,.03)
    block(sand,s*2.59,-16.72,8.63,.07,4.55,.83,.02)
pin(2.46,-28,2.8,.47)
block(tan,0,-17.26,5.1,3.92,5.77,1,.23)
block(black,0,-14.4,4.7,2.39,1.57,.92,.23)

part('Vertical')
block(black,0,0,-.47,3.39,5.93,1.17,.28)
pin(1.68,0,-.44,.31)
turn(gun,(0,0,0),2,[(-9.78,1.63),(-9.57,1.92),(-9.08,1.89),(-8.7,1.71),(-2.2,1.72),(-1.37,2.13),(-.95,2.13)])
for i in range(11): drum(rubber,(0,0,-8.61+.58*i),2,.19,1.81,.05)
drum(black,(0,0,-9.84),2,.22,1.57)
part('Flash')
ring(steel,(0,.74,0),1,2.12,1.34,.59,.06)
ring(black,(0,3.22,0),1,3.48,1.19,.73,.05)
for i in range(6):
    a=i*tau/6
    turn(gun,(sin(a)*1.08,0,cos(a)*1.08),1,[(1.75,.26),(2.03,.33),(5.74,.33),(5.95,.22)],12)
ring(steel,(0,5.81,0),1,.66,1.37,.79)
ring(black,(0,6.17,0),1,.1,1.16,.76)

# Optical assembly. Separate the eyepiece from the housing so the player
# can see the magnified scene through the ocular without a second camera.
part('Zoom37')
for y in (-.98,7.1):
    block(black,0,y,-5.39,3.82,2.86,1.17,.21)
    block(steel,0,y,-3.36,2.02,1.89,3.59,.18)
    ring(gun,(0,y,0),1,1.97,1.93,1.27,.13)
    for s in (-1,1): block(steel,s*1.92,y,0,.79,1.92,.66,.11)
    pin(1.93,y,-5.32,.4)
turn(gun,(0,0,0),1,[(-6,2.42),(-5.54,2.44),(-3.07,1.52),(-2.6,1.46),(9.4,1.46),(10.1,1.61),(13.72,2.97),(14.2,3.06),(17.7,3.06),(18.05,2.91)],56)
for y,r in [(-5.6,2.52),(-2.57,1.54),(9.19,1.58),(14,3.13),(17.5,3.15)]:
    drum(black,(0,y,0),1,.31,r,.055,56)
ring(black,(0,18.23,0),1,.7,2.99,2.69,.07,56)
drum(glass,(0,18.11,0),1,.1,2.72,.02,56)
block(steel,0,3,0,3.37,3.25,3.44,.63)
for ax,s in [(2,1),(0,1),(0,-1)]:
    for offset,d,r,c in [(1.86,.64,1.51,black),(2.31,.31,1.34,steel),(2.91,.99,1.65,gun),(3.46,.18,1.43,black),(3.57,.14,1.14,steel)]:
        pos=[0,3,0]
        pos[ax]=s*offset
        drum(c,pos,ax,d,r)
    for i in range(32):
        a=tau*i/32
        pos=(1.602*cos(a),3+1.602*sin(a),s*2.96) if ax==2 else (s*2.96,3+1.602*sin(a),1.602*cos(a))
        drum(steel,pos,ax,.75,.087,.017,8)
    for i in range(16):
        a=tau*i/16
        pos=(1.344*cos(a),3+1.344*sin(a),s*2.32) if ax==2 else (s*2.32,3+1.344*sin(a),1.344*cos(a))
        drum(ink,pos,ax,.2,.044,.01,6)
# Reflection on the rear glass, masked together with the front at full ADS.
turn((.018,.056,.079,.7),(0,0,0),1,[(-11.17,.6),(-11.15,1.24),(-11.08,1.97),(-11.01,2.285),(-10.87,2.285)],72)
part('Ocular')
for y,d,r,c in [(-6.65,1.53,2.71,gun),(-7.53,.28,2.59,brass),(-8.65,2.16,2.58,black),(-9.91,.57,2.64,steel),(-10.66,1,2.78,rubber),(-11.27,.31,2.71,gun)]:
    ring(c,(0,y,0),1,d,r,2.29,.064,72)
for i in range(56):
    a=tau*i/56
    drum(steel,(2.68*cos(a),-6.69,2.68*sin(a)),1,1.23,.12,.027,8)
for i in range(24):
    a=tau*i/24
    drum(ink if i%4 else brass,(2.58*cos(a),-7.99,2.58*sin(a)),1,.47 if i%4 else .77,.047,.01,6)
ring(alloy,(0,-11.44,0),1,.069,2.45,2.39,.019,72)
ring(dark,(0,-11.5,0),1,.11,2.38,2.27,.022,72)
ring(glass,(0,-11.54,0),1,.056,2.32,2.264,.01,72)
block(gun,-1.39,-6.78,2.51,.65,.89,1.17,.14)
drum(steel,(-1.39,-6.78,3.09),2,.12,.31,.025,12)

root='/Game/FPS/Kit/'
lib=ue.EditorAssetLibrary
tools=ue.AssetToolsHelpers.get_asset_tools()
lib.make_directory(root)
def create(name,cls,factory):
    return lib.load_asset(root+name) if lib.does_asset_exist(root+name) else tools.create_asset(name,root,cls,factory)
if not lib.does_asset_exist(root+'M_Kit'):
    m=create('M_Kit',ue.Material,ue.MaterialFactoryNew())
    ed=ue.MaterialEditingLibrary
    v=ed.create_material_expression(m,ue.MaterialExpressionVertexColor,-640,0)
    ed.connect_material_property(v,'',ue.MaterialProperty.MP_BASE_COLOR)
    ed.connect_material_property(v,'A',ue.MaterialProperty.MP_METALLIC)
    r=ed.create_material_expression(m,ue.MaterialExpressionConstant,-240,240)
    r.set_editor_property('r',.44)
    ed.connect_material_property(r,'',ue.MaterialProperty.MP_ROUGHNESS)
    ed.recompile_material(m)
    assert lib.save_loaded_asset(m,False)
with (Path(ue.Paths.project_saved_dir())/'KitMesh.txt').open('w') as stream:
    for name,verts in meshes.items():
        stream.write(name+'\n'+'\n'.join(verts)+'\n')
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'Depot.BuildKit')
parts={}
for name in meshes:
    mesh=lib.load_asset(root+name)
    assert mesh and lib.save_loaded_asset(mesh,False),name
    parts[ue.Name(name[3:])]=mesh
factory=ue.DataAssetFactory()
factory.set_editor_property('data_asset_class',ue.DepotArsenal)
kit=create('DA_Kit',ue.DepotArsenal,factory)
kit.set_editor_property('parts',parts)
original='/Game/FPS/Models/SKM_DepotRifle'
variant=root+'SKM_Stockless'
if not lib.does_asset_exist(variant):
    copy=lib.duplicate_asset(original,variant)
    assert copy
    ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'Depot.PrepareStock')
    assert lib.save_loaded_asset(copy,False)
kit.set_editor_property('original',lib.load_asset(original))
kit.set_editor_property('without_stock',lib.load_asset(variant))
assert lib.save_loaded_asset(kit,False)
data='/Game/FPS/Data/DA_'
guns=[]
for name in ['Infantry','SKS','Heavy']:
    path=data+name
    cfg=lib.load_asset(path) if lib.does_asset_exist(path) else lib.duplicate_asset(data+'Infantry',path)
    cfg.set_editor_property('arsenal',kit)
    if name=='SKS':
        cfg.set_editor_property('marksman',True)
        for field,value in zip(['Magazine','Damage','HeadDamage','Interval','ReloadTime','RaiseToAimSeconds'],[20,54,112,.2,2.35,.3465]):
            cfg.set_editor_property(field,value)
    assert lib.save_loaded_asset(cfg,False)
    guns.append(cfg)
bp=lib.load_asset('/Game/FPS/Blueprints/BP_TrainingRange')
cdo=ue.get_default_object(bp.generated_class())
existing=list(cdo.get_editor_property('Weapons'))
assert existing[1].get_name() in ('DA_Rapid','DA_SKS')
existing[1]=guns[1]
cdo.set_editor_property('Weapons',existing)
ue.BlueprintEditorLibrary.compile_blueprint(bp)
assert lib.save_loaded_asset(bp,False)
ue.log('SKS kit ready')
