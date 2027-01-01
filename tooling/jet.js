import * as THREE from 'three';
import { paint } from './press.js';

// All distances are metres. The roof is the origin, the nose points down -Z.
// Fuselage sections [z, radius, axle height] also define the collision surface.
const body = [
  [-13.60, 0, -2.35], [-13.43, .46, -2.32], [-13.08, .83, -2.25],
  [-12.55, 1.15, -2.17], [-12.05, 1.36, -2.12], [-11.36, 1.63, -2.04],
  [-10.60, 1.82, -1.98], [-9.50, 1.94, -1.94], [7, 1.94, -1.94],
  [8.6, 1.81, -1.87], [10, 1.48, -1.72], [11.8, .89, -1.44],
  [13.35, .15, -1.15], [13.4, 0, -1.15]
];
// [span, leading Z, trailing Z, deck Y, thickness]
const main = [[0,-4.95,3.20,-1.15,.56], [8,-1.65,3.35,-.94,.34], [14,.90,3.5,-.75,.16]];
const tail = [[0,7.8,11.9,-.60,.26], [5.8,11.1,13.2,-.44,.12]];
const lerp = (a,b,t) => a+(b-a)*t;
function interval(rows,x) {
  let i=0;
  while (i+2<rows.length && rows[i+1][0]<x) ++i;
  return i;
}
function section(rows,x) {
  const i=interval(rows,x), a=rows[i], b=rows[i+1];
  const t=(x-a[0])/(b[0]-a[0]);
  return a.map((v,k)=>lerp(v,b[k],t));
}

// Cross-section [fraction of chord, depth fraction]. A shallow bevel at
// each edge gives the wing a leading lip and a thinner trailing surface.
const upper = [[0,.45],[.022,.13],[.062,0],[.88,0],[1,.34]];
const lower = [[0,.45],[.026,.85],[.115,1],[.62,.94],[1,.38]];
function wingHeight(rows,x,z) {
  if (x>rows[rows.length-1][0]) return -Infinity;
  const [,front,back,top,h]=section(rows,x);
  if (z<front || z>back) return -Infinity;
  return top-h*section(upper,(z-front)/(back-front))[1];
}
export function jetHeight(x,z) {
  x=Math.abs(x);
  if (x>14 || z<body[0][0] || z>body[body.length-1][0]) return -Infinity;
  let height=-Infinity;
  if (x<=1.94) {
    const [,radius,cy]=section(body,z);
    if (x<=radius) height=cy+Math.sqrt(Math.max(0,radius*radius-x*x));
  }
  if (z>=-4.95 && z<=3.5) height=Math.max(height,wingHeight(main,x,z));
  if (z>=7.8) height=Math.max(height,wingHeight(tail,x,z));
  return height;
}

const cache = new Map();
export function makeJet(variant=0, playable=false) {
  const style=((variant%3)+3)%3;
  const key=style+(playable?3:0);
  if (!cache.has(key)) cache.set(key,buildJet(style,playable));
  return cache.get(key).clone();
}

