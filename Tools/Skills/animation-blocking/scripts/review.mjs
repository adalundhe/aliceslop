#!/usr/bin/env node
// Node 18+. No project or server dependency for the standalone viewer.
import {readFileSync,writeFileSync,mkdirSync,rmdirSync,rmSync} from "node:fs"
import {spawnSync} from "node:child_process"
import {join,resolve} from "node:path"
import {createRequire} from "node:module"
const [input,folder,mode] = process.argv.slice(2)
if(!input||!folder||(mode && !["--html-only","--check"].includes(mode)))
  throw Error("node scripts/review.mjs motion.json NEW_FOLDER [--html-only|--check]")
const asset = name=>new URL("../assets/"+name,import.meta.url)
const read = file=>readFileSync(file,"utf8")
const data=JSON.parse(read(input))
const wireStudy=createRequire(import.meta.url)("../assets/wire.js")
const {view,marks,esc}=wireStudy(data)
if(mode==="--check") {
  for(let k=0;k<data.frames.length;k++)
    if(/NaN|Infinity|undefined/.test(view(k,0,720,640)))throw Error("Invalid projection at "+k)
  console.log("Checked",data.frames.length,"samples")
  process.exit(0)
}
const out=resolve(folder)
mkdirSync(out) // A fresh directory keeps the earlier review intact.
const document=read(asset("viewer.html"))
  .replace("WIRE_CORE",()=>read(asset("wire.js")))
  .replace("TAKE_DATA",()=>JSON.stringify(data).replaceAll("<","\\u003c"))
writeFileSync(join(out,"review.html"),document)
console.log("Standalone viewer",join(out,"review.html"))
if(mode==="--html-only")process.exit(0)
function run(cmd,args,input){
  const proc=spawnSync(cmd,args,{input,encoding:null,maxBuffer:32*1024*1024})
  if(proc.error)throw proc.error
  if(proc.status!==0)throw Error(cmd+" failed. "+String(proc.stderr))
  return proc.stdout
}
const svg=(w,h,body)=>'<svg xmlns="http://www.w3.org/2000/svg" width="'+w+'" height="'+h+
  '" font-family="Helvetica,Arial,sans-serif"><rect width="100%" height="100%" fill="#0b141e"/>'+body+'</svg>'
const label=(x,y,t,size=18)=>'<text x="'+x+'" y="'+y+'" font-size="'+size+
  '" fill="#dceeee">'+esc(t)+'</text>'
function panel(i,yaw,x,y,w,h,name){
  return '<g transform="translate('+x+' '+y+')">'+view(i,yaw,w,h)+
    label(12,24,name+'   ·   F'+String(i).padStart(3,"0"))+'</g>'
}
function still(name,art){
  const png=run("rsvg-convert",["-f","png"],art)
  writeFileSync(join(out,name+".png"),png)
}
const heading=label(22,34,data.title.slice(0,65),24)+label(22,61,data.source.slice(0,110))
const cols=Math.min(marks.length,4)
for(const [key,yaw] of [["Profile",0],["Front",90],["Oblique",38],["Opposite",180]]){
  let body=heading
  for(const [j,f] of marks.entries())
    body+=panel(f,yaw,10+448*(j%cols),76+400*Math.floor(j/cols),438,390,key)
  still(key,svg(10+cols*448,76+400*Math.ceil(marks.length/cols),body))
}
if(data.frames.length===1)process.exit(0)
const temp=join(out,"frames")
mkdirSync(temp)
for(const [i] of data.frames.entries()){
  const a=heading+panel(i,0,16,78,908,806,"Profile")+panel(i,90,936,78,648,397,"Front")+
    panel(i,38,936,487,648,397,"Three-quarter")
  still(join("frames",String(i).padStart(6,"0")),svg(1600,900,a))
}
const common=["-v","error","-nostdin","-n","-threads","1"]
run("ffmpeg",[...common,"-framerate",String(data.fps),"-i",join(temp,"%06d.png"),
  "-an","-c:v","libx264","-threads","2","-preset","veryfast","-crf","16","-pix_fmt","yuv420p",
  "-movflags","+faststart",join(out,"review.mp4")])
const r=Math.min(20,data.fps)
run("ffmpeg",[...common,"-i",join(out,"review.mp4"),"-filter_complex_threads","1",
  "-filter_complex","fps="+r+",scale=800:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=96[p];[b][p]paletteuse=dither=none",
  "-loop",data.loop?"0":"-1",join(out,"review.gif")])
const meta=JSON.parse(run("ffprobe",["-v","error","-count_frames","-show_entries","stream=nb_read_frames,avg_frame_rate",
  "-select_streams","v:0","-of","json",join(out,"review.mp4")])).streams[0]
const [num,den]=meta.avg_frame_rate.split("/").map(Number)
if(+meta.nb_read_frames!==data.frames.length||Math.abs(num/den-data.fps)>.001)throw Error("Timing mismatch")
for(const [i] of data.frames.entries())rmSync(join(temp,String(i).padStart(6,"0")+".png"))
rmdirSync(temp)
console.log("Verified",meta.nb_read_frames,"film frames at",num/den,"fps. GIF preview at",r,"fps.")
