import {rig} from './rig.mjs';
import * as T from 'three';
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import assert from 'node:assert/strict';
import { endianness } from 'node:os';
process.chdir(fileURLToPath(new URL('.',import.meta.url)));
assert.equal(endianness(),'LE');
writeFileSync('paint.mjs', 'export function paint(tone,screen=3,shade=.45){return {tone,screen,shade}}');
for(const source of ['jet','heli']){
 const file=readFileSync('./'+source+'.js','utf8');
 writeFileSync(source+'.mjs',(source==='jet'?rig(file):file).replace("'./press.js'","'./paint.mjs'"));
}
const { makeJet } = await import('./jet.mjs');
const { makeHeli } = await import('./heli.mjs');
const [body, cargo]=makeHeli(true).children;
const [main,tail]=body.children.filter(c=>c.isGroup);
assert.deepEqual(main.position.toArray(),[0,2.03,0]);
assert.deepEqual(tail.position.toArray(),[.32,1.22,8.23]);
assert.deepEqual(body.position.toArray(),[0,10,0]);
for(const r of [main,tail,body,cargo]){
 r.removeFromParent(); r.position.set(0,0,0); r.rotation.set(0,0,0); r.updateMatrixWorld(true);
}
const groups=[...[0,1,2].map(n=>makeJet(n)),...[0,1,2].map(n=>makeJet(n,true)),body,main,tail,cargo];
const moving=new Array(17);
for(let j=0;j<6;j++){
 const child=Array.from({length:6},()=>new T.Group());
 for(const mesh of [...groups[j].children])child[mesh.userData.partIndex].add(mesh);
 groups[j]=child[0];
 moving[2*j]=child[1];moving[2*j+1]=child[2];
 if(!j){moving[12]=child[3];moving[13]=child[4];}
 if(j<3)moving[14+j]=child[5];
}
function save(groups,filename){
const parts=[];
const pos=new T.Vector3(),normal=new T.Vector3();
for(const [i,group] of groups.entries()){
 const data=[],bounds=new T.Box3();
 group.updateMatrixWorld(true);
 const arrows=[];
 group.traverse(mesh=>{
  if(!mesh.isMesh)return;
  const g=mesh.geometry.index ? mesh.geometry.toNonIndexed():mesh.geometry;
  const {position:p,normal:n}=g.attributes;
  const {tone,screen,shade}=mesh.material;
  const nm=new T.Matrix3().getNormalMatrix(mesh.matrixWorld);
  for(let k=0;k<p.count;k++){
   pos.fromBufferAttribute(p,k).applyMatrix4(mesh.matrixWorld);
   normal.fromBufferAttribute(n,k).applyNormalMatrix(nm);
   assert.ok(Math.abs(normal.length()-1)<1e-5);
   bounds.expandByPoint(pos);
   data.push(...pos,...normal,tone,screen,shade);
   if(filename==="airframes" && i===9 && tone===0 && pos.y>.057 && pos.y<.069 && Math.abs(pos.x)<2.1)arrows.push(pos.clone());
  }
 });
 if(filename==="airframes" && i===9){
  const inner=arrows.filter(v=>Math.abs(v.x)<.3), outer=arrows.filter(v=>Math.abs(v.x)>1.3);
  assert(inner.length>0&&outer.length>0);
  const meanZ=arr=>arr.reduce((s,v)=>s+v.z,0)/arr.length;
  assert(meanZ(inner)<meanZ(outer),'Chevron must point to -Z');
  console.log('Chevron apex Z relative to outer tip average',(meanZ(inner)-meanZ(outer)).toFixed(3));
 }
 assert(data.every(Number.isFinite));
 assert.equal(data.length%27,0);
 const count=Buffer.alloc(4);
 count.writeUInt32LE(data.length/9);
 parts.push(count,Buffer.from(new Float32Array(data).buffer));
 console.log(i,'vertices',data.length/9,'bounds XYZ',bounds.min.toArray().map(q=>q.toFixed(3)),bounds.max.toArray().map(q=>q.toFixed(3)));
}
const dest=filename+'.tmp';
writeFileSync(dest,Buffer.concat(parts));
const out=readFileSync(dest);
let offset=0;
for(let i=0;i<groups.length;i++){
 const n=out.readUInt32LE(offset); offset+=4;
 assert(n>0);assert.equal(n%3,0);
 for(let j=0;j<n;j++,offset+=36){
  const get=k=>out.readFloatLE(offset+4*k);
  assert(Math.abs(Math.hypot(get(3),get(4),get(5))-1)<1e-5);
  assert(get(6)>=0 && get(6)<=3 && Number.isInteger(get(7)) && get(7)>=0 && get(7)<6 && get(8)>=0 && get(8)<=1);
 }
}
assert.equal(offset,out.byteLength);
console.log('Verified bytes',out.byteLength);
}
save(groups,'airframes');
save(moving,'rig');
import {renameSync} from 'node:fs';
for(const base of ['airframes','rig'])renameSync(base+'.tmp','../assets/'+base+'.bin');
