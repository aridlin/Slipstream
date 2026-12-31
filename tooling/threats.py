"""Rebake the three CC BY 3.0 models listed in assets/THREATS.txt (Python 3 + NumPy)."""
from pathlib import Path
import hashlib
import json
import math
import struct
import urllib.request

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
CACHE = ROOT / "work" / "threat"
SOURCES = {
    "drone": ("4eb88feb-cb2d-46c3-980d-3e704868361c", "bc9f0d765e0fdb838a9baf26b472f955a11bb2509a3337e918054241b134638d"),
    "predator": ("9300e238-949c-40b3-8f59-5138b7785230", "b267a49e0b05c3e7323015291094f20d387a05f40d686880bd9031c28572dca7"),
    "missile": ("908a29de-a70c-467a-ad90-0348e0a5e1cb", "b85940e2882924f882aefd6e9b11c1b5186f4768ae325d08c033152d4a1cf033"),
}


def source(key):
    """Read the fixed, untransformed indexed mesh primitives in these particular GLBs."""
    uuid, digest = SOURCES[key]
    path = CACHE / (key + ".glb")
    if path.exists():
        data = path.read_bytes()
    else:
        with urllib.request.urlopen(f"https://static.poly.pizza/{uuid}.glb", timeout=20) as f:
            data = f.read(500000)
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"Unexpected source asset for {key}")
    if not path.exists():
        CACHE.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    length = struct.unpack_from("<I", data, 12)[0]
    doc = json.loads(data[20:20+length])
    buf = memoryview(data)[28+length:]

    def accessor(index):
        a = doc["accessors"][index]
        view = doc["bufferViews"][a["bufferView"]]
        dtype = {5123: "<u2", 5125: "<u4", 5126: "<f4"}[a["componentType"]]
        dim = {"VEC3": 3, "VEC2": 2, "SCALAR": 1}[a["type"]]
        offset = view.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(buf, dtype, a["count"] * dim, offset).reshape(-1, dim)

    models = []
    for mesh in doc["meshes"]:
        p = mesh["primitives"][0]
        ids = accessor(p["indices"]).reshape(-1, 3)
        pos = accessor(p["attributes"]["POSITION"])[ids].astype(float)
        models.append(pos)
    return models

class Mesh:
    def __init__(self):
        self.rows = []

    def tri(self, p, tone, shade=.34, pattern=5):
        a,b,c = np.asarray(p)
        n = np.cross(b-a,c-a)
        length = np.linalg.norm(n)
        if length < 1e-10:
            return
        n /= length
        for v in p:
            self.rows.append((*v,*n,tone,pattern,shade))

    def quad(self, a, b, c, d, *ink):
        self.tri((a,b,c), *ink)
        self.tri((a,c,d), *ink)

    def lathe(self, center, rings, segments=16):
        # z, radius, tone of band starting here. Rings of zero radius close the ends.
        def point(ring, j):
            z, r = ring[:2]
            a = math.tau*j/segments
            return center + np.array([r*math.cos(a),r*math.sin(a),z])
        for a,b in zip(rings,rings[1:]):
            for j in range(segments):
                self.quad(point(a,j),point(a,j+1),point(b,j+1),point(b,j),a[2],.22,4)

    def panel(self, xyz, whd, tone, shade=.18):
        c = np.array(xyz)
        axes = np.diag(np.multiply(whd,.5))
        for side in (-1,1):
            for i,axis in enumerate(axes):
                m = c + side*axis
                u,v = axes[(i+1)%3], axes[(i+2)%3]
                self.quad(m-u-v,m+u-v,m+u+v,m-u+v,tone,shade,4)

    def write(self, f):
        xyz = np.asarray(self.rows, dtype="<f4")
        assert 0 < len(xyz) <= 100000 and xyz.shape[1]==9 and np.isfinite(xyz).all()
        f.write(struct.pack("<I",len(xyz)))
        f.write(xyz.tobytes())


