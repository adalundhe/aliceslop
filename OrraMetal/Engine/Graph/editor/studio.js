"use strict";

// The server owns validation, type inference, native code and trace data.
// The client owns only draft editing, geometry and presentation.
const $ = id => document.getElementById(id);
const clone = value => structuredClone(value);
const iconPaths = {
  plus:"M12 5v14M5 12h14",minus:"M5 12h14",close:"M6 6l12 12M18 6 6 18",
  next:"m9 6 6 6-6 6",undo:"M9 5 3 11l6 6M4 11h11a6 6 0 0 1 6 6v2",
  redo:"m15 5 6 6-6 6m5-6H9a6 6 0 0 0-6 6v2",code:"m7 6-6 6 6 6M17 6l6 6-6 6M14 3 10 21",
  save:"M5 3h11l4 4v14H4V3h1Zm3 0v6h8V3M8 21v-7h8v7",
  copy:"M9 9h12v12H9zM4 15H3V3h12v2",help:"M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M9 9a3 3 0 0 1 6 1c0 2-3 2-3 5m0 3v-.2",
  search:"M18 10a8 8 0 1 1-16 0 8 8 0 1 1 16 0m-2 6 5 5",
  arrange:"M3 3h6v6H3zm12 0h6v6h-6zM3 15h6v6H3zm12 0h6v6h-6z",
  fit:"M4 9V4h5m6 0h5v5M4 15v5h5m11-5v5h-5",
  panel:"M3 4h18v16H3zM15 4v16",
  wave:"M2 12h4l3-9 4 18 3-12 2 3h4",
  first:"M5 5v14m14-14L9 12l10 7Z", play:"M6 4v16l14-8Z",pause:"M8 4v16m8-16v16",
  step:"M19 5v14M5 5l10 7-10 7Z",pin:"m12 3 9 9m-1-1-7 3-2 5-6-6 5-2 3-7M8 16l-5 5",
  animation:"m12 3 9 9-9 9-9-9Zm0 6 3 3-3 3-3-3Z",
  audio:"M3 9v6m4-9v12m5-15v18m5-15v12m4-9v6",
  physics:"M4 20 20 4m-7 0h7v7M3 6a3 3 0 1 0 6 0 3 3 0 1 0-6 0M15 18a3 3 0 1 0 6 0 3 3 0 1 0-6 0",
  shader:"M12 2 3 7v10l9 5 9-5V7Zm-9 5 9 5 9-5m-9 5v10",
  lighting:"M12 2v2m0 16v2M2 12h2m16 0h2M5 5l1 1m12 12 1 1M5 19l1-1M18 6l1-1M7 12a5 5 0 1 0 10 0 5 5 0 1 0-10 0",
  ai:"M3 4h6v6H3zm12 10h6v6h-6zM9 7h7v7M5 16h4v4H5zm2-6v6",
  gameplay:"M8 6h8q4 0 5 10 0 5-5 0H8q-5 5-5 0Q4 6 8 6Zm0 3v4m-2-2h4m5-1h.1m2 2h.1",
  combat:"M4 4h16v7q0 7-8 10-8-3-8-10Zm8 4v8",
  vfx:"M12 3q0 8 9 9-9 0-9 9 0-9-9-9 9-1 9-9Zm7 0v4m-2-2h4",
  environment:"M12 2 5 12h3l-5 6h18l-5-6h3Zm0 16v4",
  node:"M3 7h6v6H3zm12 4h6v6h-6zM9 10l6 4",input:"M11 5h9v14h-9M3 12h13m-5-5 5 5-5 5",
  output:"M13 5H4v14h9M9 12h13m-5-5 5 5-5 5",state:"M3 13q0-9 9-9l-3-2m3 2-3 3m12 4q0 9-9 9l3 2m-3-2 3-3M9 12a3 3 0 1 0 6 0 3 3 0 1 0-6 0",
  trash:"M4 6h16m-14 0 1 15h10l1-15M9 6V3h6v3m-5 5v6m4-6v6",key:"m12 4 8 8-8 8-8-8Z"
};
const svgNS="http://www.w3.org/2000/svg";
function glyph(type) {
  const svg=document.createElementNS(svgNS,"svg"),p=document.createElementNS(svgNS,"path");
  svg.setAttribute("viewBox","0 0 24 24");svg.setAttribute("class","ico");svg.setAttribute("aria-hidden","true");
  p.setAttribute("d",iconPaths[type]||iconPaths.node);svg.append(p);return svg;
}
for(const item of document.querySelectorAll("[data-icon]")){
  item.prepend(glyph(item.dataset.icon));if(item.title&&!item.textContent)item.setAttribute("aria-label",item.title);
}
function el(tag,cls,text){
  const e=document.createElement(tag);
  if(cls)e.className=cls;
  if(text!=null)e.textContent=text;
  return e;
}
function btn(label,action,cls="",icon="",title=""){
  const e=el("button",cls,label);
  e.type="button";e.onclick=action;
  if(icon)e.prepend(glyph(icon));if(title){e.title=title;e.setAttribute("aria-label",title);}
  return e;
}
function select(options,selected,fn,label){
  const s=el("select");
  options.forEach(pair=>{const [value,caption]=Array.isArray(pair)?pair:[pair,pair];s.add(new Option(caption,value));});
  s.value=selected;s.onchange=()=>fn(s.value);if(label)s.setAttribute("aria-label",label);
  return s;
}
function field(title,control){
  const box=el("label","field");box.append(el("span","",title),control);return box;
}
function input(value,fn,type="text"){
  const x=el("input");x.type=type;
  if(type==="checkbox")x.checked=value;else x.value=value;
  if(type==="number")x.step="any";
  x.onchange=()=>{
    if(type==="number"&&(!Number.isFinite(x.valueAsNumber)||!x.checkValidity())){x.value=value;return;}
    fn(type==="checkbox"?x.checked:type==="number"?x.valueAsNumber:x.value);
  };return x;
}
function row(...children){const box=el("div","row");box.append(...children);return box;}
function pair(...children){const box=el("div","pair");box.append(...children);return box;}
const readable=s=>s.replace(/([a-z0-9])([A-Z])/g,"$1 $2").replace(/^./,x=>x.toUpperCase());
const domainLabel=s=>["ai","vfx"].includes(s)?s.toUpperCase():readable(s);
const format=x=>x==null?"—":Array.isArray(x)?x.map(format).join("  "):typeof x==="boolean"?(x?"True":"False"):
  typeof x==="object"?x.uint+"u":String(Number(x.toPrecision(4)));
const own=(obj,key)=>Object.prototype.hasOwnProperty.call(obj,key);
const colours={input:"#96bafb",node:"#9fd4d0",state:"#ccadf9",output:"#ebc488"};
const plotColours=["#ebc488","#8ad0bb","#91b5f8","#d5a2db"];
const names={add:"Add",sub:"Subtract",mul:"Multiply",div:"Divide",sat:"Saturate",abs:"Absolute",neg:"Negate",sqrt:"Square root",pow:"Power",min:"Minimum",max:"Maximum",le:"At most",lt:"Less than",gt:"Greater than",ge:"At least",eq:"Equal",ne:"Unequal",dot:"Dot product",vec3:"Vector",smoothstep:"Smooth step",mix:"Mix",exp:"Exponential",log:"Logarithm",x:"X lane",y:"Y lane",z:"Z lane"};
const labelOp=op=>names[op]||readable(op);
const argNames={mix:["From","To","Weight"],select:["If","True","False"],clamp:["Value","Min","Max"],smoothstep:["Low","High","Value"],vec3:["X","Y","Z"],pow:["Base","Power"]};
const opArgs=n=>argNames[n.op]||(n.args.length===1?["Value"]:["A","B","C"]);
const state={catalogue:null,doc:null,baseline:null,revision:null,selection:null,tab:"properties",pos:new Map(),undo:[],redo:[],
  sample:{values:{},keys:[]},scenario:0,trace:null,frame:30,pan:[0,0],scale:1,displays:[],pin:null,wire:null,gesture:null,
  serial:0,loading:0,saving:false,checking:false,afterPreview:null,busy:false,playing:false,issue:null};
