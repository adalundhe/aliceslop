// Shared orthographic drawing for the browser, film and numbered sheets.
function wireStudy(data) {
  const { title, source, fps, follow, tracks, frames } = data
  const count = frames?.length, floor = data.floor ?? 0
  const assert = (ok, problem) => { if (!ok) throw Error(problem) }
  const label = x => typeof x === "string" && x.trim().length > 0
  const point = p => Array.isArray(p) && p.length === 3 && p.every(Number.isFinite)
  const number = x => +x.toFixed(2)
  const xy = p => number(p[0]) + "," + number(p[1])
  const esc = s => String(s).replace(/&/g,"&amp;").replace(/</g,"&lt;").replace(/>/g,"&gt;")
  assert(label(title) && label(source), "Name the action and its source")
  assert(Number.isFinite(fps) && fps > 0 && fps <= 240, "Invalid sample rate")
  assert(typeof data.loop === "boolean" && Number.isFinite(floor), "Set loop and a finite floor")
  assert(Array.isArray(frames) && count && label(follow), "Need frames and a tracking joint")
  assert(Array.isArray(tracks) && tracks.length, "No chains supplied")
  const colors = {spine:"#ffbd62",left:"#98f4d8",right:"#7eb5dd",body:"#9fcad2",prop:"#dba3e7"}
  const names = new Set([follow])
  for (const t of tracks) {
    assert(Object.hasOwn(colors,t.group) && Array.isArray(t.joints) && t.joints.length >= 2 &&
      t.joints.every(label), "Invalid chain or color group")
    assert(t.joints.length === t.radii?.length && t.radii.every(r=>Number.isFinite(r)&&r>0),
      "Provide a positive radius at every joint")
    for (const key of t.joints) names.add(key)
  }
  let maxR = Math.max(...tracks.flatMap(t=>t.radii)), lo=Infinity, hi=-Infinity
  const bounds = [false,true].map(fixed=>{
    let minX=Infinity,maxX=-Infinity,minY=Infinity,maxY=-Infinity
    for (const [i,frame] of frames.entries()) {
      for (const k of names) assert(Object.hasOwn(frame,k)&&point(frame[k]),"Frame "+i+" missing valid "+k)
      for (const k of names) {
        const [x,y,z] = frame[k], ref = frame[follow]
        const u = fixed?x:x-ref[0], v = fixed?y:y-ref[1]
        lo=Math.min(lo,z); hi=Math.max(hi,z)
        minX=Math.min(minX,u); maxX=Math.max(maxX,u)
        minY=Math.min(minY,v); maxY=Math.max(maxY,v)
      }
    }
    return {x:(minX+maxX)/2, y:(minY+maxY)/2, dx:maxX-minX, dy:maxY-minY}
  })
  const marks=data.marks ?? Array.from({length:Math.min(count,8)},(_,i)=>
    Math.round(i*(count-1)/Math.max(1,Math.min(count,8)-1)))
  assert(Array.isArray(marks)&&marks.length&&marks.every((v,i)=>Number.isInteger(v)&&v>=0&&
    v<count&&(!i||v>marks[i-1])), "Use increasing zero-based frame marks within the take")
  if (data.ground !== false) lo=Math.min(floor,lo)
  const tall=hi-lo+maxR*2
  function view(i,angle,w,h,fixed=false,bones=true) {
    const f=frames[i], origin=f[follow], bound=bounds[+fixed]
    const a=angle*Math.PI/180, c=Math.cos(a), s=Math.sin(a)
    const wide=Math.hypot(bound.dx,bound.dy)+maxR*2
    const size=.90*Math.min(w/wide,h/tall)
    const ox=bound.x+(fixed?0:origin[0]), oy=bound.y+(fixed?0:origin[1])
    const v=z=>h/2+size*((hi+lo)/2-z)
    const proj=([x,y,z])=>[w/2-size*((x-ox)*c+(y-oy)*s),v(z),x*s-y*c]
    const pen=Math.max(.65,Math.min(w,h)/565)
    const g=['<rect width="'+w+'" height="'+h+'" fill="#101a23"/>']
    const trace=(p,ink,th,fill="none")=>'<path d="M'+p.map(xy).join("L")+'" stroke="'+ink+
      '" stroke-width="'+number(th)+'" fill="'+fill+'"/>'
    const dot=(p,r,color)=>'<circle cx="'+number(p[0])+'" cy="'+number(p[1])+
      '" r="'+number(r)+'" fill="'+color+'"/>'
    for(let b=1;b<=9;b++)g.push(trace([[w*.04,h*b/10],[w*.96,h*b/10]],"#1c2c39",pen))
    if(data.ground!==false) {
      g.push(trace([[w*.04,v(floor)],[w*.96,v(floor)]],"#66858d",pen))
      if(Math.abs(c)>.45) {
        const gap=tall/5, center=Math.round(ox/gap)
        const steps=Math.ceil(w/(size*gap*Math.abs(c)))
        for(let k=-steps;k<=steps;k++) {
          const x=proj([(center+k)*gap,oy,floor])[0]
          if(x>=.04*w&&x<=.96*w)g.push(trace([[x,v(floor)],[x,v(floor)+4*pen]],"#66858d",pen))
        }
      }
    }
    const parts=[], overlay=[]
    for (const tr of tracks) {
      const p=tr.joints.map(k=>proj(f[k])),tone=colors[tr.group]
      for(let j=1;j<p.length;j++){
        const A=p[j-1],B=p[j],R=tr.radii[j-1]*size,S=tr.radii[j]*size
        const dx=B[0]-A[0],dy=B[1]-A[1],len=Math.hypot(dx,dy)
        const u=len?dx/len:1,b=len?dy/len:0
        const loc=(t,k,offset=0)=>[A[0]+dx*t-b*k+u*offset,A[1]+dy*t+u*k+b*offset]
        const rings=[],bars=[[],[],[],[],[]]
        const stations=Math.max(2,Math.min(10,Math.round(len/(.62*(R+S)))))
        const depth=(A[2]+B[2])/2
        const tilt=(B[2]-A[2])*size/Math.max(.001,Math.hypot(len,(B[2]-A[2])*size))
        const fill=tr.group==="right"?"#142c3e":tr.group==="prop"?"#352639":"#163741"
        const polys=[trace([loc(0,R),loc(1,S),loc(1,-S),loc(0,-R),loc(0,R)],tone,pen,fill),
          dot(A,R,fill),dot(B,S,fill)]
        for(let k=0;k<=stations;k++){
          const t=k/stations,r=R+(S-R)*t
          const hoop=[]
          for(let l=0;l<=12;l++){
            const phi=l*Math.PI/6
            hoop.push(loc(t,r*Math.cos(phi),-tilt*r*Math.sin(phi)))
          }
          rings.push(trace(hoop,tone,pen*.66))
          for(let l=0;l<5;l++){
            const phi=l*Math.PI/4
            bars[l].push(loc(t,r*Math.cos(phi),-tilt*r*Math.sin(phi)))
          }
        }
        parts.push({depth,svg:polys.join("")+rings.join("")+bars.map(q=>trace(q,tone,pen*.9)).join("")})
      }
      if(bones&&tr.line!==false){
        overlay.push(trace(p,"#0a141e",pen*4.2),trace(p,tone,pen*2.05))
        for(const joint of p)overlay.push(dot(joint,pen*3.75,"#0a141e"),dot(joint,pen*2.55,tone))
      }
    }
    g.push(...parts.sort((a,b)=>a.depth-b.depth).map(t=>t.svg),...overlay)
    return '<g stroke-linejoin="round" stroke-linecap="round">'+g.join("")+'</g>'
  }
  return {view,marks,colors,esc}
}
if(typeof module==="object"&&module.exports)module.exports=wireStudy
