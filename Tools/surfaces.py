"""Rebake from NVDrive 0.2. Run with the unmodified 0.2 binary as argv[1]."""
import sys,struct,math
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter
from PIL import Image
root=Path(__file__).resolve().parents[1]
src=Path(sys.argv[1])
dest=root/'Content/DriveData/Lenina.bin'
assert src.resolve()!=dest.resolve()
rng=np.random.default_rng(30003)
def road_textures():
    # 3.66 x 17 m tile. RGB = sRGB albedo, A = linear roughness.
    h,w=2048,512
    def noise(s,t):
        g=rng.standard_normal((h,w),dtype='f')
        if s or t:g=gaussian_filter(g,(s,t),mode='wrap')
        return g/g.std()
    def clip(v):return np.clip(v,0.,1.)
    u=np.arange(w)[None,:]/w
    grain=noise(0,0); chip=noise(.82,1); stone=noise(2.5,2)
    haze=noise(55,18); slush=noise(12,2.1);salt=noise(3.2,1.3);rut=noise(89,2.1)
    film=noise(19,10);snow=noise(48,33)
    # Continuous near tile boundary, two worn channels, soft sinuous tracks.
    wobble=.021*np.sin(np.arange(h)[:,None]*2*np.pi/h)+.002*slush
    d=np.minimum(np.abs(u-.283+wobble),np.abs(u-.718+wobble))
    edge=(.5-np.minimum(u,1-u))**4*16
    tracks=np.exp(-np.power(d/.083,2.5))
    tar=64+grain*9+chip*7+stone*3+slush*2.7+film*2.6+haze*3.-8*tracks
    for j in range(5):
        cover=clip([-.48,-.22,.39,.91,.095][j]+edge*.52-tracks*[.3,.24,.49,.33,.32][j]
                   +.11*haze+.075*slush+.039*salt+.039*rut+.072*snow)
        val=tar*[1.16,.83,1.19,1.50,1.12][j]+[0,0,9,16,24][j]
        ice=snow*4+10*haze+3*grain+slush*4
        if j==4:val=val*.46+62+ice
        val=val*(1-cover)+(202+snow*8+grain*7+chip*4.-7*tracks+slush*5)*cover
        rgb=np.stack([val*.963,val,val*1.047+1],axis=2)
        if j==4:rgb+=np.array([-9,0,8])[None,None,:]*(1-cover[:,:,None])
        rough=clip([.704,.265,.43,.65,.133][j]+.04*chip+.072*film+.033*grain+.03*haze-.077*tracks)
        rough=clip(rough*(1.-cover)+.93*cover)
        packed=np.dstack([rgb,rough*255]).clip(0,255).astype('uint8')
        Image.fromarray(packed).save(root/f'Import/T{201+j}.png',compress_level=3)
road_textures()
f=src.open('rb')
head=f.read(84)
magic,ne,ns=struct.unpack('<4sii',head[:12])
assert magic==b'NVD1'
eb=f.read(24*ne)
edges=np.frombuffer(eb,'<f4').reshape(ne,6)
out=dest.open('wb')
out.write(head+eb)
count=0
def emit(p,t,i,tex,mask,a,k,attrs):
    global count
    out.write(struct.pack('<7i4f',p,t,i,tex,mask,len(a),np.size(k),*attrs))
    out.write(np.asarray(a,'<f4').tobytes());out.write(np.asarray(k,'<i4').tobytes())
    count+=1
def clip(poly,axis,x,sign):
    if not len(poly):return []
    result=[]
    prev=poly[-1]
    for v in poly:
        inside=sign*(v[axis]-x)>=0
        if inside!=(sign*(prev[axis]-x)>=0):
            result.append(prev+(v-prev)*((x-prev[axis])/(v[axis]-prev[axis])))
        if inside:result.append(v.copy())
        prev=v
    return result
def split(a,k,axis,lo,hi):
    vv=[];ii=[]
    for tri in a[k]:
        poly=clip(clip(tri,axis,lo,1),axis,hi,-1)
        if len(poly)<3:continue
        for m in range(2,len(poly)):ii.append([len(vv),len(vv)+m-1,len(vv)+m])
        vv.extend(poly)
    return np.array(vv),ii