function buildJet(style,playable) {
  const group = new THREE.Group();
  group.name = 'Twinjet '+(style+1);
  // Paint batches keep the close-up panel work independent of draw count.
  const batches = new Map();
  const black=paint(0,3,0), glass=paint(.21,4,.16), panel=paint(1.34,1,.28);
  const white=paint(2.98,3,.34), light=paint(2.66,3,.42), orange=paint(2,4,.25);
  const rust=paint(1,1,.25), metal=paint(1.74,2,.56), dark=paint(.45,3,.34);
  const roof=[white,orange,white][style], side=[light,orange,black][style];
  const stripe=[orange,black,orange][style], trim=style===1?white:black;
  const nacelle=[orange,white,orange][style];
  const up=[0,1,0], down=[0,-1,0], aft=[0,0,1], fore=[0,0,-1];
  const rad=Math.PI/180, sin=Math.sin, cos=Math.cos;
  function tri(m,a,b,c,n) {
    const u=b[0]-a[0],v=b[1]-a[1],w=b[2]-a[2];
    const x=c[0]-a[0],y=c[1]-a[1],z=c[2]-a[2];
    const nx=v*z-w*y, ny=w*x-u*z, nz=u*y-v*x;
    if(nx*nx+ny*ny+nz*nz<1e-16) return;
    if(nx*n[0]+ny*n[1]+nz*n[2]<0) [b,c]=[c,b];
    if(!batches.has(m)) batches.set(m,[]);
    batches.get(m).push(...a,...b,...c);
  }
  function quad(m,a,b,c,d,n) { tri(m,a,b,c,n); tri(m,a,c,d,n); }
  // Paint is a partition of the skin, never a stack of parallel decals.
  // Split only the occupied rectangles; coalesce neighbouring spans of the
  // same material before sending them to the rig's flap clipper.
  function painted(x0,x1,y0,y1,base,marks,draw) {
    const cells=[];
    const visible=marks.filter(q=>q.x1>x0&&q.x0<x1&&q.y1>y0&&q.y0<y1);
    if(!visible.length){draw(base,x0,x1,y0,y1);return;}
    function cuts(a,b,list){
      return [a,...new Set(list.filter(v=>a<v&&v<b).sort((a,b)=>a-b)),b];
    }
    const xs=cuts(x0,x1,visible.flatMap(q=>[q.x0,q.x1]));
    for(let i=1;i<xs.length;++i) {
      const l=xs[i-1],r=xs[i],col=visible.filter(q=>q.x0<r&&q.x1>l);
      const ys=cuts(y0,y1,col.flatMap(q=>[q.y0,q.y1]));
      let lo=y0,tone;
      for(let j=1;j<=ys.length;++j) {
        const y=ys[j-1];
        const ink=j===ys.length ? null : (col.findLast(q=>q.y0<=y&&q.y1>y)?.m ?? base);
        if(ink===tone)continue;
        if(tone){
          const prev=cells.findLast(c=>c.x1===l&&c.y0===lo&&c.y1===y&&c.m===tone);
          if(prev) prev.x1=r;
          else cells.push({m:tone,x0:l,x1:r,y0:lo,y1:y});
        }
        lo=y;tone=ink;
      }
    }
    for(const c of cells)draw(c.m,c.x0,c.x1,c.y0,c.y1);
  }
  function skin(z,angle,offset=0) {
    const [,radius,cy]=section(body,z), r=radius+offset;
    return [sin(angle*rad)*r,cy+cos(angle*rad)*r,z];
  }
  const radial = a=>[sin(a*rad),cos(a*rad),0];
  const patches=[];
  function patch(m,z0,z1,a0,a1) {
    patches.push({m,x0:a0,x1:a1,y0:z0,y1:z1});
  }
  // Circumferential panel joints, service panels, double spine striping.
  for(const z of [-9.4,-7.2,-4.1,-.8,2.4,5.6,8.35,10.05])
    patch(panel,z,z+.024,-52.5,52.5);
  for(const z of [-7,3.2]) {
    patch(black,z,z+1.05,-9,9);
    patch(roof,z+.034,z+1.016,-8,8);
    patch(trim,z+.78,z+.87,-2.5,2.5);
  }
  for(const s of [-1,1]) {
    const belt=(m,z0,z1,a,b)=>patch(m,z0,z1,s>0?a:-b,s>0?b:-a);
    belt(stripe,-10.60,10.0,28,34);
    belt(black,-9.50,8.60,36,37.3);
    for(let i=0;i<19;i++) {
      const z=-7.65+i*.73;
      belt(black,z,z+.37,65,77);
      belt(black,z+.046,z+.324,63.9,78.1);
      belt(metal,z+.055,z+.277,65.3,66.65);
    }
    for(const z of [-8.65,6.45]) {
      belt(black,z-.48,z+.48,53.5,111);
      belt(roof,z-.437,z+.437,55,109.5);
      belt(glass,z-.17,z+.17,64,76);
      belt(black,z-.32,z-.06,86,88);
      belt(black,z-.36,z+.36,103,105);
    }
  }
  // Interpolate on the original chord, not the circle: cuts thus share
  // the exact fuselage profile at station boundaries and around windows.
  const faces=48,step=360/faces;
  for(let i=0;i<body.length-1;i++) {
    const z=body[i][0], next=body[i+1][0];
    for(let k=0;k<faces;k++) {
      const a=(k-faces/2)*step, b=a+step, angle=Math.abs((a+b)/2);
      let m=angle<52.5?roof:angle<60?stripe:angle<82.5?side:
        angle<90?trim:angle<105?stripe:angle<127.5?rust:dark;
      if(i<1&&style!==1) m=metal;
      const at=(z,t)=>{
        const l=skin(z,a),r=skin(z,b);
        return l.map((v,j)=>lerp(v,r[j],(t-a)/step));
      };
      painted(a,b,z,next,m,patches,(ink,l,r,f,g)=>
        quad(ink,at(f,l),at(f,r),at(g,r),at(g,l),radial((a+b)/2)));
    }
  }
  for(const s of [-1,1]) {
    const out=[s,0,0];
    // Flight-deck glazing wraps down from the nose in three separated panes.
    for(const [a,b,z0,z1,Z0,Z1] of [
      [1,24,-12.47,-11.70,-12.21,-11.35],
      [26,46,-12.17,-11.32,-11.78,-10.86],
      [48,65,-11.69,-10.8,-11.15,-10.29]
    ]) {
      for(let j=0;j<6;j++) {
        const pane=(t,f)=>skin(lerp(lerp(z0,Z0,t),lerp(z1,Z1,t),f),s*lerp(a,b,t),.045);
        const t=j/6,u=(j+1)/6;
        quad(glass,pane(t,0),pane(u,0),pane(u,.86),pane(t,.86),radial(s*lerp(a,b,t)));
        quad(black,pane(t,.86),pane(u,.86),pane(u,1),pane(t,1),radial(s*lerp(a,b,t)));
      }
    }

    for(const rows of [main,tail]) {
      const isMain=rows===main, end=rows[rows.length-1][0];
      const stripes=[];
      function decal(m,x0,x1,y0,y1) {stripes.push({m,x0,x1,y0,y1});}
      decal(black,1,end,.742,.754);
      decal(light,1,end,.754,.877);
      decal(black,1,end,.143,.152);
      if(isMain) {
        for(const x of [2.4,4.6,7.7,10.25,12.1]) {
          decal(panel,x,x+.024,.154,.74);
          decal(black,x,x+.054,.70,.88);
          for(let j=0;j<6;j++)decal(trim,x-.1,x-.055,.2+j*.09,.207+j*.09);
        }
        decal(stripe,2.4,7.7,.157,.207);
        decal(stripe,2.4,7.7,.672,.727);
      }
      decal(stripe,end-1.6,end,.062,.878);
      decal(trim,end-1.9,end-1.72,.062,.878);
      const p=(x,t,d=0,lift=0)=>{
        const [,front,back,y,h]=section(rows,x);
        return [s*x,y-d*h+lift,lerp(front,back,t)];
      };
      for(let i=0;i<rows.length-1;i++) {
        const a=rows[i][0],b=rows[i+1][0];
        for(const profile of [upper,lower]) {
          for(let j=0;j<profile.length-1;j++) {
            const c=profile[j],d=profile[j+1];
            const m=profile===lower?dark:j===0?black:j===1?metal:j===3?panel:roof;
            if(profile===upper&&j===2)
              painted(a,b,c[0],d[0],m,stripes,(ink,l,r,f,g)=>
                quad(ink,p(l,f),p(r,f),p(r,g),p(l,g),up));
            else quad(m,p(a,...c),p(b,...c),p(b,...d),p(a,...d),profile===upper?up:down);
          }
        }
        quad(black,p(a,1,.34),p(b,1,.34),p(b,1,.38),p(a,1,.38),aft);
      }
      const ribs=[0,.022,.026,.062,.115,.62,.88,1];
      for(let j=0;j<ribs.length-1;j++) {
        const t=ribs[j],u=ribs[j+1];
        const cap=(profile,f)=>p(end,f,section(profile,f)[1]);
        quad(black,cap(upper,t),cap(upper,u),cap(lower,u),cap(lower,t),out);
      }
      if(!isMain||playable) continue;
      // Paired flying chevrons. The inside and outside marks share an apex.
      for(const t of [.20,.39]) {
        for(const dir of [-1,1]) {
          const a=9.14,b=a+dir*1.1;
          quad(trim,p(a,t,0,.022),p(b,t+.18,0,.022),p(b,t+.296,0,.022),p(a,t+.116,0,.022),up);
        }
      }
      // Swept canted winglets.
      const tip=(h,t)=>[s*(14+.54*h),-.75+h*1.72,lerp(.9+2.18*h,3.5+.37*h,t)];
      for(const [a,b,m] of [[0,.5,stripe],[.5,.67,white],[.67,.88,black],[.88,1,orange]])
        quad(m,tip(a,0),tip(a,1),tip(b,1),tip(b,0),out);
    }

    // Structural pylons with a narrow leading edge and a deep aft fairing.
    const cx=5.28*s,cy=-2.89;
    for(const side of [-1,1]) {
      const x=cx+side*.17;
      quad(panel,[x,-2.14,-4.76],[x,-1.34,-2.57],[x,-1.37,.64],[x,-2.6,-1.86],[side,0,0]);
    }
    quad(black,[cx-.17,-2.14,-4.76],[cx+.17,-2.14,-4.76],[cx+.17,-1.34,-2.57],[cx-.17,-1.34,-2.57],up);
    // Turbofan inlet, fan blades, core and exhaust. Separate curved rings
    // preserve a bright rim even in a steep bank.
    function engine(z,r,a) { return [cx+sin(a*rad)*r,cy+cos(a*rad)*r,z]; }
    const rings=[
      [-4.96,.89,black],[-5.47,.93,metal],[-5.52,1.015,light],[-5.44,1.105,metal],
      [-5.16,1.16,nacelle],[-3.45,1.15,black],[-3.40,1.144,nacelle],[-2.25,1.02,metal],
      [-2.08,.96,black],[-2.08,.735,dark],[-1.28,.6,metal],[-1.15,.585,black],
      [-1.15,.34,panel],[-.65,.115,black],[-.65,0]
    ];
    for(let i=0;i<rings.length-1;i++) {
      const [z,r,m]=rings[i],[Z,R]=rings[i+1];
      for(let a=0;a<360;a+=15) {
        const n=radial(a+7.5); n[2]=(r-R)/Math.max(.01,Math.abs(z-Z));
        quad(m,engine(z,r,a),engine(z,r,a+15),engine(Z,R,a+15),engine(Z,R,a),n);
      }
    }
    for(let a=0;a<360;a+=15) {
      tri(black,[cx,cy,-4.96],engine(-4.96,.9,a),engine(-4.96,.9,a+15),fore);
      tri(light,[cx,cy,-5.27],engine(-5.01,.20,a),engine(-5.01,.20,a+15),fore);
      quad(dark,engine(-4.98,.20,a),engine(-4.98,.89,a+16),engine(-4.98,.89,a+22),engine(-4.98,.20,a+12),fore);
    }
    // A clipped, swept rudder with two diagonal bands.
    const fin=(h,t)=>[s*(.146-.10*h),-1.26+5.23*h,lerp(6.65+4.92*h,13.21+.34*h,t)];
    for(const [a,b,m] of [[0,.35,stripe],[.35,.53,black],[.53,.61,white],[.61,.71,black],[.71,.96,stripe],[.96,1,black]]) {
      quad(m,fin(a,0),fin(a,.77),fin(b,.77),fin(b,0),out);
      quad(dark,fin(a,.77),fin(a,.79),fin(b,.79),fin(b,.77),out);
      quad(m,fin(a,.79),fin(a,1),fin(b,1),fin(b,.79),out);
    }
    const opposite=([x,y,z])=>[-x,y,z];
    if(s===1) {
      for(const t of [0,1]) quad(black,fin(0,t),fin(1,t),opposite(fin(1,t)),opposite(fin(0,t)),t?aft:fore);
      quad(black,fin(1,0),fin(1,1),opposite(fin(1,1)),opposite(fin(1,0)),up);
    }
  }
  for(const [material,positions] of batches) {
    const geometry=new THREE.BufferGeometry();
    geometry.setAttribute('position',new THREE.Float32BufferAttribute(positions,3));
    geometry.computeVertexNormals();
    group.add(new THREE.Mesh(geometry,material));
  }
  return group;
}
