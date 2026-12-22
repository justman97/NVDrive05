"""Rebuild 0.5 mesh from the archived 0.4 NVD1 file. Units are centimetres.
Requires numpy, embreex, scipy. No generator runs on the game thread."""
import numpy as np
from pathlib import Path
import sys,struct,hashlib
from embreex import rtcore_scene
from embreex.mesh_construction import TriangleMesh
from scipy.spatial import cKDTree
from collections import defaultdict
from math import cos,sin,pi

root=Path(__file__).resolve().parents[1]
src=Path(sys.argv[1])
assert hashlib.sha256(src.read_bytes()).hexdigest()=='c41da3b39e3baeafb58bd870be68fe4f105c471f12b94385278917c199d52414'
items=[]
with src.open('rb') as f:
    m,ne,ns=struct.unpack('<4sii',f.read(12))
    prefix=f.read(ne*24+72)
    piv=np.frombuffer(prefix[:72],'<f4').reshape(6,3).copy()
    piv[5,2]-=3.7
    for _ in range(ns):
        desc=list(struct.unpack('<7i4f',f.read(44)))
        n,k=desc[5:7]
        a=np.frombuffer(f.read(n*44),'<f4').reshape(n,11).copy()
        ix=np.frombuffer(f.read(k*4),'<i4').reshape(-1,3)
        items.append([desc,a,ix])
    assert not f.read(1)

def occlusion(tris,points,normals,nr,length,eps):
    scene=rtcore_scene.EmbreeScene()
    mesh=TriangleMesh(scene,np.ascontiguousarray(tris,dtype='f'))
    origins=np.ascontiguousarray(points+normals*eps,dtype='f')
    occ=np.zeros(len(points))
    count=np.zeros_like(occ)
    for j in range(nr):
        z=(j+.5)/nr
        phase=j*2.39996323
        d=np.array([cos(phase)*(1-z*z)**.5,sin(phase)*(1-z*z)**.5,z],dtype='f')
        w=(normals*d).sum(1)
        dirs=np.where(w[:,None]<0,-d,d)
        dist=scene.run(origins,dirs,query='DISTANCE')
        occ+=np.exp(-dist/length)*abs(w)
        count+=abs(w)
    return occ/np.maximum(count,.0001)

def car():
    selection=[];tri=[];samp=[]
    for item in items:
        desc,a,ix=item
        part,_,i=desc[:3]
        if part<0:continue
        x,y,z=a[:,:3].T
        if i in (83,84,103):
            desc[3]={83:211,84:212,103:213}[i]
            a[:,8:]=.96
            if i==83:
                a[:,6]=(x+238.2)/460.3
                a[:,7]=(186.6-z)/170.
                desc[7:9]=[.16,.27]
            elif i==84:
                a[:,6]=np.where(abs(a[:,3])>.66,(y+81)/164,(x+206)/306)
                a[:,7]=(180-z)/63
                desc[7]=.08
            else:
                a[:,6]=.5+np.arctan2(z if part else z-107.53,x if part else y-5.16)/(2*pi)
                a[:,7]=.5+(y if part else x+222.39)/28.
                # Duplicate the low-U side of the wrap, only for seam faces.
                seam=np.ptp(a[ix,6],axis=1)>.5
                ix=ix.copy()
                selected=seam[:,None] & (a[ix,6]<.5)
                extra=a[ix[selected]].copy()
                extra[:,6]+=1
                ix[selected]=np.arange(len(extra))+len(a)
                a=np.vstack((a,extra))
                item[1:]=[a,ix]
        if desc[4]==0:tri.append(a[ix,:3]+piv[part])
        if i in (73,76,83,85,89,91,92,93,94,95,99,103):
            selection.append(a)
            samp.append(np.column_stack((a[:,:3]+piv[part],a[:,3:6])))
    samples=np.vstack(samp)
    shade=occlusion(np.vstack(tri),samples[:,:3],samples[:,3:],24,26,.42)
    q=0
    for a in selection:
        a[:,8:]*=(1.-.62*shade[q:q+len(a),None])
        q+=len(a)
    print('vehicle AO',q,shade.mean())

