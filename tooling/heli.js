import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import {paint} from './press.js';
const v=(...p)=>new T.Vector3(...p);
const black=paint(0,3,0), glass=paint(.27,4,.28), rust=paint(1.05,3,.4),
      orange=paint(2,1,.26), white=paint(2.95,3,.5), steel=paint(.54,5,.25);
function kit(){
 const root=new T.Group();
 function add(g,m,x=0,y=0,z=0){
   const part=new T.Mesh(g,m);part.position.set(x,y,z);root.add(part);return part;
 }
 function box(m,x,y,z,w,h,d){
   return add(new T.BoxGeometry(w,h,d),m,x,y,z);
 }
 function strut(m,a,b,r=.04,r2=r,s=8) {
   const d=v(...b).sub(v(...a)), c=v(...a).addScaledVector(d,.5);
   const p=add(new T.CylinderGeometry(r2,r,d.length(),s),m,c.x,c.y,c.z);
   p.quaternion.setFromUnitVectors(v(0,1,0),d.normalize());
   return p;
 }
 function finish(){
   const out=new T.Group(),parts=new Map();
   for(const p of root.children){
     p.updateMatrix();
     const g=p.geometry.index?p.geometry.toNonIndexed():p.geometry;
     g.deleteAttribute('uv');g.applyMatrix4(p.matrix);
     if(!parts.has(p.material))parts.set(p.material,[]);
     parts.get(p.material).push(g);
   }
   for(const [m,gs] of parts)out.add(new T.Mesh(mergeGeometries(gs),m));
   return out;
 }
 return {box,add,strut,finish};
}
function airframe(){
 const {box,add,strut,finish}=kit();
 const rings=[[-3.72,.38,.32,-.4],[-3.43,.88,.74,-.29],[-2.25,1.3,1.24,0],
   [-1.46,1.41,1.29,.02],[1.23,1.39,1.28,0],[2.25,1.05,.96,.20],[3.25,.62,.56,.52],[8.46,.21,.23,1.04]];
 const point=(i,j)=>{
   const [z,w,h,c]=rings[i],a=j*Math.PI/8;
   return [Math.sin(a)*w,Math.cos(a)*h+c,z];
 };
 for(let i=0;i<rings.length-1;i++)for(let j=-8;j<8;j++){
    const pts=[point(i,j),point(i,j+1),point(i+1,j+1),point(i+1,j)];
    const g=new T.BufferGeometry();
    g.setAttribute('position',new T.Float32BufferAttribute([0,1,2,2,3,0].flatMap(k=>pts[k]),3));
    g.computeVertexNormals();
    const a=Math.abs(j+.5);
    add(g,i<3&&a<4?glass:i===6?(a<3?white:rust):a>5.9?black:a>4.9?white:orange);
 }
 strut(black,[0,-.4,-3.72],[0,-.4,-3.77],.40,.33);
 for(let j of [-4,-2,0,2,4])for(let i=0;i<3;i++)strut(black,point(i,j),point(i+1,j),.041);
 for(let s of [-1,1]){
   for(let z of [-.78,.41]){
     box(black,s*1.378,.25,z,.052,1,1.035).rotation.z=s*.145;
     box(glass,s*1.413,.25,z,.027,.85,.91).rotation.z=s*.145;
     box(white,s*1.435,.6,z,.055,.046,.83).rotation.z=s*.145;
   }
   box(black,s*1.383,-.31,-.42,.09,.07,.29);
   strut(steel,[s*.62,1.11,-.95],[s*.62,1.16,1.99],.38,.46,12);
   strut(black,[s*.62,1.16,1.95],[s*.62,1.25,2.4],.35,.31);
   for(let j=0;j<6;j++)box(black,s*1.17,.54,1.3+.095*j,.06,.36,.056).rotation.z=s*.32;
   for(let z of [-1.74,1.48])strut(black,[s*.8,-.81,z],[s*1.38,-1.85,z],.085);
   strut(black,[s*1.38,-1.85,-2.36],[s*1.38,-1.85,2.21],.087);
   strut(black,[s*1.38,-1.85,-2.36],[s*1.38,-1.63,-2.81],.088,.065);
   strut(white,[s*1.38,-1.78,-2.55],[s*1.38,-1.62,-2.83],.092,.07);
 }
 box(orange,0,1.46,8,.21,3.54,.9).rotation.x=.32;
 box(black,0,3.19,8.56,.235,.22,.96).rotation.x=.32;
 box(white,0,2.9,8.46,.23,.22,.94).rotation.x=.32;
 box(orange,0,1,6.12,3.65,.128,.75);
 for(let z=4;z<5.4;z+=.51)strut(black,[0,.52+(z-3.25)*.1,z],[0,.54+(z-3.25)*.1,z+.23],.60-(z-3.25)*.068,.57-(z-3.25)*.068);
 strut(black,[0,1,0],[0,2.16,0],.17);
 strut(steel,[0,1.15,0],[0,1.6,0],.58,.46);
 strut(black,[0,1.89,0],[0,2.11,0],.54,.53);
 strut(orange,[0,2.07,0],[0,2.29,0],.36,.25);
 strut(black,[0,-1.3,0],[0,-2.17,0],.14);
 return finish();
}
function rotor(r,bladeCount){
 const {strut,finish}=kit();
 for(let i=0;i<bladeCount;i++){
   let a=i*2*Math.PI/bladeCount;
   const p=d=>[Math.cos(a)*d*r,0,Math.sin(a)*d*r];
   strut(black,p(0),p(.93),r*.021,r*.017,4);
   strut(orange,p(.93),p(1),r*.019,r*.018,4);
 }
 return finish();
}
function cargoDeck(){
 const {box,add,strut,finish}=kit();
 // Stop the sidewall just inside the cap, not 45mm up its side.
 box(rust,0,-1.052,0,6.3,1.906,7.34);
 for(let s of [-1,1]){
    for(let i=-3;i<=3;i+=.38)box(orange,i,-1,s*3.68,.22,1.75,.075);
    for(let i=-3.48;i<=3.48;i+=.4)box(orange,s*3.15,-1,i,.075,1.75,.22);
    for(let t of [-1,1]){
       strut(black,[3.07*s,-.04,3.58*t],[s*.23,7.84,t*.2],.04);
       box(black,s*3.09,-1,t*3.62,.21,2.04,.21);
    }
    box(orange,s*2.83,.012,0,.33,.045,7.29);
    for(let i=-3.42;i<3.51;i+=.6)box(black,s*2.83,.043,i,.37,.025,.26).rotation.y=.34;
    box(orange,0,.012,s*3.45,5.3,.048,.29);
    box(black,s*2.52,.012,0,.065,.037,6.69);
 }
 box(white,0,-.05,0,6.34,.1,7.35);
 for(let i=-3;i<=3;i+=.6)box(steel,0,.007,i,4.92,.013,.028);
 // One mitred chevron per mark. The two arms used to overlap at the tip.
 const c=Math.cos(.51),s=Math.sin(.51);
 const tip=d=>-.78*s/c+d/c;
 const x=d=>.78+.99*c-d*s, z=d=>.99*s+d*c;
 const shape=new T.Shape();
 shape.moveTo(0,tip(-.23));
 shape.lineTo(x(-.23),z(-.23));
 shape.lineTo(x(.23),z(.23));
 shape.lineTo(0,tip(.23));
 shape.lineTo(-x(.23),z(.23));
 shape.lineTo(-x(-.23),z(-.23));
 shape.closePath();
 for(const start of [-.88,.5]) {
   const g=new T.ExtrudeGeometry(shape,{depth:.034,bevelEnabled:false});
   add(g,black,0,.059,start).rotation.x=Math.PI/2;
 }
 return finish();
}
let cached;
export function makeHeli(cargo=true){
 if(!cached)cached=[airframe(),rotor(7.7,4),rotor(1.29,3),cargoDeck()];
 const [body,main,tail,deck]=cached.map(m=>m.clone());
 const root=new T.Group();root.add(body);
 if(cargo){root.add(deck);body.position.y=10;body.rotation.y=1.22}
 main.position.set(0,2.03,0);tail.position.set(.32,1.22,8.23);
 body.add(main,tail);tail.rotation.z=-Math.PI*.5;
 root.userData.spin=(t)=>{main.rotation.y=t*22;tail.rotation.x=t*36;};
 return root;
}