const g=()=>state.doc;
const canvas=$("canvas"),modal=$("modal");
const dirty=()=>g()&&JSON.stringify(g())!==state.baseline;
function notify(text){
  $("toast").textContent=text;$("toast").hidden=false;
  clearTimeout(notify.timer);notify.timer=setTimeout(()=>$("toast").hidden=true,3800);
}
async function request(path,payload){
  const response=await fetch("/api/"+path,payload?{
    method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(payload)}:{});
  const result=await response.json();if(!response.ok)throw Error(result.error||"Unable to load graph");
  return result;
}
function status(text,flag,fromPreview=false){
  status.last=[text,flag,fromPreview];
  status.fromPreview=fromPreview;
  const field=pendingName();
  if(field){
    text=field.validity.valid?"Editing name":"Review name";
    flag=field.validity.valid?"busy":"error";
  }
  $("status").textContent=text;$("status").dataset.state=flag;
}
function tip(){
  const message=state.issue||state.traceWarning||(state.wire?"Choose an input socket. Escape cancels the connection.":"");
  focusedUI();
  $("tip").textContent=message;$("tip").classList.toggle("error",!!(state.issue||state.traceWarning));$("tip").hidden=!message;
}
function showModal(title,large=false){
  $("modalTitle").textContent=title;modal.classList.toggle("large",large);
  $("modalBody").classList.remove("shaderReport");$("modalBody").replaceChildren();$("modalBody").scrollTop=0;if(!modal.open)modal.showModal();return $("modalBody");
}
$("close").onclick=()=>modal.close();
modal.onclick=e=>{if(e.target===modal&&e.offsetY<0)modal.close();};
function emitsMetal(doc){
  return !!(doc&&(doc.gpu||state.catalogue.shaderDomains.includes(doc.domain)));
}
function gameShader(){
  return !!state.catalogue?.shaderRecipe&&emitsMetal(g());
}
function showHeader(){
  const d=g();
  $("title").textContent=readable(d.name);$("domain").textContent=domainLabel(d.domain);
  document.title=readable(d.name)+" · Saint Orra";
  $("changed").hidden=!dirty();
  $("checkShader").hidden=!gameShader();
  const blocked=state.saving||state.checking||!!state.issue||!!state.afterPreview;
  $("checkShader").disabled=blocked;
  $("checkShader").lastChild.textContent=state.checking?"Checking…":state.afterPreview?.action===checkShader?"Queued…":"Check in game";
  $("save").disabled=blocked||state.busy&&!gameShader();
  $("save").lastChild.textContent=state.saving?"Saving…":state.afterPreview?.action===save?"Queued…":"Save graph";
  $("undo").disabled=!state.undo.length;$("redo").disabled=!state.redo.length;
}
function library(){
  const nav=$("graphs"),q=$("filter").value.toLowerCase().replace(/\s/g,"");
  nav.replaceChildren();
  const items=state.catalogue.graphs.filter(i=>(i.name+" "+i.domain).toLowerCase().includes(q));
  $("count").textContent=items.length;
  for(const group of [...state.catalogue.domains,"invalid"]){
    const bucket=items.filter(i=>i.domain===group);
    if(!bucket.length)continue;
    nav.append(el("h4","",domainLabel(group)));
    for(const item of bucket){
      const b=btn("",()=>openGraph(item.name),"",group);
      b.append(el("span","",readable(item.name)));b.setAttribute("aria-current",String(g()?.name===item.name));
      b.title=item.issue||item.name+" · "+item.nodes+" nodes";nav.append(b);
    }
  }
  if(!items.length)nav.append(el("p","","No matching graphs"));
}
function sampleList(){return Array.isArray(g().examples)?g().examples.filter(x=>x&&typeof x.name==="string"):[];}
function scenario(i){
  const examples=sampleList();
  $("scenario").replaceChildren();
  examples.forEach((x,k)=>$("scenario").add(new Option(x.name,String(k))));
  $("scenario").add(new Option("Custom inputs","-1"));
  state.scenario=examples[i]?i:-1;$("scenario").value=String(state.scenario);
  state.sample=clone({values:examples[i]?.values||{},keys:examples[i]?.keys||[]});
}
function load(doc,revision){
  stop();state.doc=clone(doc);state.revision=revision;state.baseline=revision?JSON.stringify(doc):"";
  state.selection=doc.nodes.find(n=>n.id==="follow")?.id||doc.nodes[0]?.id||"@"+Object.keys(doc.outputs)[0];
  state.pos.clear();state.full=null;state.center=null;state.pin=null;state.trace=null;state.issue=null;state.wire=null;state.gesture=null;state.tab="properties";
  state.undo=[];state.redo=[];state.frame=30;scenario(0);library();layout(true);
  if(ports().length>9)focusAt(state.selection);
  render();fit();schedule(0);
}
async function openGraph(name,reload=false){
  if(state.saving||!reload&&state.doc?.name===name&&!dirty())return;
  if(dirty()&&!confirm("Discard changes to "+g().name+"?"))return;
  const token=++state.loading;
  try{const doc=await request("open",{name});if(token===state.loading){document.body.classList.remove("peek");load(doc.graph,doc.revision);}}
  catch(error){notify(error.message);}
}
function snapshot(){return clone({doc:g(),selection:state.selection,pos:state.full||state.pos,sample:state.sample,scenario:state.scenario});}
function remember(old){
  state.undo.push(old);if(state.undo.length>60)state.undo.shift();state.redo=[];
}
function edit(fn,{geometry=false}={}){
  if(state.saving)return;
  const center=state.center;if(center)focusAt(null);
  const old=snapshot();
  try{fn();}catch(error){Object.assign(state,old);if(center)focusAt(center);render();notify(error.message);return;}
  if(JSON.stringify(old.doc)===JSON.stringify(g())){if(center)focusAt(center);return;}
  remember(old);layout();if(center)focusAt(state.selection);render();fit();if(!geometry)schedule(140);
}
function historyStep(from,to){
  if(!from.length||state.saving)return;
  to.push(snapshot());focusAt(null);Object.assign(state,from.pop());state.wire=null;
  const previous=state.sample;scenario(state.scenario);state.sample=previous;
  render();fit();schedule(0);
}
function pendingName(){
  const field=$("details").querySelector("[data-port-name]");
  return field&&field.value!==field.dataset.portName?field:null;
}
// A failed name change must keep its text and cannot check or publish the old name.
function finishName(){
  const field=pendingName();
  if(field)field.onchange();
  return !pendingName();
}
// A blur can start a local preview before the click on Check or Save fires.
// Preserve that click for this draft only. Never publish edits made later.
function afterPreview(action){
  if(state.afterPreview)return true;
  if(!state.busy)return false;
  state.afterPreview={action,draft:JSON.stringify(g())};
  status("Waiting for preview","busy");showHeader();
  return true;
}
// Compare the interpreter and compiler on the same samples. Integers and flags
// are exact. For floats the engine supplies a tolerance in representable steps.
function previewDifference(quick,compiled){
  const number=new Float32Array(1),bits=new Int32Array(number.buffer);
  function position(x){
    number[0]=x;
    return bits[0]<0?-0x80000000-bits[0]:bits[0];
  }
  function equal(x,y){
    return x===y||(Number.isFinite(x)&&Number.isFinite(y)&&Math.abs(position(x)-position(y))<=quick.tolerance);
  }
  for(let i=0;i<compiled.rows.length;i++){
    const a=quick.rows[i],b=compiled.rows[i];
    for(const key in b){
      const x=a[key],y=b[key],type=compiled.types[key];
      const same=type==="float3"?Array.isArray(x)&&x.length===y.length&&y.every((v,j)=>equal(x[j],v)):
                 type==="float"?equal(x,y):x===y;
      if(!same)return key+" differs at frame "+i+". Quick preview gave "+x+". Showing the compiled value "+y+".";
    }
  }
  return "";
}
function showTrace(trace){
  state.trace=trace;
  $("previewSource").textContent=trace?(trace.interpreted?"Quick preview":"C++ preview"):"Preview";
  showHeader();tip();drawPlot();readFrame();updateTypes();
}
// One outstanding C++ build per editor. A newer draft can still show its
// values and request a game check while that build waits for the machine.
function scheduleNative(){
  clearTimeout(scheduleNative.timer);
  if(scheduleNative.running||state.saving||state.checking||state.issue||!state.trace?.interpreted)return;
  const serial=state.serial,quick=state.trace;
  scheduleNative.timer=setTimeout(async()=>{
    if(serial!==state.serial||state.saving||state.checking)return;
    scheduleNative.running=true;
    try{
      const trace=await request("trace",{graph:g(),...state.sample});
      if(serial!==state.serial)return;
      if(trace.interpreted||trace.hash!==quick.hash||trace.rows.length!==quick.rows.length)
        throw Error("No matching compiled preview for this draft.");
      state.traceWarning=previewDifference(quick,trace);
      if(status.fromPreview)status("Native C++","ok");
      showTrace(trace);
    }catch(error){
      if(serial!==state.serial)return;
      state.issue="C++ preview failed. "+error.message;
      if(status.fromPreview)status("Review graph","error");
      showHeader();tip();
    }finally{
      scheduleNative.running=false;
      if(serial!==state.serial)scheduleNative();
    }
  },350);
}
function schedule(delay=190){
  if(state.afterPreview){
    state.afterPreview=null;
    notify("Draft changed. Pending action cancelled.");
  }
  const serial=++state.serial;
  clearTimeout(schedule.timer);clearTimeout(scheduleNative.timer);
  state.busy=true;state.issue=null;state.traceWarning="";showTrace(null);
  status("Checking graph","busy",true);
  schedule.timer=setTimeout(async()=>{
    try{
      const trace=await request("trace",{graph:g(),...state.sample,quick:true});
      if(serial!==state.serial)return;
      state.trace=trace;state.busy=false;
      status("Waiting for C++","busy",true);
    }catch(error){
      if(serial!==state.serial)return;
      state.issue=error.message;state.busy=false;status("Review graph","error");
    }
    const next=state.afterPreview;state.afterPreview=null;
    showTrace(state.trace);
    if(next&&!state.issue&&JSON.stringify(g())===next.draft)next.action();
    scheduleNative();
  },delay);
}
function outputRepair(message){
  // Only suggest a rename when the compiler identifies this graph, and
  // exactly one newly named output still points at the old expression.
  const match=message.match(/no member named '(\w+)' in '(?:[\w:]+::)?(\w+)::Outputs'/);
  if(!match||match[2]!==g().name||!state.baseline)return;
  const old=JSON.parse(state.baseline).outputs,current=g().outputs,lost=match[1];
  if(!own(old,lost)||own(current,lost))return;
  const possible=Object.keys(current).filter(k=>!own(old,k)&&JSON.stringify(current[k])===JSON.stringify(old[lost]));
  if(possible.length!==1)return;
  return {lost,now:possible[0]};
}
function shaderProblem(message,failedSave=false){
  const box=showModal(failedSave?"Graph not saved":"Shader check failed",true);
  box.classList.add("shaderReport");
  const diagnostic=el("pre","",message.replace(/^Game shader check failed\n/,""));
  const repair=outputRepair(message);
  if(repair){
    box.append(el("p","shaderHint","The game still reads "+repair.lost+". Restore the name on "+repair.now+" or update its caller."));
  }
  box.append(diagnostic,el("p","","Your draft is still open. The saved files are unchanged."));
  const edit=btn("Back to graph",()=>modal.close(),"subtle");
  const actions=pair(edit,btn("View Metal",()=>codeView(true),"subtle"));
  if(repair)actions.append(btn("Restore "+repair.lost,()=>{
    modal.close();
    editOutput(repair);
  },"gold"));
  box.append(actions);edit.focus({preventScroll:true});
}
function editOutput({lost,now}){
  edit(()=>rename("@"+now,lost));
  if(own(g().outputs,lost))notify("Output restored in your draft. Check again or save to verify it.");
}
async function checkShader(){
  if(!gameShader()||state.checking||state.saving||state.issue||!finishName()||afterPreview(checkShader))return;
  const draft=JSON.stringify(g()),name=readable(g().name);
  state.checking=true;showHeader();
  status("Checking game shaders","busy");
  const pending=el("p","","Checking "+name+" with the game’s shaders. This may wait for the current build. You can close this panel and keep editing.");
  showModal("Checking shader").append(pending);
  try{
    const result=await request("check-shader",{graph:g()});
    if(JSON.stringify(g())!==draft||pendingName()){
      if(modal.open&&pending.isConnected)modal.close();
      notify("Draft changed. Check again for the latest result.");return;
    }
    status("Game shader passed","ok");
    if(!modal.open||!pending.isConnected){notify(name+" passed the game shader check.");return;}
    const box=showModal(name+" compiled");
    box.append(el("p","","Checked "+result.inputs+" shader inputs in "+state.catalogue.shaderRecipe+". No graph files were saved."));
    box.append(el("h4","","Module"),el("p","shaderPath",result.module+" · "+result.path));
    if(result.new)box.append(el("p","","This is a new graph. Check its appearance after you connect it to a material."));
    const edit=btn("Back to graph",()=>modal.close(),"subtle");
    const actions=pair(edit);
    if(dirty())actions.append(btn("Save graph",()=>{modal.close();save();},"gold"));
    box.append(actions);edit.focus({preventScroll:true});
  }catch(error){
    if(JSON.stringify(g())!==draft||pendingName()){
      if(modal.open&&pending.isConnected)modal.close();
      notify("Draft changed. Check again for the latest result.");return;
    }
    status("Shader check failed","error");
    if(!modal.open||pending.isConnected)shaderProblem(error.message);
    else notify(error.message);
  }finally{state.checking=false;showHeader();scheduleNative();}
}
async function save(){
  if(state.checking||state.saving||state.issue||!g()||(state.busy&&!gameShader())||!finishName())return;
  if(!dirty()){notify("This graph is up to date.");return;}
  if(afterPreview(save))return;
  const shader=gameShader();
  state.saving=true;showHeader();status(shader?"Checking game shaders":"Waiting for build lock","busy");
  try{
    const result=await request("save",{graph:g(),revision:state.revision,...state.sample});
    state.baseline=JSON.stringify(result.graph);state.revision=result.revision;
    state.catalogue=await request("catalogue");library();
    notify(readable(result.graph.name)+(shader?" saved and checked in game":" saved and compiled"));
    status(dirty()?"Unsaved edits":shader?"Game shader passed":"Native C++",dirty()?"busy":"ok");
  }catch(error){
    status("Save failed","error");
    if(shader&&error.message.startsWith("Game shader check failed"))shaderProblem(error.message,true);
    else notify(error.message);
  }
  finally{state.saving=false;showHeader();scheduleNative();}
}


