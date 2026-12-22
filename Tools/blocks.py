"""Generate original apartment room arrays and tree branch opacity fields for Lenina."""
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from math import sin,cos

out=Path(__file__).resolve().parents[1]/'Import'
rand=np.random.default_rng(5883)
u=rand.uniform

def block(idx,wall):
    a=np.empty((1024,1024,4),'u1')
    y,x=np.mgrid[:128,:128]
    for r in range(8):
        for c in range(8):
            lit=u()<.36
            left,right=(22,105) if idx in (1,3) else (29,98)
            reveal=np.minimum.reduce([x-left,right-x,y-26,95-y])
            rgb=np.zeros((128,128,3))+np.array(wall)*u(.91,1.04)
            rgb+=rand.normal(size=(128,128,1))*4.
            if idx==2:
                # Running-bond masonry between the openings.
                joint=(x+5*(y//5))%11
                rgb[(joint==0)|(y%5==0)]=.63*rgb[(joint==0)|(y%5==0)]+.37*np.array([201.,185.,176.])
            rgb*=1-.14*np.exp(-np.minimum(127-x,127-y)[:,:,None]/2)
            rgb[(x==0)|(y==0)]*=.67
            rgb[(x==2)|(y==2)]*=1.08
            # Recessed reveals, sill and streaks from melted ice.
            rgb[(y>96)&(y<104)&(x>left-1)&(x<right+4)]*=.64
            rgb[reveal>=-1]=[62,65,68]
            rgb[reveal>=1]=[214,217,220] if u()<.75 else [133,126,112]
            rgb[(reveal==2)|(reveal==3)]*=.82
            pane=reveal>4
            cross=rand.choice([.35,.49,.63])
            pane&=abs(x-left-cross*(right-left))>1.8
            if u()<.43:pane&=abs(y-46)>1.3
            contrast=np.clip(1.-(y-33)/101,.29,1.02)
            if lit:
                light=rand.choice([[246.,171.,101.],[249.,212.,164.],[205.,215.,221.],[236.,151.,92.]])
                dim=u(.65,1.02)*np.clip(1.12-(y-30)/106,.45,1.1)
                dim*=1.-.39*np.exp(-((x-rand.integers(30,100))/6.)**2-((y-84)/19.)**2)
            else:
                light=np.array([104.,130.,153.])*u(.66,1.02)
                dim=contrast*(1.+.1*np.cos(x*.17))
            curtain=(x<left+u(7,29))|(x>right-u(6,23))
            dim[curtain]*=.78+.15*np.sin(x[curtain]*1.3)
            if u()<.23:dim[y<rand.integers(46,83)]*=.54
            if u()<.26:dim[(x>52)&(x<88)&(y>73)]*=.42
            dim[(y<37)|(x<left+9)]*=.62
            rgb[pane]=dim[pane,None]*light
            rgb[(x>left-4)&(x<right+4)&(y>=95)&(y<=97)]=[233,239,244]
            sub=a[128*r:128*r+128,128*c:128*c+128]
            sub[:,:,:3]=np.clip(rgb,0,255)
            # Keep albedo even where the emissive mask is nearly zero. Some
            # importers dilate RGB into fully transparent PNG pixels.
            sub[:,:,3]=np.maximum(1,pane*(int(u(138,256)) if lit else 0))
    Image.fromarray(a).save(out/f'T{216+idx}.png')

def branches(pine):
    # Atlas of crossed mesh cards. Each card begins at its bottom centre.
    atlas=Image.new('RGBA',(1024,1024),(56,67,72,0))
    for i in range(4):
        cell=Image.new('RGBA',(512,512),(44,60,54,0) if pine else (91,93,97,0))
        draw=ImageDraw.Draw(cell)
        def branch(x,y,angle,length,radius,order):
            if x<5 or x>507 or y<6:return
            count=12 if order==0 else 8
            snow=u()<(.58 if pine else .19)
            for t in range(count):
                angle+=u(-.16,.16)
                dx=sin(angle);dy=-cos(angle)
                nx=x+dx*length/count;ny=y+dy*length/count
                width=max(1,int(radius*(1.-t/count)))
                if nx<4 or nx>508 or ny<6 or ny>510:return
                draw.line((x,y,nx,ny),(64,56,48,255),width)
                if not pine and (order<2 or snow):
                    draw.line((x,y-1,nx,ny-1),(154,157,157,240),max(1,width//3))
                if pine and order==2:
                    for j in range(14):
                        rad=angle+u(-1.48,1.48)
                        size=u(7,24)
                        ice=snow and u()<.7
                        color=np.array([203,222,230] if ice else [48,78,72])*u(.68,1.08)
                        draw.line((nx,ny,nx+sin(rad)*size,ny-cos(rad)*size),tuple(map(int,color))+(255,),int(u(2,5)))
                if order<(2 if pine else 3) and t>=1:
                    side=(-1)**t
                    extent=length*(1.-.42*t/count)*u(.32,.68)
                    branch(nx,ny,angle+side*u(.48,1.18),extent,radius*.53,order+1)
                x,y=nx,ny
        if pine:
            draw.line((256,510,256,78),(66,60,57,255),9)
            # Natural taper at the tips where the mesh fans outward.
            for h in range(38):
                t=h/38
                cx=256+8*sin(t*8);cy=477-370*t
                side=(-1)**h
                ang=u(.69,1.35)*side
                extent=(1.-t*.82)*u(120,196)
                base=u(.67,1.07)
                patches=rand.choice([.08,.22,.52,.78])
                for step in range(15):
                    ang+=u(-.12,.12)
                    nx=cx+sin(ang)*extent/15;ny=cy-cos(ang)*extent/15
                    draw.line((cx,cy,nx,ny),(52,68,61,255),4)
                    ice=u()<patches
                    for j in range(28):
                        rad=ang+u(-1.65,1.65)
                        length=u(4,28)*(1.55-step*.06)
                        tint=np.array([207,222,230] if ice and j>11 else [43,74,63])*base*u(.7,1.18)
                        draw.line((nx,ny,nx+sin(rad)*length,ny-cos(rad)*length),tuple(map(int,tint))+(255,),int(u(1,5)))
                    cx,cy=nx,ny
            for q in range(15):
                draw.line((256,95,256+u(-18,18),u(20,69)),(64,92,79,255),4)
        else:
            for q in range(2):
                branch(256,510,(q-.5)*.42,u(350,452),8,0)
        atlas.paste(cell,((i%2)*512,(i//2)*512))
    atlas.save(out/('T210.png' if pine else 'T222.png'))

def panels():
    from scipy.ndimage import gaussian_filter
    y,x=np.mgrid[:1024,:1024]
    grain=rand.standard_normal(x.shape)
    metal=rand.uniform(230,246,(8,8))[y//128,x//128]+grain*2.7
    metal+=gaussian_filter(grain,(37,1),mode='wrap')*92.
    metal+=gaussian_filter(grain,(21,23),mode='wrap')*126.
    metal[(y%128<3)|(x%128<3)]*=.53
    metal[(y%128==4)|(x%128==4)]*=1.1
    metal-=np.exp(-(y%128)/11.)*11.
    color=np.stack((metal,metal,metal),axis=2).clip(0,255).astype('u1')
    Image.fromarray(color).save(out/'T224.png')

if __name__=='__main__':
    for i,color in enumerate([(194,198,199),(215,205,186),(172,119,101),(212,197,173)]):
        block(i,color)
    branches(True)
    branches(False)
    panels()
