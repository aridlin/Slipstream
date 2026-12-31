"""Black Sun | Deck performance. Blender 4.5, 60 fps, metres.
Launch from the source root with blender -b --factory-startup -P tooling/sova.py
The game reads the evaluated controls, not this choreography script.
"""
from pathlib import Path
import bpy, math, os, struct
from math import sin, cos, pi
from mathutils import Vector as V, Matrix
folder = Path(os.environ.get("MOTION","work/sova"))
(folder/"outputs").mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.fps=60
sc.frame_start=1
sc.frame_end=771
sc.unit_settings.system='METRIC'
def smooth(x):
    u=max(0,min(1,x))
    return u*u*(3-2*u)
def beat(a,b,t):return smooth((t-a)/(b-a))
def mix(a,b,x):return a+(b-a)*x
def curve(t,keys):
    # Shape-preserving Hermite tangents. Equal neighbouring keys pin a contact.
    if t<keys[0][0]:return keys[0][1]
    if t>=keys[-1][0]:return keys[-1][1]
    def slope(a,b):return (keys[b][1]-keys[a][1])/(keys[b][0]-keys[a][0])
    def tangent(i):
        if i<=0 or i>=len(keys)-1:return 0
        a,b=slope(i-1,i),slope(i,i+1)
        return 2*a*b/(a+b) if a*b>0 else 0
    j=next(i for i,k in enumerate(keys) if k[0]>t)
    a,x=keys[j-1];b,y=keys[j];u=(t-a)/(b-a)
    return mix(x,y,smooth(u))+(b-a)*u*(1-u)*((1-u)*tangent(j-1)-u*tangent(j))
def turn(y,v):
    x,h,z=v
    return V((x*cos(y)+z*sin(y),h,z*cos(y)-x*sin(y)))
def rotate(x,v):
    a,b,c=v
    return V((a,b*cos(x)-c*sin(x),c*cos(x)+b*sin(x)))
def legIK(a,b,axis,length):
    diff=b-a
    z=diff.normalized()
    pole=(axis-z*axis.dot(z)).normalized()
    return (a+b)*.5+pole*math.sqrt(max(.00009,length**2-.25*diff.length_squared))
def blender(v):return V((v.x,-v.z,v.y))
def game(v):return V((v.x,v.z,-v.y))

# Right and left impacts share this timeline with the metal footstep samples.
# Each foot rolls off the ball, cycles the heel high and folds under the hip.
plants=[7.12,7.46,7.76,8.05,8.32,8.58,8.84,9.10]
strides=[.205,.151,.142,.139,.135,.133,.137,.15]
def distance(t):
    d=min(2.32,max(0,t-6.93))
    return 11.02/1.98*(d*d/1.36 if d<.68 else d-.34)
def contact(i):return distance(plants[i]+strides[i]*.425)
def pitchRoll(t,i):
    u=(t-plants[i])/strides[i]
    return -.62*beat(.5,1.08,u)
def foot(t,side,yaw,root):
    first=int(side>0)
    # First the trailing boot plants across the body. The lead foot turns
    # on the ball while the shoulders clear the retrieval stand.
    x=.155*side
    p=V((x,.098,-.14*side))
    shift=beat(6.10+first*.282,6.61+first*.31,t)
    deck=turn(yaw,p)
    rest=V((-.134*side,.098,.144*side))
    idle=turn(-yaw,deck.lerp(rest,shift)-V((0,0,distance(t))))
    idle.y+=.136*sin(pi*shift)
    plant=-1
    for i in range(first,len(plants),2):
        if t>=plants[i]:plant=i
    pitch=0
    amt=beat(6.58+first*.288,plants[first],t)
    if plant<0:
        aim=V((.097*side,.098,distance(t)-contact(first)))
        p=idle.lerp(aim,amt)
        p.y+=.185*sin(pi*amt)
        pitch=-.55*sin(pi*amt)
    elif t<plants[plant]+strides[plant]:
        pitch=pitchRoll(t,plant)
        p=V((.097*side,.098-.175*sin(pitch),distance(t)-contact(plant)+.175*(cos(pitch)-1)))
    else:
        end=plants[plant]+strides[plant]
        nextPlant=plant+2
        later=nextPlant<len(plants)
        start=plants[nextPlant] if later else (9.345 if side<0 else 9.82)
        s=max(0,min(1,(t-end)/(start-end)))
        endPitch=pitchRoll(end,plant)
        z0=distance(end)-contact(plant)+.175*(cos(endPitch)-1)
        z1=distance(start)-contact(nextPlant) if later else -.45
        amp=.77 if plant==0 else 1
        z=curve(s,[(0,z0),(.175,.58),(.38,.343),(.595,-.092),(.826,-.481),(.945,z1-.099),(1,z1)])
        h=curve(s,[(0,.098-.175*sin(endPitch)),(.27,.569*amp),(.48,.50*amp),(.68,.377),(.86,.21),(1,.098)])
        pitch=curve(s,[(0,endPitch),(.2,-1.23),(.51,-.82),(.78,-.13),(.91,.065),(1,0)])
        p=V((.097*side+.028*side*sin(pi*s),h,z))
    # A running split opens to a tuck, then both legs find the receiving jet.
    f=0 if side>0 else 1
    leg=beat(9.25-.125*f,9.73-.32*f,t)
    apex=beat(9.55,10.38,t)
    air=V((side*(.205+.087*apex),.29+.34*f+.18*apex,.49-.91*f+.19*apex))
    p=p.lerp(air,leg)
    pitch=mix(pitch,-.97+.54*f,leg)
    land=beat(10.47+f*.08,11.55+f*.063,t)
    p=p.lerp(V((side*.196,.098,-.226+f*.485)),land)
    pitch=mix(pitch,0,land)
    return p,pitch
