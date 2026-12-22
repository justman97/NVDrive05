"""Offline cross-checks for the renderer data and the Windows entry point."""
from pathlib import Path
import ast, math, wave, re, struct
from collections import Counter
import numpy as np
from PIL import Image
root=Path(__file__).resolve().parents[1]
for script in root.rglob('*.py'):ast.parse(script.read_text('utf-8-sig'))
images=list((root/'Import').glob('*.png'))
waves=list((root/'Import').glob('*.wav'))
assert len(images)+len(waves)==149
for p in images:
    with Image.open(p) as im:im.verify()
for p in waves:
    with wave.open(str(p)) as w:
        assert w.getnchannels()==1 and w.getsampwidth()==2 and w.getframerate()>=24000
        sig=np.frombuffer(w.readframes(w.getnframes()),'<i2').astype(float)/32768.
        assert np.std(sig)>.001 and np.mean(abs(sig)>.999)<.005
zones={201:(55,2000),202:(-95,55),203:(-340,-95),204:(-515,-430),205:(-430,-340)}
with (root/'Content/DriveData/Lenina.bin').open('rb') as f:
    magic,edges,sections=struct.unpack('<4sii',f.read(12))
    assert magic==b'NVD1' and edges==5448 and sections<3000
    piv=np.frombuffer(f.read(72),'<f4').reshape(6,3)
    assert np.allclose(piv[5],[44.9,-36.8,118.7]) and abs(piv[1,0]-piv[3,0]-274.6)<.01
    f.seek(edges*24,1)
    ids=Counter()
    required={83:211,84:212,103:213,106:216,107:217,108:218,127:219,4:210,214:214,215:215,220:220,222:222}
    for _ in range(sections):
        p,t,i,tex,mask,n,ni,*params=struct.unpack('<7i4f',f.read(44))
        ids[i]+=1
        a=np.frombuffer(f.read(44*n),'<f4').reshape(-1,11)
        k=np.frombuffer(f.read(ni*4),'<i4')
        assert np.isfinite(a).all() and k.min()>=0 and k.max()<n and ni%3==0
        if i in required:assert required[i]==tex
        if i in (83,84,103):
            assert min(np.ptp(a[:,6:8],0))>.35
            if i==103:assert np.ptp(a[k.reshape(-1,3),6],1).max()<=.50001
        if i==220:assert p==-1 and mask==0 and np.allclose(np.linalg.norm(a[:,:3],axis=1),460000)
        if i==214:assert p==0 and mask==2 and ni==6
        if i in zones:
            lo,hi=zones[i]
            if i==203 and a[:,0].max()<=-51499.95:lo,hi=-2000,-515
            assert a[:,0].min()>=lo*100-.05 and a[:,0].max()<=hi*100+.05 and tex==i
            assert np.allclose(a[:,8],a[:,9])
            assert a[:,10].min()>=0 and a[:,10].max()<=1
            for cut in {201:[55],202:[-95],203:[],204:[-515,-430],205:[-430,-340]}[i]:
                assert np.all(a[abs(a[:,0]-100*cut)<.05,10]>.9999)
        if i in (90,74):
            assert p==0 and a[:,6:8].min()>=0 and a[:,6:8].max()<=1
    assert ids[74]==1 and ids[90]==1 and ids[207]==1 and ids[208]>1
    assert all(ids[i] for i in zones) and ids[116]==0
    assert ids[209]==sum(ids[i] for i in range(128,136)) and ids[209]>0
    assert ids[220]==ids[214]==1 and ids[223]>0 and ids[224]>0 and all(ids[i] for i in required)
with Image.open(root/'Import/T_Spindrift.png') as im:
    assert im.size==(512,512) and im.mode=='RGBA'
    for tile in np.asarray(im)[:,:,3].reshape(2,256,2,256).transpose(0,2,1,3).reshape(4,256,256):
        assert tile.max()>160 and tile.min()==0 and tile.std()>12
for i in zones:
    with Image.open(root/f'Import/Lane{i-201}_N.png') as im:
        assert im.size==(512,4096) and np.asarray(im)[:,:,:2].std()>1.
    with Image.open(root/f'Import/T{i}.png') as im:
        assert im.size==(512,4096)
        rough=np.asarray(im)[:,:,3].mean()/255
        print('Road',i,'mean roughness',round(rough,3))
s=(root/'Start.bat').read_text('ascii')
assert set(re.findall('goto (\\w+)',s))<=set(re.findall('^:(\\w+)',s,re.M))
assert 'assets05.ok' in s and 'road02' not in s and '-ResX=1920 -ResY=1080' in s
assert 'M_Spindrift.uasset' in s and 'T_Spindrift.uasset' in s
print('Textures',len(images),'sound clips',len(waves),'map sections',sections,'references OK')
