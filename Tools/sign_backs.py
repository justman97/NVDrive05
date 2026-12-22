"""Append plain metal backs to street-name blades in a copy of the 0.3.1 map."""
import struct,sys
from pathlib import Path
import numpy as np
src=Path(sys.argv[1])
dst=Path(__file__).resolve().parents[1]/'Content/DriveData/Lenina.bin'
assert src.resolve()!=dst.resolve()
blob=bytearray(src.read_bytes())
magic,edges,count=struct.unpack_from('<4sii',blob)
assert magic==b'NVD1'
offset=84+edges*24
extra=bytearray()
added=0
for _ in range(count):
    p,t,i,tex,mask,n,ni,*vals=struct.unpack_from('<7i4f',blob,offset)
    offset+=44
    assert i!=209
    if 128<=i<=135 and p==-1:
        v=np.frombuffer(blob,'<f4',n*11,offset).copy().reshape(-1,11)
        idx=np.frombuffer(blob,'<i4',ni,offset+n*44).copy().reshape(-1,3)
        v[:,:3]-=v[:,3:6]*3.2
        v[:,3:6]*=-1
        v[:,8:]=[.137,.16,.19]
        extra.extend(struct.pack('<7i4f',-1,t,209,-1,0,n,ni,.55,.42,0,1))
        extra.extend(v.tobytes());extra.extend(idx[:,::-1].tobytes())
        added+=1
    offset+=44*n+4*ni
del idx
assert offset==len(blob)
struct.pack_into('<i',blob,8,count+added)
dst.write_bytes(blob+extra)
print('backing sections',added)