def pose(t):
    b=lambda a,z:beat(a,z,t)
    c=lambda *keys:curve(t,keys)
    speed=b(6.62,7.47)*(1-b(9.13,9.54))
    # Pelvis sinks *after* initial contact and peaks midway through flight.
    cycle=[(6.66,-1.5),(6.92,-.65)]+[(s,float(i)) for i,s in enumerate(plants)]+[(9.38,8),(9.76,9)]
    phase=curve(t,cycle)*pi
    hop=0
    for s,w in zip(plants,strides):
        hop-=.087*beat(s-.078,s+w*.50,t)*(1-beat(s+w*.50,s+.203,t))
    yaw=-pi*b(6.17,6.985)+pi*b(9.64,11.38)
    # Use a slower section of film around the apex. Match launch velocity
    # to the approach and accelerate under gravity until boot contact.
    d=max(0,min(2.30,t-9.25))
    flight=.94*d-.36*(d/2.3)+.044*sin(2*pi*d/2.30)
    total=2.3*.94-.36
    height=(4.905*total-8/total)*flight-4.905*flight*flight
    root=V((-.07,.058+height,1.08+distance(t)+10.70*flight/total))
    tuck=b(9.25,9.82)*(1-b(10.61,11.47))
    impact=c((11.51,0),(11.715,1),(11.9,.78),(12.27,.09),(12.43,.17),(12.8,.025))
    reach=b(2.96,3.8)
    secure=b(4.10,5.47)
    drag=reach-secure
    load=c((2.38,0),(2.81,.042),(3.68,.036),(3.96,.043),(4.33,.012),(4.66,.081),(5.4,.02),(5.68,.043),(6.08,-.005),(6.41,.138),(6.86,.165),(7.36,0),(8.85,0),(9.14,.074),(9.28,-.026),(9.65,0))
    hip=V((.049*drag+.036*cos(phase-.65)*speed-.075*impact,.918-load+hop-.382*impact+.057*tuck,.079*impact+.04*drag))
    lean=c((2.42,.12),(2.87,.071),(3.82,.186),(4.09,.196),(4.49,.082),(4.91,.094),(5.43,.095),(5.67,.152),(6.12,.025),(6.48,.37),(6.94,.52),(7.48,.347),(8.57,.246),(9.12,.31),(9.31,.064),(9.99,.43),(10.66,.19),(11.3,.114),(11.73,.91),(12.35,.17),(12.7,.24))
    twist=c((2.43,-.11),(2.99,.04),(3.83,.16),(4.44,.109),(5.5,-.05),(6.29,-.54),(6.72,-.3),(7.01,0),(9.25,0),(9.82,.41),(10.41,.71),(11.18,.08),(11.76,-.24),(12.46,0))-.245*cos(phase-.24)*speed
    chest=hip+turn(twist*.28,V((.026*sin(phase)*speed+.048*drag,.473*cos(lean),-.473*sin(lean))))
    neck=chest+turn(twist*.55,V((0,.203,-.073-.052*lean)))
    headYaw=c((2.4,-.23),(2.72,-.05),(3.4,-.18),(3.92,-.15),(4.24,-.35),(4.72,-.24),(5.55,-.03),(5.99,-1.17),(6.38,-1.29),(6.79,-.116),(7.4,0),(9.25,0),(9.81,.94),(10.52,.68),(11.14,.06),(11.74,-.23),(12.46,.14))
    nod=c((2.45,-.03),(2.79,-.27),(3.93,-.33),(4.35,-.087),(5.44,-.52),(5.76,-.21),(6.15,.064),(6.95,-.10),(8.70,-.06),(9.12,-.294),(9.82,-.28),(10.84,-.544),(11.72,-.58),(12.32,.08),(12.71,-.031))
    # Lift clear of the socket before drawing the cylinder toward the vest.
    dock=chest+turn(twist,V((.104,-.172,-.216)))
    prop=V((.281,1.331,-.681)).lerp(dock,b(4.32,5.48))
    prop.y+=.119*b(4.02,4.39)*(1-b(4.46,5.26))-.012*b(3.82,4.0)*(1-b(4,4.14))
    prop.x+=.056*b(4.22,4.64)*(1-b(4.64,5.32))
    bones={'Root':root,'Hips':hip,'Chest':chest,'Head':neck,'Yb':prop,'Attitude':V((yaw,headYaw,nod))}
    for s,tag in [(-1,'.L'),(1,'.R')]:
        ankle,pitch=foot(t,s,yaw,root)
        thigh=hip+turn(-twist*.42,V((s*.106,0,0)))
        v=ankle-thigh
        # Always respect the shoe contact. Solve up from the landing surface.
        if v.length>.888: thigh=ankle-v.normalized()*.888
        knee=legIK(thigh,ankle,V((s*(.214+.66*impact),0,-1)),.445)
        shoulder=chest+turn(twist,V((s*.212,.024*s*sin(phase)*speed+(.025*drag if s>0 else 0),0)))
        # Hands pass the hip with a folded elbow, then drive across the body.
        drive=s*cos(phase-.02)
        carry=V((s*.10,-.5,-.15))
        if s<0:carry+=V((-.13,.12,.17))*drag
        # Shorter, low hand carriage. The elbows swing behind the hips.
        # The forward wrist tops out below the sternum, thumb up.
        pump=V((s*(.05-.10*drive),-.38+.104*drive+.046*drive**2,-.175-.278*drive))
        hand=shoulder+carry.lerp(pump,speed)
        grip=b(2.88,3.73)*(1-b(5.52,6.16)) if s>0 else 0
        if s>0:
            # Wrist stays in line with its forearm. Reach around the near side
            # like a bottle, fingers spread until the heel of the palm seats.
            aim=prop+V((.075+.031*sin(pi*grip),-.012,.010))
            axis=(aim-shoulder).normalized()
            dist=min(.706,(aim-shoulder).length)
            along=(dist**2+.313**2-.396**2)/(2*dist)
            lower=V((.35,-1,.21))
            pole=(lower-axis*lower.dot(axis)).normalized()
            joint=shoulder+along*axis+pole*math.sqrt(max(.00009,.313**2-along**2))
            target=joint+.313*(aim-joint).normalized()
            hand=hand.lerp(target,grip)
        else:
            hand=hand.lerp(chest+V((-.103,-.24,-.247)),b(4.58,5.25)*(1-b(5.64,6.13)))
        hand=hand.lerp(shoulder+V((.48*s,-.073,-.293*s)),b(9.085,9.52)*(1-b(10.21,11.38)))
        hand=hand.lerp(shoulder+V((.54*s,.08,.134)),b(10.25,10.94)*(1-b(11.04,11.61)))
        hand=hand.lerp(V((s*.341,.151 if s<0 else .68,-.645 if s<0 else .171)),impact)
        if (hand-shoulder).length>.621:hand=shoulder+(hand-shoulder).normalized()*.621
        # Flare the elbow on the braking hand so its pole never crosses
        # the wrist during the three-point catch.
        pole=V((s*(.28+1.12*impact),-.65+.62*impact,1.22))
        if grip>0:pole=pole.lerp(V((.35,-1,.21)),grip)
        elbow=legIK(shoulder,hand,pole,.313)
        bones.update({'Hip'+tag:thigh,'Knee'+tag:knee,'Ankle'+tag:ankle,
                      'Sole'+tag:ankle+rotate(pitch,V((0,0,-.214))),
                      'Shoulder'+tag:shoulder,'Elbow'+tag:elbow,'Wrist'+tag:hand})
    return bones