def quadcopter():
    body,rotor,payload,rack = (Mesh() for _ in range(4))
    src = source("drone")
    for idx in (0,5):
        for tri in (src[idx] - [0,-.045,-.134])*[-2.16,2.16,-2.16]:
            x,y,z = tri.mean(0)
            tone = .18
            if idx==5 or (abs(x) < .053 and y > .093):
                tone = 2
            elif abs(x) > .455:
                tone = 2.85 if y>.12 else (1.85 if y>.034 else .22)
            elif y<-.113 or (abs(x)<.22 and y>.117):
                tone = 2.78
            elif abs(x)>.27 and y>.032:
                tone = 1.65
            body.tri(tri,tone,.25,3)
    # Share a blade mesh centered on its motor shaft. Each pair counter-rotates.
    for tri in (src[1] - [.25065,.0321,.1265])*[-2.16,2.16,-2.16]:
        x,y,z = tri.mean(0)
        rotor.tri(tri,3 if abs(z)>.225 else (2 if x*z>0 else 0),.08)
    # Hooded camera, ignition lamp and a distinctly striped pod inside the landing cage.
    body.lathe((0,.026,-.59),[(-.052,0,3),(-.052,.035,2),(-.046,.058,0),(-.04,.074,.15),(.07,.078,0),(.07,0)])
    payload.lathe((0,-.175,0),[(-.379,0,0),(-.35,.052,2),(-.28,.113,2),
        (-.22,.119,.1),(-.19,.119,3),(-.154,.119,0),(-.106,.119,2),(.119,.119,0),
        (.175,.119,2),(.228,.107,.35),(.295,.057,0),(.295,0)])
    # The heavy variant carries two more airframes on an orange loading cradle.
    for s in (-1,1):
        rack.panel((0,-.163,s*.084), (1.11,.064,.046),.14)
        rack.panel((0,-.156,s*.084), (1.06,.044,.052),2)
        rack.panel((s*.31,-.162,0), (.073,.084,.261),.21)
        rack.lathe((s*.533,-.176,0),[(-.232,0,3),(-.232,.026,.13),(-.218,.066,2),
            (-.163,.098,.15),(-.132,.101,3),(-.082,.101,.24),(.088,.098,2),
            (.132,.102,.2),(.197,.058,0),(.197,0)],12)
    return body,rotor,payload,rack


