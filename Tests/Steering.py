"""Measure axial displacement on every grip vertex. No Blender or NumPy required."""
from pathlib import Path
from math import sin,cos,radians,sqrt
import struct
f=open(Path(__file__).resolve().parents[1]/'Content/DriveData/Lenina.bin','rb')
magic,edges,sections=struct.unpack('<4sii',f.read(12))
f.seek(72+24*edges,1)
def dot(a,b):return sum(u*v for u,v in zip(a,b))
def cross(a,b):return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
def unit(a):return [x/sqrt(dot(a,a)) for x in a]
def diff(a,b):return [x-y for x,y in zip(a,b)]
def rotate(p,axis,theta):
    # Rodrigues' formula for FQuat(axis,theta).
    s,c=sin(theta),cos(theta)
    return [c*x+s*y+(1-c)*dot(p,axis)*z for x,y,z in zip(p,cross(axis,p),axis)]
parts={}
for _ in range(sections):
    part,_,mat,_,_,n,k=struct.unpack('<7i4x4x4x4x',f.read(44))
    if part==5:
        parts[mat]=[struct.unpack('<3f32x',f.read(44)) for j in range(n)]
    else:f.seek(n*44,1)
    f.seek(k*4,1)
normal=unit([-.90432581,0,.42684287])
a,b,c=parts[97][:3]
assert abs(dot(normal,unit(cross(diff(a,b),diff(c,b)))))>.99999
for deg in [0,45,90,120,180,270,360,408,-408]:
    old,new=(max(abs(dot(normal,diff(rotate(p,axis,radians(deg)),p))) for p in parts[99]) for axis in ([-1,0,0],normal))
    assert new<.00001
    print('%4d deg  max axial shift in cm  original %.4f  corrected %.4f'%(deg,old,new))

# Positive rack rotation should move the upper rim towards the passenger.
top=max(parts[99],key=lambda p:p[2])
assert rotate(top,normal,radians(20))[1]>top[1]
# The cluster sits ahead of the swept wheel, with the eye behind it.
f.seek(12)
pivot=struct.unpack('<18f',f.read(72))
f.seek(24*edges,1)
for _ in range(sections):
    part,_,mat,_,_,n,k=struct.unpack('<7i16x',f.read(44))
    if part==0 and mat==74:
        panel=[struct.unpack('<3f32x',f.read(44)) for j in range(n)]
        break
    f.seek(n*44+k*4,1)
else: raise AssertionError("Missing instrument panel")
assert abs(pivot[16]+36.8)<.01
# Project the complete rotational envelope on X using axial and radial components.
def extent(p):
    d=dot(p,normal)
    r=sqrt(max(0,dot(p,p)-d*d))
    return pivot[15]+d*normal[0]+r*abs(normal[2])
gap=min(x for x,y,z in panel)-max(extent(p) for mesh in parts.values() for p in mesh)
assert gap>1
print('Lower bound on longitudinal clearance to instrument display, cm:',round(gap,2))