def ground():
    # Subdivide only near the street. Average sky visibility is baked into
    # existing colour channels so that no AO texture or pass is needed.
    solids=[];selected=[]
    for item in items:
        desc,a,ix=item
        part,tile,i,tex,mask=desc[:5]
        if part>=0 or mask!=0:continue
        if i not in (0,61,63,117,118,201,202,203,204,205):
            if i!=208:solids.append(a[ix,:3])
            continue
        v=a[ix]
        done=[]
        for depth in range(19):
            s=v[:,:,:2]
            length=np.sum((np.roll(s,-1,axis=1)-s)**2,axis=2)
            near=np.min(abs(s[:,:,1]+s[:,:,0]*.06),axis=1)<6000
            limit=np.where(near,570. if i==0 else 520.,1650.)
            # Retain denser sampling only where road material actually fades.
            if 201<=i<=205:
                for cut in (-515,-430,-340,-95,55):
                    touching=np.min(abs(s[:,:,0]-cut*100),axis=1)<860.
                    limit=np.where(touching & near,235.,limit)
            split=(length.max(1)>limit**2)&(depth<18)
            done.append(v[~split])
            if not split.any():break
            v=v[split];longest=length[split].argmax(1)
            plane=v[np.arange(len(v))[:,None],(longest[:,None]+np.arange(3))%3]
            half=(plane[:,0]+plane[:,1])*.5
            left=plane.copy()
            left[:,1]=half;plane[:,0]=half
            v=np.vstack((left,plane))
        pts=np.vstack(done).reshape(-1,11)
        a,order=np.unique(pts,axis=0,return_inverse=True)
        item[1:]=[a,order.reshape(-1,3)]
        selected.append(a)
    a=np.vstack(selected)
    shade=occlusion(np.vstack(solids),a[:,:3],np.tile(np.array([[0,0,1]],'f'),(len(a),1)),24,525,21.)
    q=0
    for a in selected:
        a[:,8:]*=1.-.72*shade[q:q+len(a),None]
        q+=len(a)
    print('street AO',q,shade.mean())

groups=defaultdict(list)
def quad(tile,i,coords,normal,tint,uv=((0,1),(1,1),(1,0),(0,0))):
    v=np.empty((4,11),'f')
    v[:,:3]=coords
    v[:,3:6]=normal
    v[:,6:8]=uv
    v[:,8:]=tint
    groups[tile,i].append(v)

def add(i,tile,tex,mask,a,ix,part=-1,params=(.68,0,0,1)):
    items.append([[part,tile,i,tex,mask,len(a),ix.size,*params],a,ix])

def dome():
    n,m=128,36
    v,u=np.mgrid[0:m+1,0:n+1]
    az=(u/n*2-1)*pi;alt=(1-v/m)*1.62-.049
    d=np.stack([np.cos(az)*np.cos(alt),np.sin(az)*np.cos(alt),np.sin(alt)],2).reshape(-1,3)
    a=np.column_stack([d*460000,-d,u.ravel()/n,np.clip(v.ravel()/m,.002,.998),np.ones_like(d)])
    base=(v[:-1,:-1]*(n+1)+u[:-1,:-1]).reshape(-1,1)
    ix=(base+np.array([0,1,n+1,n+1,1,n+2])).reshape(-1,3)
    add(220,99000,220,0,a,ix,params=(1,0,1,1))

