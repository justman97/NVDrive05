"""Periodic tangent normal fields in DirectX convention, from numerical height data."""
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter
from PIL import Image
root=Path(__file__).resolve().parents[1]/'Import'
rng=np.random.default_rng(2026)
def noise(s):
    f=gaussian_filter(rng.standard_normal((512,512)),s,mode='wrap')
    return f/f.std()
def bake(z,scale,name):
    dx=(np.roll(z,1,1)-np.roll(z,-1,1))*scale
    dy=(np.roll(z,1,0)-np.roll(z,-1,0))*scale
    n=np.stack((dx,dy,np.ones_like(z)),axis=-1)
    n=n/np.linalg.norm(n,axis=-1,keepdims=True)
    Image.fromarray(np.round(127.5+127.5*n).astype('uint8')).save(root/(name+'.png'))
bake(.43*noise(.51)+.91*noise(1.7)+.63*noise(6.),.099,'Pavement_N')
bake(.38*noise(.55)+np.tanh(.94*noise(1.8))+.58*noise(3.2),.16,'Nappa_N')
bake(.2*noise(.58)+.7*noise(2.6)+2.4*noise(11.)+.7*noise(4.4),.117,'Frost_N')
