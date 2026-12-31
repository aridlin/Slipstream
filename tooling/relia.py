"""Pack the original Relia.glb with NumPy and FFmpeg for the room and extraction."""
import json,struct,numpy as np
from pathlib import Path
import sys
src=Path(sys.argv[1])
with open(src,"rb") as f:
 n=struct.unpack("<I",f.read(16)[12:16])[0];f.read(4);d=json.loads(f.read(n));f.read(8);raw=f.read()
def read(i):
 a=d['accessors'][i];v=d['bufferViews'][a['bufferView']];off=a.get('byteOffset',0)+v.get('byteOffset',0);c=a['count'];t={5121:'u1',5123:'u2',5125:'u4',5126:'f4'}[a['componentType']];N={"SCALAR":1,"VEC3":3,"VEC4":4,"VEC2":2,"MAT4":16}[a['type']]
 return np.frombuffer(raw,t,count=c*N,offset=off).reshape(c,N)

Path('work/room').mkdir(parents=True,exist_ok=True)
for n,t in enumerate(d['images']):
 v=d["bufferViews"][t["bufferView"]];start=v["byteOffset"];Path("work/room/map%d.png"%n).write_bytes(raw[start:start+v["byteLength"]])

import lzma,subprocess
v=np.dtype([('pos','i2',(3,)),('normal','i1',(3,)),('style','i1'),('joint','u1',(2,)),('weight','u1'),('reserved','u1'),('uv','u2',(2,)),('morph','i2',(3,))])
assert v.itemsize==24
chunks=[]; inds=[]; n=0
for i,mesh in enumerate(d["meshes"]):
    f=mesh["primitives"][0]; at=f["attributes"]; p=read(at['POSITION']); count=len(p)
    b=np.zeros(count,dtype=v); b['pos']=np.rint(p*6000); b['normal']=np.rint(read(at['NORMAL'])*127); b['style']=f['material']
    b['joint']=read(at['JOINTS_0'])[:,:2]
    w=read(at['WEIGHTS_0']); assert np.max(abs(w[:,:2].sum(1)-1))<.001
    b['weight']=np.rint(w[:,0]*255)
    if 'TEXCOORD_0' in at and i in (11,12,13):
        b['uv']=np.rint(read(at['TEXCOORD_0'])*65535)
        target=f['targets'][0]['POSITION']
        if 'sparse' in d['accessors'][target]:
            s=d['accessors'][target]['sparse']; k=s['count']
            off=lambda t: d['bufferViews'][s[t]['bufferView']]['byteOffset']
            ii=np.frombuffer(raw,'u2',k,off('indices'));x=np.frombuffer(raw,'f4',k*3,off('values')).reshape(k,3)
            b['morph'][ii]=np.rint(x*30000)
        else:
            b['morph']=np.rint(read(target)*30000)
    inds.append((read(f['indices'])+n).astype('u2')); chunks.append(b);n+=count
ib=np.concatenate(inds)
bind=read(d['skins'][0]['inverseBindMatrices'])
joints=np.array([np.linalg.inv(m.reshape(4,4).T)[:3,3] for m in bind],dtype='f4')
assert joints.shape==(40,3) and n<65536
raw=struct.pack('II',n,len(ib))+joints.tobytes()+np.concatenate(chunks).tobytes()+ib.tobytes()
for i in range(3):
    pixels=subprocess.check_output(['ffmpeg','-loglevel','error','-i','work/room/map%d.png'%i,'-vf','scale=768:768:flags=area','-f','rawvideo','-pix_fmt','rgb24','-'])
    assert len(pixels)==768*768*3
    raw+=pixels
asset=struct.pack('<I',len(raw))+lzma.compress(raw,preset=5)
Path("assets/aurelia.xz").write_bytes(asset)
print('vertices, indices, bytes, packed',n,len(ib),len(raw),len(asset))
