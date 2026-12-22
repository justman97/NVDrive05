"""Generate the four opacity functions used by the single spindrift material."""
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter
from PIL import Image
rng=np.random.default_rng(411)
n=256
y,x=np.mgrid[-1:1:complex(n),-1:1:complex(n)]
def band(scale):
    v=gaussian_filter(rng.normal(size=x.shape),scale,mode='wrap')
    return v/v.std()
def clip(v):
    return np.clip(v,0.,1.)
r=np.hypot(x,y)
fuzz=.38*band(24)+.24*band(9)+.13*band(3)+.08*band(1)
plume=clip(1.09-r*1.14)**1.62*clip(.87+.74*fuzz)*1.32
flake=np.exp(-5.6*r*r)*clip(4.4-5*r)
chip=clip(2.85-5.6*np.hypot(x,y*.98)+1.02*fuzz)*clip(6.-7*r)
for a,b,c in ((.42,.45,.17),(-.32,.37,.31),(-.46,-.44,.17),(.61,-.3,.14)):
    chip=np.maximum(chip,clip(1.6-1.6*np.hypot(x-a,y-b)/c))
# Peripheral fragments move as a group inside each small billboard.
for j in range(13):
    phi=rng.uniform(-np.pi,np.pi)
    dist=rng.uniform(.51,.83)
    a,b=np.cos(phi)*dist,np.sin(phi)*dist
    chip=np.maximum(chip,clip(1.48-1.6*np.hypot(x-a,y-b)/rng.uniform(.042,.13)))
grooves=np.cos(18*y+6*abs(x)+.25*fuzz)
tread=clip(8.-10*abs(x+.014*fuzz))*clip(9.-9.5*abs(y))
tread*=clip(.62+.16*grooves+.115*band(2.4)+.065*band(.55)+.13*np.cos(21*x))
atlas=np.block([[plume,chip],[flake,tread]])
im=np.ones((n*2,n*2,4),dtype=np.uint8)*255
im[:,:,3]=(255*clip(atlas)).round().astype(np.uint8)
Image.fromarray(im).save(Path(__file__).resolve().parents[1]/'Import/T_Spindrift.png')
