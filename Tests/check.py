from pathlib import Path
import struct,json,wave,ast
base=Path(__file__).resolve().parents[1]
json.loads((base/'NVDrive.uproject').read_text())
ast.parse((base/'Import/prepare.py').read_text())
with open(base/'Content/DriveData/Lenina.bin','rb') as f:
    magic,edges,sections=struct.unpack('<4sii',f.read(12))
    assert magic==b'NVD1'
    f.seek(72+24*edges,1)
    parts=set()
    tris=0
    for _ in range(sections):
        p,t,i,tex,mask,n,ni,*vals=struct.unpack('<7i4f',f.read(44))
        parts.add(p)
        assert 0<=mask<=2 and ni%3==0
        assert (base/'Import'/f'T{tex if tex>=0 else 999}.png').read_bytes()[:8]==b'\x89PNG\r\n\x1a\n'
        f.seek(n*44,1)
        idx=struct.unpack('<%di'%ni,f.read(ni*4))
        assert min(idx)>=0 and max(idx)<n
        tris+=ni//3
    assert not f.read(1) and parts==set(range(-1,6))
    print(edges,'edges',sections,'sections',tris,'triangles')
for i in list(range(12))+[None]:
    path=base/'Import'/('Ignition.wav' if i is None else f'V8_{i}.wav')
    with wave.open(str(path),'rb') as wav:assert wav.getnchannels()==1 and wav.getnframes()>0 and wav.getsampwidth()==2
print('Audio and textures OK')