def sills(tile,a,ix,style):
    seen=set()
    for tri in a[ix]:
        normal=tri[0,3:6]
        if abs(normal[2])>.08 or np.min(abs(tri[:,1]+tri[:,0]*.06))>12000:continue
        uv=tri[:,6:8]*8
        mat=uv[1:]-uv[0]
        if abs(np.linalg.det(mat))<1e-4:continue
        inv=np.linalg.inv(mat)
        dx,dy=inv@(tri[1:,:3]-tri[0,:3])
        if not (140<np.linalg.norm(dx)<700 and -460<dy[2]<-175):continue
        x,y=np.floor(uv.min(0)).astype(int)
        w,h=np.ceil(uv.max(0)).astype(int)
        for r in range(y,h):
            for c in range(x,w):
                b=(np.array([c+.5,r+.755])-uv[0])@inv
                if b.min()<-1e-5 or b.sum()>1.00001:continue
                centre=tri[0,:3]+b@(tri[1:,:3]-tri[0,:3])
                pt=tuple(centre.round(1))
                if pt in seen:continue
                seen.add(pt)
                edge=dx*(.345 if style in (1,3) else .286)
                L,R=centre-edge,centre+edge
                step=normal*17
                height=np.array([0,0,7.])
                quad(tile,223,[L,R,R+step,L+step],(0,0,1),(.85,.91,.98))
                quad(tile,223,[L+step,R+step,R+step-height,L+step-height],normal,(.34,.4,.48))
                quad(tile,223,[L+step-height,R+step-height,R-height,L-height],(0,0,-1),(.19,.21,.23))

