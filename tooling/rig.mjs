export function rig(source) {
 function replace(a,b){
  if(!source.includes(a))throw Error("Missing "+a);
  source=source.replace(a,b);
 }
 function chunk(a,b,s){
  const i=source.indexOf(a), j=source.indexOf(b,i);
  if(i<0||j<i)throw Error(a);
  source=source.slice(0,i)+s+source.slice(j);
 }
 replace("const batches = new Map();",`
  const parts=Array.from({length:6},()=>new Map());
  let batches=parts[0];
 `);
 replace("    for(const rows of [main,tail]) {",`
    const side=s<0?1:2;
    const flap=parts[side];
    const fixed=parts[0];
    const fan=parts[2+side], rudder=parts[5];
    // Clip the actual upper and lower skin triangles, including every layer
    // of paint. This leaves an intact wingtip and a narrow fixed root fillet.
    const lo=2.12,hi=12.02;
    const axisZ=x=>1.15+.120*x;
    const axisY=x=>-1.325+.038*x;
    const planes=[p=>p[0]*s-lo,p=>hi-p[0]*s,p=>p[2]-axisZ(s*p[0])];
    function emit(poly,mat,n,dst) {
      batches=dst;
      for(let j=2;j<poly.length;++j)tri(mat,poly[0],poly[j-1],poly[j],n);
      batches=fixed;
    }
    function split(points,mat,n){
      for(const f of planes){
        const inside=[],outside=[];
        for(let i=0;i<points.length;i++){
          let a=points[i],b=points[(i+1)%points.length];
          const da=f(a),db=f(b);
          (da>=0?inside:outside).push(a);
          if((da>=0)!==(db>=0)){
            const x=a.map((val,k)=>lerp(val,b[k],da/(da-db)));
            inside.push(x); outside.push(x);
          }
        }
        emit(outside,mat,n,fixed);
        points=inside;if(points.length<3)return;
      }
      emit(points,mat,n,flap);
    }
    for(const rows of [main,tail]) {
      function wing(m,a,b,c,d,n){
        if(rows!==main)return quad(m,a,b,c,d,n);
        split([a,b,c],m,n);split([a,c,d],m,n);
      }
 `);
 const w0=source.indexOf('      const isMain=rows===main'), w1=source.indexOf('    // Structural pylons');
 replace(source.slice(w0,w1),source.slice(w0,w1).replaceAll('quad(', 'wing('));
 replace('    // Structural pylons',`
    // A black hinge knuckle closes the moving joint. Surface caps hide
    // all cut edges even when the panel is fully extended.
    function skinEdge(x,t,profile) {
      const [,front,back,y,h]=section(main,x);
      return [s*x,y-section(profile,t)[1]*h,lerp(front,back,t)];
    }
    function ht(x){
      const [,front,back]=section(main,x);
      return (axisZ(x)-front)/(back-front);
    }
    const edge=(x,profile)=>skinEdge(x,ht(x),profile);
    function knuckle(x,a){
      // Keep a 16mm reveal below the new flush wing paint.
      const r=edge(x,upper)[1]-axisY(x)-.016;
      return [s*x,axisY(x)+r*cos(a),axisZ(x)+r*sin(a)];
    }
    for(const [a,b] of [[lo,8],[8,hi]]){
      const cap=[edge(a,upper),edge(b,upper),edge(b,lower),edge(a,lower)];
      batches=fixed;quad(black,...cap,aft);
      batches=flap;quad(black,...cap,fore);
      batches=fixed;
      for(let i=0;i<12;i++){
        const f=i*Math.PI/6,g=f+Math.PI/6;
        quad(steelHinge(),knuckle(a,f),knuckle(a,g),knuckle(b,g),knuckle(b,f),[0,cos((f+g)/2),sin((f+g)/2)]);
      }
    }
    function steelHinge(){return dark;}
    for(const x of [lo,hi]){
      const ts=[ht(x),.88,1];
      for(let i=0;i+1<ts.length;i++){
        const a=ts[i],b=ts[i+1];
        const poly=[skinEdge(x,a,upper),skinEdge(x,b,upper),skinEdge(x,b,lower),skinEdge(x,a,lower)];
        batches=fixed;quad(black,...poly,x===lo?out:[-s,0,0]);
        batches=flap;quad(black,...poly,x===lo?[-s,0,0]:out);
      }
    }
    batches=fixed;
    // Structural pylons`);
 chunk('      tri(light,[cx,cy,-5.27]', '    // A clipped, swept rudder',`
    }
    // Eleven swept, twisted blades. The existing dark diffuser is retained
    // behind the fan. The outer shroud at z=-5.16 has inner radius > .89.
    batches=fan;
    for(let i=0;i<11;i++){
      const origin=i*360/11;
      function blade(u,v){
        const r=.178+.694*u;
        const a=origin+24*u*u+v*(25-6*u);
        return engine(-5.18+.115*v+.038*u,r,a);
      }
      for(let j=0;j<5;j++){
        const a=j/5,b=(j+1)/5;
        for(const [c,d,m] of [[0,.19,light],[.19,.67,metal],[.67,1,dark]]){
          quad(m,blade(a,c),blade(b,c),blade(b,d),blade(a,d),fore);
        }
      }
    }
    for(let a=0;a<360;a+=15){
      const n=radial(a+7.5);n[2]=-.9;
      const m=(a===0||a===15||a===30)?white:dark;
      quad(m,engine(-5,.223,a),engine(-5,.223,a+15),engine(-5.22,.202,a+15),engine(-5.22,.202,a),n);
      quad(m,engine(-5.22,.202,a),engine(-5.22,.202,a+15),engine(-5.37,.11,a+15),engine(-5.37,.11,a),n);
      tri(m,[cx,cy,-5.408],engine(-5.37,.11,a),engine(-5.37,.11,a+15),fore);
    }
    batches=fixed;
`);
 chunk('      quad(m,fin(a,.79)', '  for(const [material,positions] of batches)',`
      batches=rudder;
      quad(m,fin(a,.79),fin(a,1),fin(b,1),fin(b,.79),out);
      batches=fixed;
    }
    const opposite=([x,y,z])=>[-x,y,z];
    if(s===1) {
      for(const [dst,a,b] of [[fixed,0,.79],[rudder,.79,1]]){
        batches=dst;
        for(const t of [a,b])quad(black,fin(0,t),fin(1,t),opposite(fin(1,t)),opposite(fin(0,t)),t===b?aft:fore);
        for(const h of [0,1])quad(black,fin(h,a),fin(h,b),opposite(fin(h,b)),opposite(fin(h,a)),h?up:down);
      }
      batches=fixed;
    }
  }
  for(const [partIndex,batches] of parts.entries())
`);
 replace('    group.add(new THREE.Mesh(geometry,material));',`
    const mesh=new THREE.Mesh(geometry,material);
    mesh.userData.partIndex=partIndex;
    group.add(mesh);
 `);
 return source;
}
