"""Run in Arena's Unreal Python editor. Build the AWM mechanical sight set.
Positive X points downrange. Each part retains its own pivot and can be replaced.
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


part('AWM_Irons')
# The rear aperture clamps to the receiver rail. The post sits on a separate barrel collar.
block(gun, 2, 0, 3.28, 4.8, 3.45, 1.16, .16)
block(steel, 2, 0, 4.47, 2.9, 2.8, 1.52, .16)
block(gun, 2, 0, 5.43, 2.5, 3.25, .64, .11)
ring(gun,(2,0,7.4),0,.92,1.86,1.14,.08)
ring(alloy,(1.51,0,7.4),0,.14,1.56,1.45,.03)
for sign in [-1,1]:
    drum(steel,(2,1.68*sign,4.46),1,.72,.66)
    drum(black,(2,2.08*sign,4.46),1,.15,.38)
    block(ink,1.49,sign*1.38,7.4,.09,.32,.09,.015)
ring(gun,(66,0,0),0,3.1,1.91,1.23,.12)
block(steel,66,0,3.24,2.65,1.77,4.55,.22)
block(gun,66,0,5.62,2.7,3.85,.81,.18)
for sign in [-1,1]:
    block(gun,66,sign*1.72,7.05,1.52,.34,2.55,.11)
block(gun,66,0,6.56,1.03,.46,1.67,.06)
block(ink,65.47,0,7.24,.06,.4,.31,.02)

root='/Game/FPS/Kit/'
lib=ue.EditorAssetLibrary
with (Path(ue.Paths.project_saved_dir())/'KitMesh.txt').open('w') as stream:
    for name,verts in meshes.items():
        stream.write(name+'\n'+'\n'.join(verts)+'\n')
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'Depot.BuildKit')
parts={}
for name in meshes:
    mesh=lib.load_asset(root+name)
    assert mesh and lib.save_loaded_asset(mesh,False),name