// Wide graphs open at a legible one-hop view. The complete geometry is
// retained when moving between the focused and whole-graph views.
function focusAt(id){
  if(state.full)state.pos=state.full;
  state.full=null;state.center=null;
  const item=portBy(id),all=ports();
  if(!item||!id)return;
  const left=[...new Set((item.args||[]).filter(x=>typeof x==="string"))].map(portBy).filter(Boolean);
  const right=all.filter(n=>n.id!==id&&n.args?.includes(id));
  if(!left.length&&!right.length)return;
  const positions=new Map([[id,[0,-height(item)/2]]]);
  function group(nodes,side){
    let y=-nodes.reduce((n,p)=>n+height(p),0)/2-21*(nodes.length-1);
    for(const p of nodes){
      positions.set(p.id,[side*(W+92),y]);y+=height(p)+42;
    }
  }
  // Input rows run top to bottom in argument order. Direct outputs sit
  // above downstream transformations so the result has an unobstructed wire.
  group(left,-1);group(right.sort((a,b)=>(b.kind==="output")-(a.kind==="output")),1);
  state.full=state.pos;state.pos=positions;state.center=id;
}
function focusCommand(id){
  if(!id&&!state.full){notify("Select a node to focus.");return;}
  focusAt(id);state.wire=null;render();fit();
}
function focusedUI(){
  $("focusGraph").setAttribute("aria-pressed",String(!!state.full));
  const breadcrumb=$("breadcrumb");
  breadcrumb.hidden=!state.full||!!state.issue||!!state.wire;
  if(state.full)breadcrumb.replaceChildren(btn("All nodes",()=>focusCommand(null)),glyph("next"),
       el("span","",readable(sourceName(state.center))+" · "+state.pos.size+" of "+ports().length));
}
function showAll(){
  if(state.full)focusCommand(null);
  else fit();
}