def fixedWing():
    hull,prop,arrows = Mesh(),Mesh(),Mesh()
    src = source("predator")
    # Correct the original mesh's yaw and pitch along the centerline.
    def straighten(p):
        x,y,z = p.T
        return np.array([-(x-.004-.006*z)*4.15, (y-.04+.078*z)*2.87, (.28-z)*2.48]).T

    for idx in (1,2,3):
        for pts in src[idx]:
            tri = straighten(pts)
            x,y,z = tri.mean(0)
            tone = 2.88 if y>0 else .44
            if idx==2:
                # A shorter, tapered pusher spinner behind the moving blades.
                tri[:,2] = 1.61+(tri[:,2]-1.61)*.52
                tone = 2.0 if z>1.82 else .12
            if idx==3:
                tone = 2 if z < -1.78 else .22
            hull.tri(tri,tone,.39,3)
    # Reprofile the two original tube outriggers into swept inverted stabilizers.
    for idx in (0,4):
        for pts in src[idx]:
            tri = straighten(pts)
            u = np.clip((.09-tri[:,1])/.76, 0, 1)
            tri[:,0] *= .91
            tri[:,2] = (tri[:,2]-1.50)*(2.6-1.42*u) + 1.185 + .41*u
            hull.tri(tri,2 if u.mean()>.6 else .29,.25,4)
    for tri in (src[6]-[-.00295,.08375,-.397])*[-3.15,3.54,-2.42]:
        prop.tri(tri,2.96 if abs(tri[:,1].mean())>.61 else .12,.18)

    # Rebuild the tubular main spar's span as a continuous, tapered airfoil.
    span = np.ptp(src[5][:,:,0])*.5*3.3974
    for s in (-1,1):
        def wing(u,v,y):
            thick = (.215-.155*u)*y
            return (s*u*span,.016+.105*u+thick,-.84+.79*u+(1.33-.96*u)*v)
        stations = [0,.16,.22,.25,.295,.33,.53,.73,.77,.84,.86,.89,.965,1]
        for j,(a,b) in enumerate(zip(stations,stations[1:])):
            # Dark inner stripes bracket the boarding chevrons, orange tips carry white bars.
            base = [2.83,0,2.9,0,2.06,2.87,2.8,0,2,0,3,2,.14][j]
            profile = [(0,.12),(.1,.45),(.32,.55),(.78,.23),(.802,.2),(1,0),(.14,-.38),(0,.12)]
            for k,((v,h),(w,g)) in enumerate(zip(profile,profile[1:])):
                color = base if k<5 else .46
                if k in (0,6): color = 2 if a<.77 else 0
                if k==3 and .32<a<.77: color = 0
                hull.quad(wing(a,v,h),wing(b,v,h),wing(b,w,g),wing(a,w,g),color,.29,4)
                if b==1:
                    hull.tri((wing(b,v,h),wing(b,w,g),wing(b,.35,0)),.18)
        hull.lathe((s*1.14,-.117,-.27),[(-.57,0,.1),(-.49,.082,2),(-.42,.099,.12),
            (-.29,.103,2.88),(.26,.093,.2),(.41,.056,.1),(.41,0)],12)
        hull.panel((s*1.14,-.006,-.28),(.093,.15,.37),.2)
        hull.panel((s*.294,.295,.015),(.055,.107,1.56),2)
        for i in range(5):
            hull.panel((s*.339,.107,.53+.084*i),(.05,.134,.043),.09)
    # Boarding runway and under-nose optics.
    hull.lathe((0,-.246,-1.47),[(-.316,0,3),(-.316,.045,2),(-.305,.084,0),(-.24,.159,.24),
        (-.075,.194,.11),(.035,.18,.45),(.16,.104,.11),(.16,0)])
    hull.panel((0,.283,0),(.526,.197,1.84),.12)
    for z in (-.87,-.47,-.07,.33):
        for s in (-1,1):
            arrows.quad((0,.389,z),(s*.24,.389,z+.163),(s*.24,.389,z+.291),(0,.389,z+.128),3,0)
    return hull,prop,arrows

def missile():
    hull,arrows,flame = Mesh(),Mesh(),Mesh()
    for idx,part in enumerate(source("missile")):
        for tri in part[:,:,[2,1,0]]*[.283,.283,-.332719] - [0,0,1.81714]:
            x,y,z = tri.mean(0)
            if idx == 0:
                tone = 2 if z>1.82 else .12
            elif z < -1.82:
                tone = .12 if z > -2.05 else 2
            elif z < -1.68:
                tone = 1.99
            elif z < -1.41:
                tone = .17
            elif z < .42:
                tone = .19 if y>.17 else (2.91 if y>-.136 else .46)
            elif z < .78:
                tone = 2 if z>.53 else .18
            elif z < .963:
                tone = .12
            elif z < 1.41:
                tone = 1.89
            else:
                tone = .27
            hull.tri(tri,tone,.26,3)
    # The decals bend around the curved skin. The banded collar and rail meet the feet.
    hull.panel((0,.29,-.265),(.262,.085,.99),.11)
    for s in (-1,1):
        hull.panel((s*.139,.284,-.263),(.032,.077,.982),2)
        for z in (-.716,-.406,-.096):
            arrows.quad((0,.339,z),(s*.119,.339,z+.136),(s*.119,.339,z+.23),(0,.339,z+.094),3,0)
        for z in (-1.382,-1.092):
            def mark(u,v):
                return (s*.312*math.sin(u),.312*math.cos(u),z+v+u*.17)
            for k in range(6):
                a,b = k/8,(k+1)/8
                arrows.quad(mark(a,0),mark(a,.11),mark(b,.11),mark(b,0),3,0)
    flame.lathe((0,0,0),[(0,.195,2),(.119,.143,3),(.22,.082,2),(.52,0)],12)
    return hull,arrows,flame


if __name__ == "__main__":
    meshes = (*quadcopter(), *fixedWing(), *missile())
    with (ROOT / "assets" / "threats.bin").open("wb") as out:
        for mesh in meshes:
            mesh.write(out)
