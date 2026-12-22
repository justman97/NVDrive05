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