def crowns(tile,a):
    pts=a[(abs(a[:,8]-.521)<.003)&(a[:,2]>=499),:3]
    if not len(pts):return
    tree=cKDTree(pts)
    remaining=set(range(len(pts)))
    while remaining:
        seed=pts[min(remaining)]
        cluster=tree.query_ball_point(seed,35.)
        remaining.difference_update(cluster)
        if len(cluster)<6:continue
        tip=pts[cluster].mean(0)
        h=tip[2]
        for j in range(10):
            angle=2.4*j+float(seed[0])*.18
            start=tip.copy()
            start[2]=h*(.36+.056*j)
            wide=np.array([-sin(angle),cos(angle),0])*h*rand.uniform(.14,.215)
            end=start+h*np.array([cos(angle)*.23,sin(angle)*.23,rand.uniform(.26,.41)])*(1.-.05*j)
            normal=np.array([cos(angle),sin(angle),.25])/1.030776
            offset=np.array([j%2,(j//2)%2])*.5
            uv=np.array([[.003,.497],[.497,.497],[.497,.003],[.003,.003]])+offset
            quad(tile,222,[start-wide,start+wide,end+wide,end-wide],normal,(.82,.83,.85),uv)

def lamps(tile,a):
    pts=a[(abs(a[:,2]-1088.7)<.1)&(abs(a[:,1]+.06*a[:,0])<1050.),:3]
    if not len(pts):return
    tree=cKDTree(pts)
    left=set(range(len(pts)))
    while left:
        cluster=tree.query_ball_point(pts[min(left)],130.)
        left.difference_update(cluster)
        c=pts[cluster].mean(0)-[0,0,6]
        Z=np.array([0,0,142])
        for N,W in [((1,0,0),np.array([0,142,0])),((0,1,0),np.array([142,0,0]))]:
            quad(tile,215,[c-W-Z,c+W-Z,c+W+Z,c-W+Z],N,(1.,.51,.19))

rand=np.random.default_rng(503)
def cladding():
    # Split off tall solid walls from shared prop sections. Preserve every
    # original triangle and its winding. UV projection in physical units.
    for item in list(items):
        desc,a,ix=item
        if desc[0]!=-1 or desc[2]!=5:continue
        faces=a[ix]
        height=np.ptp(faces[:,:,2],axis=1)
        breadth=np.linalg.norm(np.ptp(faces[:,:,:2],axis=1),axis=1)
        ok=(np.max(abs(faces[:,:,5]),axis=1)<.05)&(height>215)&(breadth>170)
        if not ok.any():continue
        walls=faces[ok].reshape(-1,11)
        x,y,z,nx,ny=walls[:,:5].T
        walls[:,6]=(x*ny-y*nx)/805.
        walls[:,7]=-z/576.
        walls[:,8:]*=(.78+.22*np.clip(z/640.,0,1))[:,None]
        add(224,desc[1],224,0,walls,np.arange(len(walls)).reshape(-1,3),params=(.59,.055,0,1))
        if ok.all():items.remove(item)
        else:
            ids,idx=np.unique(ix[~ok],return_inverse=True)
            item[1:]=[a[ids],idx.reshape(-1,3)]

def fill_firs(item):
    desc,a,ix=item
    # Keep the trunk. Offset a smaller group of existing needle sprays to
    # break the planar upper canopy. Source cards share a UV seam at v=.497.
    tri=a[ix]
    cards=tri[np.ptp(tri[:,:,6],axis=1)>.46].copy()
    if not len(cards):return
    # Use one pivot on the inner edge for the entire pair of triangles.
    if len(cards)%2:return
    cards=cards.reshape(-1,6,11)
    if not np.allclose(cards[:,0,:3],cards[:,3,:3],atol=.05):return
    pivot=cards[:,0:1,:3]
    rel=cards[:,:,:3]-pivot
    x,y,z=rel.transpose(2,0,1)
    angle=rand.uniform(.46,.93,(len(cards),1))
    added=np.stack([(x*np.cos(angle)-y*np.sin(angle))*.89,
                    (x*np.sin(angle)+y*np.cos(angle))*.89,
                    z*.78+rand.uniform(-18,20,(len(cards),1))],axis=2)
    cards[:,:,:3]=pivot+added
    nx=cards[:,:,3].copy();ny=cards[:,:,4].copy()
    cards[:,:,3]=nx*np.cos(angle)-ny*np.sin(angle)
    cards[:,:,4]=nx*np.sin(angle)+ny*np.cos(angle)
    cards[:,:,8:]*=.86
    b=cards.reshape(-1,11)
    item[1:]=[np.vstack([a,b]),np.vstack([ix,len(a)+np.arange(len(b)).reshape(-1,3)])]

def transition(i,a):
    # R still contains the original monochrome terrain illumination. B stores
    # a blend factor, continuous at the simulator's fixed surface boundaries.
    x,y=a[:,:2].T*.01
    a[:,10]=0
    for boundary in {201:[55],202:[-95],203:[],204:[-515,-430],205:[-430,-340]}[i]:
        fade=np.clip(1.-abs(x-boundary)/(6.5+1.25*np.sin(y*1.1)+.72*np.sin(x*.98-y*.39)),0.,1.)
        a[:,10]=np.maximum(a[:,10],fade*fade*(3.-2.*fade))

def finish():
    for item in items:
        desc,a,ix=item
        part,tile,i=desc[:3]
        if part!=-1:continue
        if i in (106,107,108,127):
            variant=(106,107,108,127).index(i)
            desc[3]=216+variant
            a[:,8:]=np.clip(.46+.62*a[:,8:],.42,1.)
            sills(tile,a,ix,variant)
        if i==4:
            desc[3]=210
            fill_firs(item)
        if i==5: crowns(tile,a)
        if i==8: lamps(tile,a)
        if 201<=i<=205:
            a[:,7]*=.5
            transition(i,a)
    quad(0,214,[(-262,-151,3.),(240,-151,3.),(240,151,3.),(-262,151,3.)],
         (0,0,1),(.003,.005,.009),[(0,0),(1,0),(1,1),(0,1)])
    for (tile,i),vs in groups.items():
        ix=(np.arange(len(vs))[:,None]*4+np.array([0,1,2,2,3,0])).reshape(-1,3)
        a=np.vstack(vs)
        if i==214:add(i,tile,i,2,a,ix,0,(1,0,0,.81))
        if i==215:add(i,tile,i,2,a,ix,-1,(1,0,0,1))
        if i==222:add(i,tile,i,1,a,ix)
        if i==223:add(i,tile,-1,0,a,ix)
    print('quads by material',{i:sum(len(l) for (t,j),l in groups.items() if j==i) for i in [214,215,222,223]})
    cladding()
    dome()
    with (root/'Content/DriveData/Lenina.bin').open('wb') as f:
        f.write(struct.pack('<4sii',m,ne,len(items)))
        f.write(prefix)
        for desc,a,ix in items:
            desc[5:7]=[len(a),ix.size]
            f.write(struct.pack('<7i4f',*desc))
            f.write(a.astype('<f4').tobytes())
            f.write(ix.astype('<i4').tobytes())
if __name__=='__main__':
    car()
    ground()
    finish()
