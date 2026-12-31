"""Bake the rig listed in assets/RUNNER.txt with Python 3 and no dependencies."""
from argparse import ArgumentParser
from hashlib import sha256
import json
from pathlib import Path
from struct import Struct, pack, unpack_from


# The pose code addresses this particular rig by joint ordinal.
SOURCE = "7a0c7fe5a3f5006fac768a6c3325d2d9398637b0788947fe8e386e017c82b821"
OUTPUT = Path(__file__).resolve().parents[1] / "assets" / "runner.bin"
VERTEX = Struct("<3f3f2f4B4fI")


def bind_center(matrix):
    """Solve A p = -t for the origin of a glTF inverse bind matrix [A | t]."""
    def det(a, b, c):
        return (a[0] * (b[1] * c[2] - b[2] * c[1])
                + a[1] * (b[2] * c[0] - b[0] * c[2])
                + a[2] * (b[0] * c[1] - b[1] * c[0]))

    a, b, c, t = (matrix[i:i+3] for i in range(0, 16, 4))
    divisor = -det(a, b, c)
    return det(t, b, c) / divisor, det(a, t, c) / divisor, det(a, b, t) / divisor


def bake(data):
    if sha256(data).hexdigest() != SOURCE:
        raise ValueError("Expected the original GLB listed in assets/RUNNER.txt")
    length, = unpack_from("<I", data, 12)
    doc = json.loads(data[20:20+length])
    buf = memoryview(data)[28+length:]

    def view(index):
        v = doc["bufferViews"][index]
        start = v.get("byteOffset", 0)
        return buf[start:start+v["byteLength"]]

    def read(index):
        a = doc["accessors"][index]
        count = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[a["type"]]
        fmt = Struct("<" + str(count) + {5123: "H", 5125: "I", 5126: "f"}[a["componentType"]])
        v = a["bufferView"]
        stride = doc["bufferViews"][v].get("byteStride", fmt.size)
        offset = a.get("byteOffset", 0)
        block = view(v)
        return [fmt.unpack_from(block, offset + i * stride) for i in range(a["count"])]

    # Raw bind space is Z-up. Face -Z, keep a right-handed frame and plant both soles.
    floor = min(doc["accessors"][m["primitives"][0]["attributes"]["POSITION"]]["min"][2]
                for m in doc["meshes"])

    def position(x, y, z):
        return -x, z - floor, y

    centers = [position(*bind_center(m)) for m in read(doc["skins"][0]["inverseBindMatrices"])]
    vertices, indices = [], []
    for mesh in doc["meshes"]:
        p, = mesh["primitives"]
        attr = {name: read(index) for name, index in p["attributes"].items()}
        # Each primitive repeats the full vertex table but references only its own subset.
        remap = {}
        for old, in read(p["indices"]):
            if old not in remap:
                remap[old] = len(vertices)
                nx, ny, nz = attr["NORMAL"][old]
                vertices.append(VERTEX.pack(
                    *position(*attr["POSITION"][old]), -nx, nz, ny, *attr["TEXCOORD_0"][old],
                    *attr["JOINTS_0"][old], *attr["WEIGHTS_0"][old], p["material"]))
            indices.append(remap[old])

    out = bytearray(pack("<4sIII", b"RUN1", len(centers), len(vertices), len(indices)))
    for point in centers:
        out.extend(pack("<3f", *point))
    out.extend(b"".join(vertices))
    out.extend(pack(f"<{len(indices)}I", *indices))
    # Keep the original PNGs and UVs. The sampler repeats on both axes.
    for material in doc["materials"]:
        tex = material["pbrMetallicRoughness"]["baseColorTexture"]["index"]
        image = doc["images"][doc["textures"][tex]["source"]]
        png = view(image["bufferView"])
        out.extend(pack("<I", len(png)))
        out.extend(png)
    return out


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("glb", type=Path)
    args = parser.parse_args()
    OUTPUT.write_bytes(bake(args.glb.read_bytes()))
