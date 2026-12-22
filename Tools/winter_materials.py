"""Rebuild NVDrive 0.5 shader inputs from seeded scalar fields. Offline only."""
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter, map_coordinates
from PIL import Image

root=Path(__file__).resolve().parents[1]/'Import'
rand=np.random.default_rng(15223)
def sat(x):return np.clip(x,0.,1.)
def save(name,rgb,a=None):
    p=rgb if a is None else np.dstack((rgb,255*sat(a)))
    Image.fromarray(np.uint8(np.clip(p+.5,0,255))).save(root/(name+'.png'),compress_level=5)
def grid(h,w):
    return np.arange(h,dtype='f')[:,None]/h,np.arange(w,dtype='f')[None,:]/w
def field(h,w):
    def make(v,u):
        x=rand.standard_normal((h,w),dtype='f')
        # Scale the periodic source lattice to avoid non-periodic borders.
        if v+u>25:
            ny,nx=max(4,round(h/v)),max(4,round(w/u))
            yy,xx=np.broadcast_arrays(*grid(h,w))
            x=map_coordinates(rand.standard_normal((ny,nx),dtype='f'),(yy*ny,xx*nx),order=3,mode='grid-wrap')
        elif v+u:x=gaussian_filter(x,(v,u),mode='wrap')
        return (x-x.mean())/x.std()
    return make
def normal(z,sx,sy):
    dx=(np.roll(z,1,1)-np.roll(z,-1,1))*sx
    dy=(np.roll(z,1,0)-np.roll(z,-1,0))*sy
    n=np.stack((dx,dy,np.ones_like(z)),2)
    return 127.5+127.5*n/np.maximum(np.linalg.norm(n,axis=2,keepdims=True),.001)
def roads():
    # 3.66 m by 34 m, 2 staggered compressed wheel paths. z in millimetres.
    h,w=4096,512
    v,u=grid(h,w)
    noise=field(h,w)
    dust=noise(0,0); chip=noise(.81,.8); rocks=noise(2.2,1.7)
    crust=noise(9,4); slush=noise(36,4); scrape=noise(132,1.52)
    melt=noise(245,44); cover=noise(84,23); broad=noise(450,103)
    centre=.032*np.sin(6.283*v)+.016*np.cos(18.85*v)+.004*slush+.003*crust
    rut=0; lip=0; rib=0
    for pos,drift in ((.281,.009),(.719,-.008)):
        dx=u-pos+centre+drift*np.cos(v*12.566+.35)
        rut+=np.exp(-(dx/.076)**4)
        lip+=np.exp(-((abs(dx)-.093)/.024)**2)
        rib+=np.cos((dx+.0006*rocks)*285.)*.5+.5
    rut=sat(rut)
    edge=np.abs(2*u-1)**5
    hashmark=np.sin(2*np.pi*(v*398.+np.abs((u-.5)*8+centre*4)+.065*slush))
    tread=rut*sat(.45+.4*scrape+.32*slush)*sat(.55*hashmark+.17)
    for j in range(5):
        freeze=j==4
        amount=[-.9,-.22,.54,1.00,.16][j]
        snow=sat(amount+.23*edge+.09*cover+.084*slush+.049*rocks+.071*crust+
                 .04*chip+.05*scrape+.067*broad+.16*lip-[0,.18,.43,.30,.21][j]*rut-.106*tread)
        if j==0:snow*=0.
        liquid=sat([-.5,.71,.18,-.34,.72][j]+.19*melt+.095*scrape+.18*rut+.075*slush-.55*snow)
        gravel=5.1*chip+4.4*dust+3.1*rocks+2.7*crust+3.7*broad+4.3*cover
        tar=75+gravel+3.6*scrape-7*rut+1.6*lip-28*liquid
        if freeze:tar=109+9*cover+6*broad+7*melt+2.5*chip-14*liquid-8*rut
        powder=209+3*dust+4*rocks+4.3*slush+5*cover+4*crust+4*lip-9*rut-14*tread
        grey=tar*(1-snow)+powder*snow
        rgb=np.stack((grey*.964,grey,grey*1.029),2)
        if freeze:rgb+=(1.-snow[:,:,None])*np.array([-9.,0.,11.],dtype='f')
        rough=sat(.743+.04*chip+.018*crust+.05*cover-.51*liquid-.037*rut)
        if freeze:rough=.205+.039*rocks+.046*cover-.073*liquid
        rough=sat(rough*(1.-snow)+snow*(.866+.019*chip+.032*crust-.11*rut))
        z=(.46*chip+.53*rocks+.13*dust+.32*cover+.3*crust)*(1-.73*liquid)
        z+=snow*(.78*rocks+1.48*crust+1.55*slush+2.19*cover+1.25*scrape+2.9*lip-4.1*rut-1.6*tread)
        if j==3:z+=5.5*snow-4.3*rut+2.45*lip
        if freeze:z+=.42*slush+.31*cover
        save('T%d'%(201+j),rgb,rough)
        save('Lane%d_N'%j,normal(z,.057,.048))
        print('road',j,round(float(rough.mean()),3),flush=True)

