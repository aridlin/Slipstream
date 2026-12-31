"""Export an edited Sova-Departure.blend from the Slipstream source root."""
import bpy, os, struct
from math import sin, cos
from mathutils import Vector as V
from pathlib import Path

sc = bpy.context.scene
rig = sc.objects["Sova"]
bones = ["Root", "Hips", "Chest", "Head", "Yb", "Attitude"]
for side in (".L", ".R"):
    bones.extend(joint + side for joint in
                 ("Hip", "Knee", "Ankle", "Sole", "Shoulder", "Elbow", "Wrist"))

def turn(y, v):
    x, h, z = v
    return V((x*cos(y)+z*sin(y), h, z*cos(y)-x*sin(y)))

def game(v):
    return V((v.x, v.z, -v.y))

# Sample Blender's evaluated action. Fixed-point millimetres avoid native
# packing differences, preserving smooth interpolation between samples.
def export(path):
    stream=bytearray()
    for f in range(1,772):
        sc.frame_set(f)
        deps=bpy.context.evaluated_depsgraph_get()
        visual=rig.evaluated_get(deps)
        data={name:game(visual.pose.bones[name].head) for name in bones}
        for name,value in data.items():
            local=value if name in ('Root','Attitude') else turn(-data['Attitude'].x,value-data['Root'])
            stream+=struct.pack('<hhh',*(round(x*1000) for x in local))
    path.write_bytes(stream)
    print("Sova |",len(stream),"bytes",len(bones),"controls, 771 frames")
export(Path(os.getenv("SOVA_MOTION", "assets/sova.motion")))