# The editable action is small. The articulated preview connects each control
# to its neighbour with a Stretch To constraint, so edits still play in Blender.
bones=list(pose(0))
arm=bpy.data.armatures.new("Sova | deck controls")
rig=bpy.data.objects.new("Sova",arm)
sc.collection.objects.link(rig)
bpy.context.view_layer.objects.active=rig
rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
for name in bones:
    bone=arm.edit_bones.new(name);bone.head=(0,0,0);bone.tail=(0,.06,0)
bpy.ops.object.mode_set(mode='POSE')
arm.display_type='STICK'
rig.show_in_front=False
# Write global controls so both shoes are editable directly in deck space.
def compose(b):
    for k,p in b.items():
        if k not in ('Attitude','Root'):yield k,blender(b['Root']+turn(b['Attitude'].x,p))
        else:yield k,blender(p)
for f in range(1,772):
    points=pose((f-1)/60)
    for name,value in compose(points):
        b=rig.pose.bones[name]
        b.location=value
        b.keyframe_insert('location',frame=f,group=name)
bpy.ops.object.mode_set(mode="OBJECT")
act=rig.animation_data.action
act.name="Breach | lift, turn, eight strides, split jump, brace"
for fc in act.fcurves:
    for pt in fc.keyframe_points:
        pt.interpolation='BEZIER'
        pt.handle_left_type=pt.handle_right_type='AUTO_CLAMPED'
    fc.update()