def vehicle():
    # Longitudinal UV along each side, second coordinate runs from roof to sill.
    h,w=512,1024
    v,u=grid(h,w)
    noise=field(h,w)
    film=noise(5,16);salt=noise(.71,1.2);dot=noise(0,0)
    drips=noise(16,1.4);dirt=noise(22,51)
    scatter=sat((salt+dot*.7-1.68)*.83)
    mud=sat((v-.59)*2.65+.175*dirt+.074*film+.13*drips)
    arches=0
    for center in [.245,.84]:
        r=np.sqrt(((u-center)*2.70)**2+(v-.813)**2)
        arches+=np.exp(-((r-.282)/.105)**2)*sat((v-.44)*4)
    haze=sat((.28*mud+.34*arches)*(.55+.16*film+.14*drips+scatter*1.3)+scatter*sat(2*v-1.02)*.32)
    varnish=1.5*dot+.5*film
    shell=np.stack([20.+varnish,24.+varnish,29.+varnish],2)
    shell=shell*(1-haze[:,:,None])+haze[:,:,None]*np.array([161.,155.,144.])
    save('T211',shell,.137+.017*film+.608*haze)
    # Glazing. Keep the centre clear. Thin salt deposits by the weather seals.
    border=sat((abs(2*v-1)-.69)*3.2)
    fog=sat(.06+.36*border+.08*scatter+border*(.15*drips+.1*film)+.02*dot)
    glass=np.stack([40+70*fog,58+75*fog,73+77*fog],2)
    save('T212',glass,.23+.65*fog)
    h,w=512,1024
    y,x=grid(h,w)
    noise=field(h,w)
    crumb=noise(1,1)
    sipe=np.abs(np.sin(64*np.pi*x+6*np.abs(y-.5)+.02*crumb))
    lug=sat((sipe-.34)*8)*sat((.347-np.abs(y-.5))*27.)
    channel=sat((.117-abs(abs(2*y-1)-.32))*32.)
    salt=noise(2.7,7.4)
    packed=sat((.54+.28*salt+.21*crumb-.72*lug)*.74)*sat((.36-abs(y-.5))*28.)
    rubber=35.+4*crumb+3*salt+6*lug+64*packed-5*channel
    save('T213',np.stack([rubber*.95,rubber,rubber*1.055],2),.68+.13*lug+.023*crumb)
    save('Rubber_N',normal(4*lug-2*channel+.3*crumb,.14,.12))
    h,w=256,512
    v,u=grid(h,w)
    cloud=field(h,w)(6,6)
    silhouette=np.exp(-((2*u-1)/.82)**4-((2*v-1)/.73)**4)
    for cx in [.227,.778]:
        for cy in [.233,.767]:
            silhouette+=1.2*np.exp(-((u-cx)/.102)**2-((v-cy)/.082)**2)
    save('T214',np.full((h,w,3),255.),sat(silhouette*.72)*sat((1-abs(2*u-1))*6)*sat((1-abs(2*v-1))*5))
    lamp=np.exp(-10*((u*2-1)**2+(v*2-1)**2))*.39+np.exp(-74*((u*2-1)**2+(v*2-1)**2))*.46
    save('T215',np.full((h,w,3),255.),lamp)
def skies():
    # Spherical projection of a layer of wind-sheared stratus above low sun.
    h,w=512,2048
    v,u=grid(h,w)
    az=(u*2-1)*np.pi
    el=(1.-v)*1.62-.049
    alt=np.maximum(.023,np.sin(el))
    X=np.cos(el)*np.cos(az);Y=np.cos(el)*np.sin(az)
    def fbm(dx=0.,dy=0.):
        total=0.
        for scale,gain in ((3.,.56),(6.,.32),(15.,.19),(37.,.11),(82.,.059),(178.,.031),(347.,.017)):
            total+=gain*map_coordinates(rand.standard_normal((256,256),dtype='f'),
                   ((X/(alt+.12)+dx)*scale,(Y/(alt+.12)+dy)*scale*.64),order=1,mode='grid-wrap')
        return total
    clouds=fbm()
    for q in (0,1):
        sun=.113 if q else .296
        d=np.clip((X*np.cos(4.154)+Y*np.sin(4.154))*np.cos(sun)+np.sin(el)*np.sin(sun),-1,1)
        mu=(alt**.54)[:,:,None]
        zen=np.array([35,62,107] if q else [62,121,181])
        horizon=np.array([170,182,208] if q else [215,228,237])
        air=(horizon*(1-mu)+zen*mu)
        glow=(sat(d)**8)[:,:,None]
        air=air+glow*([61.,28.,5.] if q else [51.,37.,24.])
        overcast=sat((clouds+.135)*1.75)*sat(alt*12)
        light=sat(.46-.51*clouds+.14*(clouds-np.roll(clouds,6,0))+.36*sat(d)**4)
        haze=(1-light[:,:,None])*np.array([57,72,99] if q else [128,152,172])+light[:,:,None]*np.array([187,176,168] if q else [242,240,234])
        sky=air*(1-overcast[:,:,None])+haze*overcast[:,:,None]
        rgb=sky+np.exp((d-1)*485)[:,:,None]*np.array([90.,75.,56.])
        save('T%d'%(220+q),rgb)
if __name__=='__main__':
    vehicle()
    skies()
    roads()