for _ in range(ns):
    p,t,i,tex,mask,n,ni,*attrs=struct.unpack('<7i4f',f.read(44))
    a=np.frombuffer(f.read(n*44),'<f4').reshape(n,11).copy()
    k=np.frombuffer(f.read(ni*4),'<i4').reshape(-1,3)
    if i==116:
        # Keep intersections, markings and side streets. Extra cross sections lift the two joints.
        zones=[(-2000,-515,2),(-515,-430,3),(-430,-340,4),(-340,-95,2),(-95,55,1),(55,2000,0)]
        for lo,hi,j in zones:
            if a[:,0].max()<lo*100 or a[:,0].min()>hi*100:continue
            cuts=[lo,hi]
            if j==0:
                for x in (102,115):cuts+=list(x+np.linspace(-.74,.74,11))
            cuts.sort()
            verts=[];ind=[]
            for l,r in zip(cuts,cuts[1:]):
                b,faces=split(a,k,0,l*100,r*100)
                if len(faces)==0:continue
                for centre in (102,115):
                    arg=np.clip((b[:,0]/100-centre)/.74,-1,1)*np.pi
                    b[:,2]+=1.2*(1+np.cos(arg))
                    b[:,3]+=.012*np.pi/.74*np.sin(arg)
                x,y=b[:,0],b[:,1]
                b[:,8:11]*=(.96+.037*np.sin(x*.0014+y*.004))[:,None]
                ind.extend(np.array(faces)+len(verts));verts.extend(b)
            if ind:emit(p,t,201+j,201+j,0,verts,ind,([.69,.29,.58,.84,.18][j],0,0,1))
        continue
    if i==74:
        left,faces=split(a,k,6,0,.50);left[:,6]*=2
        emit(p,t,74,tex,0,left,faces,attrs)
        right,faces=split(a,k,6,.5,1.);emit(p,t,207,tex,0,right,faces,attrs)
        continue
    if i==90:
        # Rear camera faces -X. UV decreases with local Y for a mirror-correct view.
        for center,width,uvc,span,zc,hh in [(-91.11,16,.736,.245,132,18.3),(91.78,16,.264,.245,132,18.3),(0,25.7,.5,.386,158.4,6.35)]:
            use=np.abs(a[:,1]-center)<20
            a[use,6]=uvc-(a[use,1]-center)*span/width
            a[use,7]=.495-(a[use,2]-zc)*span*(hh/width)*2.5/hh
        a[:,6:8]=np.clip(a[:,6:8],.005,.995)
    if p<0 and i in (1,2,3,5,9,47,106,107,108,127):
        z=np.maximum(a[:,2],0)
        ao=.74+.26*np.minimum(1,z/400.)
        a[:,8:11]*=ao[:,None]
        if i in (9,47,106,107,108,127):
            a[:,8:11]*=(.68+.26*np.minimum(1,z/1600.))[:,None]*np.array([.88,.97,1.10])
            attrs[:2]=[.20,.34]
    if i in (91,95,99):a[:,8:11]*=1.27
    if i==103:attrs[0]=.76
    emit(p,t,i,tex,mask,a,k,attrs)
assert not f.read(1)
# Low broken plough banks, avoiding intersections, crossings and driveway gaps.
def bank(xt,yt,xe,ye,side):
    length=math.hypot(xe-xt,ye-yt)
    dx,dy=(xe-xt)/length,(ye-yt)/length
    vv=[];ii=[]
    for start in np.arange(6,length-6,21.):
        end=min(length-4,start+rng.uniform(9.,19.5))
        if end<start+3:continue
        base=len(vv)
        nn=int((end-start)/.48)
        for j,u in enumerate(np.linspace(start,end,nn+1)):
            x=xt+dx*u
            gap=min(abs(x-b) for b in (-644,-488,-452,-440,-214,-40,28,165,258))
            env=min(1.,j*.42,(nn-j)*.42,max(0.,(gap-11.)*.32))
            high=env*(.26+.066*math.sin(1.05*u)+.054*math.sin(.53*x)+rng.uniform(-.032,.032))
            width=.57+.13*math.cos(u*.81)+.054*math.cos(u*2.)
            for m,(q,factor) in enumerate([(-1,0),(-.57,.45),(-.17,.92),(.12,1),(.48,.71),(1,0)]):
                v=side*(5.78+q*width+.075*math.sin(.7*u))
                px,py=(xt+dx*u-dy*v),(yt+dy*u+dx*v)
                z=.036+factor*high
                nz=math.cos(q*.93);ny=math.sin(q*.93)*side
                lum=(.42+.47*factor)*rng.uniform(.91,1.)
                vv.append([px*100,py*100,z*100,-dy*ny,dx*ny,nz,px*.52,py*.52,lum*.91,lum*.965,lum])
                if j and m:
                    w=len(vv)-1
                    for tri in ([w-7,w-6,w],[w-7,w,w-1]):ii.append(tri if side<0 else tri[::-1])
    if ii:emit(-1,int(xt)+4200,208,0,0,vv,ii,[.94,0,0,1])
for x,y,u,v,r,ty in edges:
    if ty==1 and 5.4<r<5.6 and abs(x-u)>80 and abs(y)<65:
        for sign in (-1,1):bank(x,y,u,v,sign)
out.seek(8);out.write(struct.pack('<i',count));out.close()
print('Baked',count,'sections')