// Graph view. The anchor of an edge is always the physical socket.
const W=162, gap=48;
function ports(){
  return [
    ...Object.entries(g().inputs).map(([id,type])=>({id,type,kind:"input"})),
    ...(g().states||[]).map(s=>({...s,type:"float",kind:"state"})),
    ...g().nodes.map(n=>({...n,kind:"node"})),
    ...Object.entries(g().outputs).map(([k,v])=>({id:"@"+k,kind:"output",args:[v]}))
  ];
}
const sourceName=id=>id.startsWith("@")?id.slice(1):id;
const height=p=>p.kind==="node"?70+25*p.args.length:76;
const portBy=id=>ports().find(n=>n.id===id);
function layout(fresh=false,arrange=false){
  const all=ports(),known=new Map(all.map(p=>[p.id,p]));
  const depth=new Map(),pending=new Set();
  function visit(id){
    if(!known.has(id)||pending.has(id))return 0;
    if(depth.has(id))return depth.get(id);
    pending.add(id);
    const args=known.get(id).args;
    const d=args?1+Math.max(0,...args.map(a=>visit(a))):0;
    pending.delete(id);depth.set(id,d);return d;
  }
  let end=0;
  all.filter(p=>p.kind!=="output").forEach(p=>end=Math.max(end,visit(p.id)));
  const cols=new Map();
  all.forEach(p=>{
    const i=p.kind==="output"?end+1:visit(p.id);
    if(!cols.has(i))cols.set(i,[]);
    cols.get(i).push(p);
  });
  const layout=g().layout||{};
  for(const [column,nodes] of cols){
    let y=-nodes.reduce((h,n)=>h+height(n)+32,0)/2+16;
    for(const p of nodes){
      const xy=layout[p.id]||p.xy;
      const good=Array.isArray(xy)&&xy.length===2&&xy.every(Number.isFinite);
      if(arrange||fresh||!state.pos.has(p.id))
        state.pos.set(p.id,!arrange&&good?[...xy]:[column*(W+gap),y]);
      y+=height(p)+32;
    }
  }
  for(const id of state.pos.keys())if(!known.has(id))state.pos.delete(id);
}
function saveLayout(){
  g().layout=Object.fromEntries([...state.pos].map(([k,p])=>[k,p.map(Math.round)]));
}
function transform(){
  const [x,y]=state.pan;
  $("scene").style.transform="translate("+x+"px,"+y+"px) scale("+state.scale+")";
  canvas.style.backgroundPosition=x+"px "+y+"px";canvas.style.backgroundSize=Math.max(15,24*state.scale)+"px "+Math.max(15,24*state.scale)+"px";
  $("scale").textContent=Math.round(state.scale*100)+"%";
}
function fit(){
  if(!g()||!state.pos.size)return;
  const list=ports().filter(p=>state.pos.has(p.id)).map(p=>[...state.pos.get(p.id),height(p)]);
  const x=Math.min(...list.map(p=>p[0])),y=Math.min(...list.map(p=>p[1]));
  const dx=Math.max(...list.map(p=>p[0]+W))-x,dy=Math.max(...list.map(p=>p[1]+p[2]))-y;
  const width=canvas.clientWidth,high=canvas.clientHeight;
  const z=state.scale=Math.max(.075,Math.min((width-58)/dx,(high-134)/dy,1.4));
  state.pan=[(width-dx*z)/2-x*z,(high-dy*z)/2-y*z+4];transform();
}
function zoom(factor,x=canvas.clientWidth/2,y=canvas.clientHeight/2){
  const z=Math.max(.07,Math.min(2.75,state.scale*factor));
  state.pan=[x,y].map((v,i)=>v-(v-state.pan[i])*z/state.scale);state.scale=z;transform();
}
function toScene(e){
  const bounds=canvas.getBoundingClientRect();
  return [(e.clientX-bounds.left-state.pan[0])/state.scale,(e.clientY-bounds.top-state.pan[1])/state.scale];
}
const color=p=>colours[p?.kind]||"#8999a5";
function socket(p,i=-1,src=null){
  const b=btn("",null,"port"+(i<0?"":" in"),"",i<0?"Connect "+p.id:"Input "+(i+1)+" of "+sourceName(p.id));
  b.dataset.id=p.id;b.dataset.slot=i;
  if(typeof src==="string"){b.classList.add("linked");b.style.setProperty("--wire",color(portBy(src)));}
  b.onkeydown=e=>{if(e.key==="Enter"){e.preventDefault();useSocket(b);}};
  return b;
}
function numberView(id,element){
  element.dataset.value=id;state.displays.push(element);return element;
}
function typeOf(p){return p.type||state.trace?.types[p.id]||"—";}
function makeCard(p){
  const card=el("div","node");card.dataset.kind=p.kind;card.dataset.id=p.id;
  card.style.setProperty("--accent",color(p));card.tabIndex=0;
  card.setAttribute("aria-label",p.kind+" "+sourceName(p.id));card.title=sourceName(p.id)+(p.note?"\n"+p.note:"");
  position(card);
  const header=el("div","head");
  header.append(glyph(p.kind),el("b","",readable(sourceName(p.id))),el("em","",p.op||({input:"IN",state:"FX",output:"OUT"})[p.kind]));
  card.append(header);
  if(p.kind==="node"){
    p.args.forEach((src,i)=>{
      const slot=el("div","slot");
      slot.append(socket(p,i,src),el("span","",opArgs(p)[i]));
      const label=el("span",typeof src==="string"?"source":"literal",typeof src==="string"?readable(src):format(src));
      label.title="Edit "+opArgs(p)[i];
      label.ondblclick=e=>{e.stopPropagation();choose(p.id);$("details").querySelector('[data-arg="'+i+'"] input')?.focus();};
      slot.append(label);card.append(slot);
    });
  }
  const value=el("div","readout");
  value.append(el("span","type",typeOf(p)),numberView(p.id,el("span")));
  value.append(p.kind==="output"?socket(p,0,p.args[0]):socket(p));
  card.append(value);
  card.onkeydown=e=>{if(e.key==="Enter"&&e.target===card)choose(p.id);};
  card.ondblclick=()=>{choose(p.id);document.body.classList.remove("noInspector");document.body.classList.add("edit");focusCommand(p.id);};
  return card;
}
function position(card){
  const [x,y]=state.pos.get(card.dataset.id);card.style.left=x+"px";card.style.top=y+"px";
}
function updateTypes(){
  for(const element of $("nodes").children){
    const id=element.dataset.id;
    element.querySelector(".type").textContent=state.trace?.types[id]||portBy(id)?.type||"—";
  }
}
function paint(){
  state.displays=[];$("nodes").replaceChildren(...ports().filter(p=>state.pos.has(p.id)).map(makeCard));highlight();
}
function highlight(){
  for(const c of $("nodes").children)c.classList.toggle("selected",c.dataset.id===state.selection);
  links();
}
function links(){
  const svg=$("links");svg.replaceChildren();
  const srcs=new Map();
  for(const el of $("nodes").querySelectorAll(".port:not(.in)")){
    const [x,y]=state.pos.get(el.dataset.id);
    srcs.set(el.dataset.id,[x+W,y+el.parentNode.offsetTop+el.parentNode.offsetHeight/2+1,el.closest(".node").style.getPropertyValue("--accent")]);
    el.classList.toggle("highlight",state.wire?.id===el.dataset.id);
  }
  function draw(a,b,on=false,live=false){
    const path=document.createElementNS(svgNS,"path"),d=Math.max(35,Math.abs(b[0]-a[0])*.45);
    path.setAttribute("class","link"+(on?" on":"")+(live?" live":""));
    path.setAttribute("stroke",on?"#efc587":a[2]);path.setAttribute("d","M"+a[0]+","+a[1]+" C"+(a[0]+d)+","+a[1]+" "+(b[0]-d)+","+b[1]+" "+b[0]+","+b[1]);
    svg.append(path);
  }
  const incoming=new Map(ports().filter(p=>p.args).map(p=>[p.id,p.args]));
  for(const el of $("nodes").querySelectorAll(".in")){
    const id=el.dataset.id,src=incoming.get(id)[+el.dataset.slot];
    if(!srcs.has(src))continue;
    const [x,y]=state.pos.get(id);
    draw(srcs.get(src),[x,y+el.parentNode.offsetTop+el.parentNode.offsetHeight/2+1],state.selection===id||state.selection===src);
  }
  if(state.wire&&srcs.has(state.wire.id))draw(srcs.get(state.wire.id),state.wire.end,true,true);
}
function choose(id){
  state.selection=id;state.tab="properties";highlight();inspector();readFrame();
}
function setArgument(id,i,value){
  if(id.startsWith("@"))g().outputs[id.substring(1)]=value;
  else g().nodes.find(n=>n.id===id).args[i]=value;
}
function useSocket(b){
  if(!b||state.saving)return;
  const id=b.dataset.id,i=Number(b.dataset.slot);
  if(i===-1){
    const [x,y]=state.pos.get(id);
    state.wire={id,end:[x+W+32,y+height(portBy(id))-17]};
    choose(id);tip();return;
  }
  if(!state.wire){choose(id);notify("Pick a source port first, or edit the connection in Inspector.");return;}
  const source=state.wire.id;state.wire=null;
  if(source!==id){
    edit(()=>{setArgument(id,i,source);state.selection=id;});
  }else notify("A node cannot feed itself.");
  links();tip();
}
canvas.addEventListener("pointerdown",e=>{
  if(e.button!==0&&e.button!==1)return;
  const port=e.target.closest(".port");
  if(port){e.preventDefault();useSocket(port);return;}
  if(e.target.closest("button,#tip,#toolbar,#viewControls"))return;
  const card=e.target.closest(".node");
  state.wire=null;tip();canvas.focus({preventScroll:true});
  const p={start:[e.clientX,e.clientY],pan:[...state.pan],moved:false};
  if(card&&e.button===0&&!state.saving){
    p.id=card.dataset.id;p.card=card;p.xy=[...state.pos.get(p.id)];p.before=snapshot();choose(p.id);
  }else{
    canvas.style.cursor="grabbing";links();
  }
  state.gesture=p;
});
document.addEventListener("pointermove",e=>{
  if(state.wire){state.wire.end=toScene(e);links();return;}
  const q=state.gesture;if(!q)return;
  const change=[e.clientX-q.start[0],e.clientY-q.start[1]];
  if(!q.moved&&Math.hypot(...change)<3)return;q.moved=true;
  if(q.id){
    state.pos.set(q.id,q.xy.map((v,k)=>Math.round(v+change[k]/state.scale)));
    position(q.card);links();
  }else{state.pan=q.pan.map((v,k)=>v+change[k]);transform();}
});
function release(e){
  if(state.wire&&e.target.closest?.(".port.in"))useSocket(e.target.closest(".port.in"));
  const q=state.gesture;if(!q)return;
  if(q.id&&q.moved){if(!state.full){remember(q.before);saveLayout();showHeader();}}
  else if(!q.id&&!q.moved){choose(null);document.body.classList.remove("edit");}
  state.gesture=null;canvas.style.cursor="";
}
document.addEventListener("pointerup",release);
document.addEventListener("pointercancel",release);
canvas.addEventListener("wheel",e=>{
  e.preventDefault();const r=canvas.getBoundingClientRect();
  if(!e.ctrlKey&&Math.abs(e.deltaX)>1){state.pan[0]-=e.deltaX;state.pan[1]-=e.deltaY;transform();}
  else zoom(Math.exp(-e.deltaY*(e.ctrlKey ? .012 : .0025)),e.clientX-r.left,e.clientY-r.top);
},{passive:false});
function render(){
  showHeader();paint();inspector();readFrame();drawPlot();tip();
}


