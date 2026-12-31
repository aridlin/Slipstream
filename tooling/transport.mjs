import fs from 'node:fs';
import { Vector3,Matrix3 } from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { MeshoptDecoder } from 'three/addons/libs/meshopt_decoder.module.js';
// tevy military transport v1. The game bakes geometry and printer inks only.
const raw=fs.readFileSync(process.argv[2]);
const length=raw.readUInt32LE(12);
const json=JSON.parse(raw.subarray(20,20+length).toString());
json.materials=json.materials.map(({name})=>({name}));
delete json.textures;delete json.images;
for(const field of ['extensionsRequired','extensionsUsed'])
  json[field]=json[field].filter(s=>!s.includes('basisu'));
const buf=Buffer.from(JSON.stringify(json)+'   '),n=buf.length&~3;
const glb=Buffer.concat([raw.subarray(0,20),buf.subarray(0,n),raw.subarray(length+20)]);
glb.writeUInt32LE(n,12);glb.writeUInt32LE(glb.length,8);
const {scene}=await new GLTFLoader().setMeshoptDecoder(MeshoptDecoder).parseAsync(glb.buffer.slice(glb.byteOffset,glb.byteOffset+glb.byteLength),'');
scene.updateMatrixWorld(true);
const meshes=[];
scene.traverse(o=>{if(o.isMesh)meshes.push(o)});

const parts=Array.from({length:10},()=>[]);
const smooth=t=>Math.max(0,Math.min(1,t))**2*(3-2*Math.max(0,Math.min(1,t)));
for(const o of meshes){
 const name=o.name,m=o.material.name;
 if(/^(gear|ramp|interior|landing_lights)/.test(name))continue;
 const attr=o.geometry.attributes,indices=o.geometry.index.array,normMat=new Matrix3().getNormalMatrix(o.matrixWorld);
 const props=['L_inner','L_outer','R_inner','R_outer'];
 const part=name.startsWith('propeller')?1+props.findIndex(s=>name.includes(s)):
   name.startsWith('flap_')?(name.includes('_L')?5:6):
   name.startsWith('elevator_')?(name.includes('_L')?7:8):name.startsWith('rudder')?9:0;
 const tone={nozzle_metal:.34,nozzle_inner:0,spinner:2.08,prop_blade:.17,window_glass:.13,window_frame:1.04,
    static_wick:0,bare_metal:.49,nav_light_red:2,nav_light_green:3,strobe_light:3};
 for(let i=0;i<indices.length;i+=3){
    const tri=[];
    for(const j of [indices[i],indices[i+1],indices[i+2]]){
      const p=new Vector3().fromBufferAttribute(attr.position,j).applyMatrix4(o.matrixWorld);
      const n=new Vector3().fromBufferAttribute(attr.normal,j).applyNormalMatrix(normMat);
      // Upsweep keeps the overhead taper clear of the jump arc. The
      // pressurized cargo floor and lowered working ramp are separate meshes.
      const x=-2.26*p.x,z=4.2-(p.z+6.4)*1.92;
      let y=(p.y-1.5)*2.16+4.3*smooth((z-3.5)/13);
      if(name==='fuselage'&&z>4.65&&Math.abs(x)<4.22){
        y=Math.max(y,6.12+Math.min(1,(z-4.65)/10)*.83);
      }
      let k=tone[m]??2.83;
      if(name==='fuselage') k=(p.y<1.46?.37:p.y<1.9?1.14:p.z<-12.7?1.88:p.z>9.6?1.74:2.73);
      if(name==='sponsons') k=p.y>1.45?1.82:.42;
      if(name.startsWith('nacelles')) k=p.z<-2?.29:p.z<-.4?1.15:p.z>3.6?.15:2.12;
      if(name==='wings_tail') k=p.y>5.6?(p.y<8.6?2.12:p.y<9.3?.17:p.y<9.7?3:2):
            Math.abs(p.x)>16?2:Math.abs(p.x)>15.5?.22:2.81;
      if(part>4)k=part===9?.36:part<7?1.71:2.16;
      if(m==='prop_blade'&&Math.hypot(Math.abs(p.x)-(part%2?5.53:10.68),p.y-(part%2?4.79:4.68))>1.86)k=2.14;
      tri.push(x,y,z,-n.x,n.y,-n.z,k,3,k<.4?.12:.52);
    }
    parts[part].push(...tri);
 }
}
const data=[];
for(const v of parts){
  const n=Buffer.alloc(4);n.writeUInt32LE(v.length/9);data.push(n,Buffer.from(new Float32Array(v).buffer));
}
fs.writeFileSync(process.argv[3],Buffer.concat(data));