for t,s in [(2.45,"01 / Carrier"),(3.83,"Grip"),(4.18,"Break seal"),(5.47,"Clip on"),(5.86,"Check six"),
            *[(t,"Plant %02d"%(i+1)) for i,t in enumerate(plants)],(9.25,"Ramp edge"),(10.1,"Tuck"),(11.55,"Foot contact"),(11.72,"Brace"),(12.4,"Recover")]:
    sc.timeline_markers.new(s,frame=round(t*60)+1)
sc.frame_set(459)
def mat(name,color):
    m=bpy.data.materials.new(name);m.diffuse_color=(*color,1)
    return m
fabric=mat("Aramid",(.084,.071,.063))
iron=mat("Rubber",(.016,.014,.013))
orange=mat("Orange webbing",(.912,.164,.052))
ivory=mat("Ceramic",(.93,.831,.622))
def link(name,start,end,w,h,material):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16,ring_count=10)
    ob=bpy.context.object;ob.name=name
    for v in ob.data.vertices:v.co=V((w*v.co.x,v.co.y*.58+.5,h*v.co.z))
    ob.data.materials.append(material)
    pos=ob.constraints.new("COPY_LOCATION");pos.target=rig;pos.subtarget=start
    aim=ob.constraints.new("STRETCH_TO");aim.target=rig;aim.subtarget=end;aim.volume="NO_VOLUME";aim.rest_length=1
    return ob
link("Ballistic vest","Hips","Chest",.197,.157,fabric)
link("Collar","Chest","Head",.092,.088,iron)
for s in ('.L','.R'):
    for a,z,w,m in [('Hip','Knee',.106,fabric),('Knee','Ankle',.078,iron),('Ankle','Sole',.074,iron),('Shoulder','Elbow',.091,fabric),('Elbow','Wrist',.062,iron)]:
        link(a+s,a+s,z+s,w,w,m)
link("Shoulder yoke","Shoulder.L","Shoulder.R",.097,.099,orange)
for j,r,c in [('Knee.R',.087,orange),('Knee.L',.087,orange),('Yb',.085,orange),('Head',.158,ivory),('Wrist.L',.073,ivory),('Wrist.R',.073,ivory)]:
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16,ring_count=10,radius=r)
    ob=bpy.context.object;ob.name=j+" / marker";ob.data.materials.append(c)
    pos=ob.constraints.new("COPY_LOCATION");pos.target=rig;pos.subtarget=j
for name,y,z,sz in [('Deck',-6,.022,(3.8,6.54,.034)),('Jet',-22.8,-8,(1.72,4,.058)),('Lock',-.67,.615,(.31,.24,.566))]:
    bpy.ops.mesh.primitive_cube_add(size=2,location=(0,y,z))
    ob=bpy.context.object;ob.name=name;ob.scale=sz;ob.data.materials.append(fabric)
for a in bpy.context.screen.areas:
    if a.type=='VIEW_3D':
        v=a.spaces.active
        v.shading.color_type='MATERIAL'
        v.overlay.show_overlays=False
        v.region_3d.view_distance=4
        v.region_3d.view_location=(0,-distance(458/60)-1.08,1.08)
        v.region_3d.view_rotation=V((1,.53,-.154)).to_track_quat('-Z','Y')
import runpy
runpy.run_path(str(Path(__file__).with_name("export_sova.py")))
sc.frame_set(459)
bpy.ops.object.select_all(action='DESELECT')
bpy.context.view_layer.objects.active=rig
rig.select_set(True)
bpy.ops.wm.save_as_mainfile(filepath=str((folder/'outputs'/'Sova-Departure.blend').resolve()),compress=True)