// Inspector edits refer to the same authored connections as the sockets.
function newName(raw){
  const name=raw.trim();
  if(!/^[A-Za-z][A-Za-z0-9_]{0,62}$/.test(name)||name.includes("__"))throw Error("Use an identifier beginning with a letter.");
  return name;
}
function nameFor(id,raw){
  const name=newName(raw),next=id.startsWith("@")?"@"+name:name;
  if(id!==next&&portBy(next))throw Error(name+" is already attached.");
  return {name,next};
}
function rename(id,raw){
  const p=portBy(id),{name,next}=nameFor(id,raw);
  if(id===next)return;
  if(p.kind==="output"||p.kind==="input"){
    const key=p.kind==="output"?"outputs":"inputs";
    g()[key]=Object.fromEntries(Object.entries(g()[key]).map(([k,v])=>[k===sourceName(id)?name:k,v]));
  }else (p.kind==="state"?g().states:g().nodes).find(x=>x.id===id).id=name;
  if(p.kind!=="output"){
    mutateRefs(id,name);
    samplesFor(id,name);
  }
  state.pos.set(next,state.pos.get(id));state.pos.delete(id);
  if(g().layout&&own(g().layout,id)){g().layout[next]=g().layout[id];delete g().layout[id];}
  if(state.pin===id)state.pin=next;
  state.selection=next;
}
function mutateRefs(id,value){
  for(const n of g().nodes)n.args=n.args.map(v=>v===id?value:v);
  for(const k of Object.keys(g().outputs))if(g().outputs[k]===id)g().outputs[k]=value;
}
function samplesFor(id,next){
  for(const ex of [state.sample,...sampleList()]){
    if(ex.values&&own(ex.values,id)){
      if(next)ex.values[next]=ex.values[id];
      delete ex.values[id];
    }
    if(ex.keys)ex.keys=ex.keys.flatMap(k=>k.port!==id?[k]:next?[{...k,port:next}]:[]);
  }
}
function removePart(id){
  const p=portBy(id);if(!p)return;
  if(p.kind==="output"&&Object.keys(g().outputs).length===1){notify("Keep at least one output.");return;}
  edit(()=>{
    if(p.kind==="output")delete g().outputs[sourceName(id)];
    else{
      if(p.kind==="input")delete g().inputs[id];
      if(p.kind==="state")g().states=g().states.filter(x=>x.id!==id);
      if(p.kind==="node")g().nodes=g().nodes.filter(x=>x.id!==id);
      mutateRefs(id,state.trace?.types[id]==="bool"?false:state.trace?.types[id]==="uint"?{uint:0}:0);
      samplesFor(id,null);
    }
    if(g().layout)delete g().layout[id];state.selection=null;if(state.pin===id)state.pin=null;
  });
}
function argument(p,i){
  const src=p.args[i],title=p.kind==="node"?opArgs(p)[i]:"Source";
  const constant=typeof src!=="string";
  const kind=typeof src==="object"?"uint":typeof src==="boolean"?"bool":"float";
  const options=[["#float","Number"],["#bool","Boolean"],["#uint","Unsigned"],
    ...ports().filter(t=>t.kind!=="output"&&t.id!==p.id).map(t=>[t.id,readable(t.id)])];
  const write=value=>edit(()=>setArgument(p.id,i,value));
  const chooser=select(options,constant?"#"+kind:src,v=>write(v==="#float"?0:v==="#bool"?false:v==="#uint"?{uint:0}:v),title);
  let control=chooser;
  if(constant){
    const literal=kind==="bool"?select([["true","True"],["false","False"]],String(src),v=>write(v==="true"),title+" value")
                :input(kind==="uint"?src.uint:src,v=>write(kind==="uint"?{uint:v}:v),"number");
    if(kind==="uint"){literal.min=0;literal.max=4294967295;literal.step=1;}
    literal.setAttribute("aria-label",title+" value");control=pair(chooser,literal);
  }
  const box=field(title,control);box.dataset.arg=i;return box;
}
function proposed(p){
  return state.sample.values[p.id]??(p.type==="bool"?false:p.type==="float3"?[0,0,0]:p.kind==="state"&&p.initial?1:0);
}
function applied(p){
  let value=proposed(p),latest=-1;
  for(const key of state.sample.keys)if(key.port===p.id&&key.frame<=state.frame&&key.frame>latest){
    latest=key.frame;value=key.value;
  }
  return value;
}
function previewChanged(){
  state.scenario=-1;$("scenario").value="-1";schedule(100);
}
function typedField(p,v,fn){
  if(p.type==="bool")return select([["false","False"],["true","True"]],String(v),x=>fn(x==="true"),p.id);
  if(p.type==="float3")return pair(...v.map((n,i)=>{
    const control=input(n,x=>{v=[...v];v[i]=x;fn(v);},"number");
    control.setAttribute("aria-label",p.id+" "+"XYZ"[i]);return control;
  }));
  const amount=input(v,x=>{slide.value=x;fn(x);},"number");
  amount.setAttribute("aria-label",p.id+" value");
  const slide=input(v,()=>{},"range");
  slide.setAttribute("aria-label",p.id+" slider");
  slide.min=p.kind==="state"||p.type==="uint"||v>=0?0:Math.floor(v*1.5);
  slide.max=p.kind==="state"?1:v>1?Math.ceil(v*1.5):1;
  slide.step=p.type==="uint"?1:.01;slide.value=v;
  if(p.kind==="state"){amount.min=0;amount.max=1;}
  if(p.type==="uint"){amount.min=0;amount.max=4294967295;amount.step=1;}
  slide.oninput=()=>{amount.value=slide.value;fn(+slide.value);};slide.onchange=null;
  return pair(slide,amount);
}
function previewControl(p){
  return field(readable(p.id)+(p.kind==="state"?" · weight":""),typedField(p,proposed(p),v=>{
    state.sample.values[p.id]=v;previewChanged();
  }));
}
function section(title){
  const box=el("section");if(title)box.append(el("h4","",title));$("details").append(box);return box;
}
function scenarioControls(){
  const p=section("Preview values");
  p.append(el("p","","Set the starting values. Select an input node to add changes on the timeline."));
  for(const n of ports().filter(t=>t.kind==="input"||t.kind==="state"))p.append(previewControl(n));
  const tools=section();
  tools.append(btn("Keep as scenario",()=>{
    const name=prompt("Name this input sequence","Variation "+(sampleList().length+1));
    if(!name?.trim())return;
    edit(()=>{g().examples=[...sampleList(),{name:name.trim(),...clone(state.sample)}];scenario(g().examples.length-1);});
  },"subtle","plus"));
  if(state.scenario>=0)tools.append(btn("Remove scenario",()=>{
    edit(()=>{g().examples=sampleList().filter((_,i)=>i!==state.scenario);scenario(0);});
  },"warn","trash"));
}
function showKeyframes(p){
  const k=section("Preview keys");
  let proposedValue=applied(p);
  k.append(field("At frame "+state.frame,typedField(p,proposedValue,x=>proposedValue=x)),
    btn("Set key here",()=>{
      state.sample.keys=state.sample.keys.filter(x=>x.port!==p.id||x.frame!==state.frame);
      state.sample.keys.push({port:p.id,frame:state.frame,value:proposedValue});
      previewChanged();inspector();
    },"subtle","key"));
  for(const x of state.sample.keys.filter(x=>x.port===p.id).sort((a,b)=>a.frame-b.frame)){
    const line=pair(btn("f"+x.frame+"   "+format(x.value),()=>seek(x.frame,true),"item"),btn("",()=>{
      state.sample.keys=state.sample.keys.filter(v=>v!==x);previewChanged();inspector();
    },"square","close","Remove key at frame "+x.frame));
    line.classList.add("key");k.append(line);
  }
  k.append(el("p","hint","Changes are held until the next key. Save this sequence from Inputs."));
}
function inspector(){
  $("details").replaceChildren();$("inspectFooter").replaceChildren();
  ["properties","values"].forEach(id=>$(id).setAttribute("aria-pressed",String(state.tab===id)));
  $("inspectFooter").append(el("span","",g().nodes.length+" operations"),el("span","",Object.keys(g().outputs).length+" outputs"));
  if(state.tab==="values"){scenarioControls();return;}
  const p=portBy(state.selection);
  if(!p){
    const box=section(domainLabel(g().domain));
    box.append(el("h3","",readable(g().name)));
    const a=el("textarea");a.value=typeof g().about==="string"?g().about:"";
    a.onchange=()=>edit(()=>g().about=a.value);box.append(field("Description",a));
    const meta=section("Resource");
    meta.append(el("div","binding",state.trace?.uuid||g().uuid||"Pending compilation"));
    meta.append(el("p","","Select a node to edit its ports and inspect its value in the compiled graph."));
    meta.append(btn("Reload from disk",()=>openGraph(g().name,true),"subtle","undo"));
    return;
  }
  const box=section();
  box.style.setProperty("--accent",color(p));
  const pinned=state.pin===p.id;
  box.append(row(el("span","eyebrow",p.kind==="node"?labelOp(p.op):readable(p.kind)),
    btn("",()=>{state.pin=pinned?null:p.id;inspector();drawPlot();},"pin"+(pinned?" on":""),"pin","Pin value to preview")));
  const title=input(sourceName(p.id),name=>{
    validate();
    if(!title.reportValidity())return;
    title.value=name.trim();
    edit(()=>rename(p.id,name));
  });
  title.dataset.portName=sourceName(p.id);
  function validate(){
    let issue="";
    try{nameFor(p.id,title.value);}catch(error){issue=error.message;}
    title.setCustomValidity(issue);
    if(status.last)status(...status.last);
  }
  title.oninput=validate;
  box.append(field("Name",title));
  if(p.kind==="input"){
    box.append(field("Type",select(state.catalogue.types,p.type,t=>edit(()=>{g().inputs[p.id]=t;samplesFor(p.id,null);}))));
  }
  if(p.kind==="node"){
    box.append(field("Operation",select(Object.keys(state.catalogue.operators).map(op=>[op,labelOp(op)]),p.op,op=>edit(()=>{
      const item=g().nodes.find(n=>n.id===p.id);item.op=op;
      item.args=Array.from({length:state.catalogue.operators[op]},(_,i)=>p.args[i]??0);
    }))));
  }
  const reading=el("div","reading");
  reading.append(row(el("small","","Current value"),el("small","frame","Frame "+state.frame)),numberView(p.id,el("strong")));box.append(reading);
  if(p.kind==="state"){
    const s=section("Transition"),data=g().states.find(n=>n.id===p.id);
    for(const name of ["enter","exit"]){
      const value=input(p[name],v=>edit(()=>data[name]=v),"number");
      value.min=0;value.max=60;
      s.append(field(readable(name)+" (seconds)",value));
    }
    s.append(row(el("span","","Start active"),input(p.initial||false,v=>edit(()=>data.initial=v),"checkbox")));
  }
  if(p.args){
    const group=section("Connections");p.args.forEach((v,i)=>group.append(argument(p,i)));
  }else{
    const s=section("Starting value");s.append(previewControl(p));showKeyframes(p);
  }
  if(p.kind==="node"){
    const n=section(),note=el("textarea");
    note.value=typeof p.note==="string"?p.note:"";note.placeholder="Add a note for this node";
    note.onchange=()=>edit(()=>g().nodes.find(x=>x.id===p.id).note=note.value);
    n.append(field("Notes",note));
  }
  const footer=section();
  if(p.kind!=="output")footer.append(btn("Expose as output",()=>insert("output",p.id),"subtle","output"));
  footer.append(btn("Remove "+p.kind,()=>removePart(p.id),"warn","trash"));
}
function uniqueId(seed,used){
  seed=seed.substring(0,52);
  let name=seed,index=2;while(used.includes(name))name=seed+index++;
  return name;
}
function insert(op,from=null){
  modal.close();focusAt(null);
  const selected=portBy(from||state.selection),source=selected?.kind==="output"?null:selected?.id;
  const dst=op==="output",hasState=op==="state",isInput=op==="input";
  const name=uniqueId(dst?(source||"value"):isInput?"inputValue":hasState?"layer":op+"Value",
                     dst?Object.keys(g().outputs):ports().map(t=>t.id));
  const id=dst?"@"+name:name;
  edit(()=>{
    if(dst)g().outputs[name]=source??0;
    else if(isInput)g().inputs[name]="float";
    else if(hasState)(g().states??=[]).push({id,enter:.2,exit:.3});
    else{
      const args=Array.from({length:state.catalogue.operators[op]},(_,k)=>k===0&&source?source:op==="and"||op==="or"||op==="not"||op==="select"&&k===0?false:op==="smoothstep"&&k===1||op==="div"&&k===1||op==="mul"&&k===1?1:0);
      g().nodes.push({id,op,args});
    }
    const base=source&&state.pos.get(source);
    let x=base?base[0]+W+gap:(canvas.clientWidth/2-state.pan[0])/state.scale-W/2;
    let y=base?base[1]:(canvas.clientHeight/2-state.pan[1])/state.scale-50;
    while([...state.pos.values()].some(([u,v])=>Math.abs(u-x)<W+12&&Math.abs(v-y)<145))y+=168;
    state.pos.set(id,[x,y]);saveLayout();state.selection=id;state.tab="properties";
  });
  const xy=state.pos.get(id);
  if(xy){
    const [x,y]=xy.map((v,i)=>v*state.scale+state.pan[i]);
    if(x<0||x+W*state.scale>canvas.clientWidth||y<46||y+160*state.scale>canvas.clientHeight)fit();
  }
}
function palette(){
  const box=showModal("Add node");
  const find=el("input");find.placeholder="Search operations";find.type="search";find.setAttribute("aria-label","Search operations");
  const list=el("div","palette");box.append(find,list);
  const draw=()=>{
    list.replaceChildren();
    const kinds=["input","output",...(!emitsMetal(g())?["state"]:[])];
    for(const op of [...kinds,...Object.keys(state.catalogue.operators)]){
      const title=labelOp(op);
      if(!(title+" "+op).toLowerCase().includes(find.value.toLowerCase()))continue;
      const item=btn(title,()=>insert(op),"",kinds.includes(op)?op:"node");
      if(state.catalogue.operators[op])item.append(el("small","",state.catalogue.operators[op]+" in"));
      list.append(item);
    }
  };draw();find.oninput=draw;
  find.onkeydown=e=>{if(e.key==="Enter")list.querySelector("button")?.click();};find.focus();
}
function newGraph(copy=false){
  if(state.saving)return;
  const box=showModal(copy?"Save a copy":"New graph");
  const name=input(copy?uniqueId(g().name+"Copy",state.catalogue.graphs.map(x=>x.name)):"",()=>{});
  name.placeholder="e.g. HeadTurn";
  const domain=select(state.catalogue.domains.map(d=>[d,domainLabel(d)]),copy?g().domain:"animation",syncTarget);
  const target=select([["cpu","C++"],["gpu","C++ and Metal"]],copy&&emitsMetal(g())?"gpu":"cpu",()=>{});
  const choice=field("Generate",target);
  function syncTarget(){choice.hidden=!state.catalogue.shaderOptIn.includes(domain.value);}
  syncTarget();
  const notice=el("p","","Enter a name starting with an uppercase letter. Use only letters, digits and underscores.");
  box.append(field("Graph name",name),field("Domain",domain),choice,notice);
  const confirmNew=()=>{
    try{
      const id=newName(name.value);
      if(!/^[A-Z]/.test(id))throw Error("Start the name with a capital letter.");
      if(state.catalogue.graphs.some(t=>t.name.toLowerCase()===id.toLowerCase()))throw Error("That name is in use.");
      if(!copy&&dirty()&&!confirm("Discard the current draft?"))return;
      const doc=copy?clone(g()):{version:1,inputs:{value:"float"},nodes:[],outputs:{result:"value"}};
      doc.name=id;doc.domain=domain.value;
      if(!choice.hidden&&target.value==="gpu")doc.gpu=true;
      else delete doc.gpu;
      if(emitsMetal(doc)&&(doc.states?.length||doc.springs?.length))throw Error("A graph with states or springs needs a C++ only target.");
      doc.uuid=crypto.randomUUID();modal.close();state.loading++;load(doc,null);
    }catch(err){notice.style.color="var(--danger)";notice.textContent=err.message;}
  };
  box.append(btn(copy?"Create copy":"Create graph",confirmNew,"gold","plus"));
  name.onkeydown=e=>{if(e.key==="Enter")confirmNew();};name.focus();name.select();
}


// Trace presentation. Scrubbing never advances a running game.
function readFrame(){
  const data=state.trace?.rows[state.frame];
  state.displays=state.displays.filter(n=>n.isConnected);
  for(const node of state.displays){
    const value=data?.[node.dataset.value];
    node.textContent=format(value);node.title=Array.isArray(value)?value.join(", "):String(value??"Waiting for trace");
  }
  $("scrub").value=state.frame;
  $("cursor").style.left=(state.frame/120*100)+"%";
  $("time").textContent=(state.frame/60).toFixed(2)+" s   ·   "+state.frame+" f";
  document.querySelectorAll("#details .frame").forEach(k=>k.textContent="Frame "+state.frame);
}
function drawPlot(){
  const c=$("trace"),dpr=window.devicePixelRatio||1,rect=c.getBoundingClientRect();
  const w=rect.width,h=rect.height;
  if(w<1||h<1)return;
  c.width=w*dpr;c.height=h*dpr;
  const ctx=c.getContext("2d");ctx.scale(dpr,dpr);ctx.lineWidth=1;ctx.strokeStyle="#343c40";
  ctx.beginPath();for(let i=0;i<=8;++i){const x=Math.round(w*i/8)+.5;ctx.moveTo(x,0);ctx.lineTo(x,h);}
  for(let i=0;i<=3;++i){const y=Math.round((h-1)*i/3)+.5;ctx.moveTo(0,y);ctx.lineTo(w,y);}ctx.stroke();
  $("legend").replaceChildren();
  if(!state.trace)return;
  let keys=Object.keys(g().outputs).map(k=>"@"+k);
  if(state.pin&&own(state.trace.types,state.pin))keys=[state.pin,...keys.filter(k=>k!==state.pin)];
  const series=[];
  for(const key of keys){
    const channels=state.trace.types[key]==="float3"?[0,1,2]:[-1];
    for(const j of channels){
      if(series.length>=4)break;
      const values=state.trace.rows.map(s=>Number(j<0?s[key]:s[key][j]));
      series.push({key,name:sourceName(key)+(j<0?"":"."+"xyz"[j]),values});
    }
  }
  let lo=Infinity,hi=-Infinity;
  for(const s of series){lo=Math.min(lo,...s.values);hi=Math.max(hi,...s.values);}
  lo=Math.min(lo,0);hi=Math.max(hi,1);
  series.forEach((s,i)=>{
    const colour=plotColours[i],selected=state.pin===s.key;
    const key=btn(s.name,()=>{choose(s.key);state.pin=selected?null:s.key;inspector();drawPlot();});
    key.title="Inspect "+s.name+" · "+format(Math.min(...s.values))+" – "+format(Math.max(...s.values));
    key.style.setProperty("--series",colour);$("legend").append(key);
    ctx.strokeStyle=colour;ctx.lineWidth=selected?2.5:1.65;ctx.lineJoin="round";
    ctx.beginPath();s.values.forEach((v,j)=>{
      const x=w*j/(s.values.length-1),y=h-5-(v-lo)/(hi-lo)*(h-10);
      if(!j)ctx.moveTo(x,y);else ctx.lineTo(x,y);
    });ctx.stroke();
  });
  ctx.fillStyle="#dfc9a4";
  for(const f of new Set(state.sample.keys.map(k=>k.frame))){
    ctx.save();ctx.translate(w*f/120,h-2);ctx.rotate(Math.PI/4);ctx.fillRect(-2,-2,4,4);ctx.restore();
  }
}
function stop(){
  state.playing=false;cancelAnimationFrame(state.playback);
  $("play").replaceChildren(glyph("play"));
}
function seek(n,update){
  state.frame=Math.max(0,Math.min(120,n));readFrame();
  if(update&&state.tab==="properties"&&["input","state"].includes(portBy(state.selection)?.kind)){
    const offset=$("details").scrollTop;inspector();$("details").scrollTop=offset;
  }
}
function play(){
  if(state.playing){stop();seek(state.frame,true);return;}
  if(!state.trace)return;
  const start=performance.now(),first=state.frame===120?0:state.frame;
  state.playing=true;$("play").replaceChildren(glyph("pause"));
  function update(t){
    if(!state.playing)return;
    seek(first+Math.max(0,Math.round((t-start)*.06)),false);
    if(state.frame===120){stop();seek(120,true);return;}
    state.playback=requestAnimationFrame(update);
  }
  state.playback=requestAnimationFrame(update);
}
async function codeView(metalFirst=false){
  const box=showModal("Compiled source",true);
  box.append(el("p","","Generating source…"));
  try{
    const result=await request("code",{graph:g()});if(!modal.open)return;
    const pre=el("pre","",metalFirst===true&&result.metal?result.metal:result.cpp),tabs=el("div","pair");
    tabs.append(btn("C++",()=>pre.textContent=result.cpp,"subtle"));
    if(result.metal)tabs.append(btn("Metal",()=>pre.textContent=result.metal,"subtle"));
    box.replaceChildren(tabs,pre);
  }catch(error){box.replaceChildren(el("p","",error.message));}
}
function help(){
  const body=showModal("Using Graph Studio");
  for(const [title,detail] of [
    ["Build a graph","Use + in Library to create a graph. Add nodes with K. Select a node to edit its name, values and connections. Expose an operation as an output to make it part of the result."],
    ["Connect ports","Drag a right socket to an input on the left of a node, or click the two sockets in order. Inspector also accepts literals. Escape cancels a wire. Every operation must contribute to an output."],
    ["Inspect a transition","In Inputs, set starting values. Select a state or input, scrub to a frame and set a key. Multiple states can overlap. Pin a node to see its trace. Space plays the two-second preview. Left and right move one frame."],
    ["Preview and save","Quick preview evaluates the draft at 60 samples per second. Compiled C++ values replace it when ready. For a shader, use Check in game to test the Metal code too. Keep a sequence as a scenario to save it with the graph. Saving rebuilds the source under the project lock. The game uses changes at its next build."],
    ...(state.catalogue?.shaderRecipe?[["Check in game","For graphs with Metal output, use Check in game or ⌘Enter to compile the draft with the project’s shaders. No graph files change. Save runs the same check. If you rename a required output, restore its name or update the caller before saving."]]:[]),
    ["Navigate","Drag the background to pan. Scroll to zoom. F fits the graph. G focuses on the selected node and its direct connections. Move nodes in the full view to save the layout. Double-click a node to reopen Inspector. Click the Saint Orra mark to toggle Library. Use ⌘Z to undo and ⇧⌘Z to redo."]
  ])body.append(el("h2","",title),el("p","",detail));
}
for(const t of ["0.00","0.25","0.50","0.75","1.00","1.25","1.50","1.75","2.00 s"])$("ticks").append(el("span","",t));
$("create").onclick=()=>newGraph();$("copy").onclick=()=>newGraph(true);$("save").onclick=save;
$("checkShader").onclick=checkShader;$("code").onclick=codeView;$("help").onclick=help;$("add").onclick=palette;
$("undo").onclick=()=>historyStep(state.undo,state.redo);$("redo").onclick=()=>historyStep(state.redo,state.undo);
$("focusGraph").onclick=()=>focusCommand(state.full&&state.selection===state.center?null:state.selection);
$("arrange").onclick=()=>{focusAt(null);edit(()=>{layout(false,true);saveLayout();},{geometry:true});fit();};
$("filter").oninput=library;
$("properties").onclick=()=>{state.tab="properties";inspector();readFrame();};
$("values").onclick=()=>{state.tab="values";inspector();};
$("scenario").onchange=()=>{scenario(+$("scenario").value);inspector();schedule(0);};
$("start").onclick=()=>{stop();seek(0,true);};$("step").onclick=()=>{stop();seek(state.frame+1,true);};
$("play").onclick=play;$("scrub").oninput=()=>{stop();seek(+$("scrub").value,false);};
$("scrub").onchange=()=>seek(state.frame,true);
$("fit").onclick=showAll;$("scale").onclick=()=>zoom(1/state.scale);$("zoomIn").onclick=()=>zoom(1.2);$("zoomOut").onclick=()=>zoom(1/1.2);
$("brand").onclick=()=>document.body.classList.toggle(innerWidth<=990?"peek":"noLibrary");
$("showInspector").onclick=()=>document.body.classList.toggle(innerWidth<=740?"edit":"noInspector");
window.addEventListener("beforeunload",e=>{if(dirty()||pendingName()){e.preventDefault();e.returnValue="";}});
document.addEventListener("keydown",e=>{
  if(modal.open||!g())return;
  const k=e.key.toLowerCase(),cmd=e.metaKey||e.ctrlKey;
  if(cmd&&(k==="s"||k==="enter"&&gameShader())){
    e.preventDefault();
    if(e.target.matches?.("input,textarea,select"))e.target.blur();
    if(k==="s")save();else checkShader();
    return;
  }
  if(/^(INPUT|TEXTAREA|SELECT)$/.test(e.target.tagName))return;
  if(cmd&&k==="z"){e.preventDefault();$(e.shiftKey?"redo":"undo").click();}
  else if(e.key==="Escape"){state.wire=null;links();tip();document.body.classList.remove("edit","peek");}
  else if(!cmd&&k==="f")showAll();
  else if(!cmd&&k==="g")$("focusGraph").click();
  else if(!cmd&&k==="k"){e.preventDefault();palette();}
  else if(!cmd&&k==="/"){e.preventDefault();document.body.classList.remove("noLibrary");document.body.classList.add("peek");$("filter").focus();}
  else if(k===" "){e.preventDefault();play();}
  else if(k==="arrowright"||k==="arrowleft"){e.preventDefault();stop();seek(state.frame+(k==="arrowright"?1:-1),true);}
  else if(k==="delete"||k==="backspace"){e.preventDefault();removePart(state.selection);}
});
new ResizeObserver(()=>{if(g()){fit();drawPlot();}}).observe(canvas);
async function boot(){
  try{
    state.catalogue=await request("catalogue");
    const items=state.catalogue.graphs;
    const initial=items.find(x=>x.name==="GazeBlend")||items.find(x=>!x.issue);
    if(!initial)throw Error("No working graphs in library");
    await openGraph(initial.name);
  }catch(error){state.issue=error.message;status("Unavailable","error");tip();}
}
boot();
