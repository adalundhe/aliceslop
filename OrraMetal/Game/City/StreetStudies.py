from html import escape as h
from pathlib import Path
import hashlib, json, re
# Run at the repository root after verifying native movies and stills.
root=Path('Previews/Reviews/Environment')
series=('Foundry08','Casements11','Setts12','Wharf13','Tackle15','Parish16','Chambers18','Harbour19','Basins22','Meridian24','Basins24')
proof=Path('Saved/OrraMetal/Environment')
def digest(p):
 with p.open("rb") as stream:
  result=hashlib.sha256()
  for part in iter(lambda:stream.read(1024*1024),b""):
   result.update(part)
  return result.hexdigest()
def take(name):
 path=root/(name+'.mp4')
 log=proof/(name+'.proof')
 if not path.is_file() or not log.is_file():return ""
 lines=log.read_text()
 if not path.stat().st_size:raise ValueError(name)
 if "Movie SHA-256 "+digest(path) not in lines.splitlines():raise ValueError("Movie differs from proof "+name)
 data=json.JSONDecoder().raw_decode(next(i[9:] for i in lines.splitlines() if i.startswith("Settings ")))[0]
 args=data['options']
 walk=bool(args.get("--walk"))
 itinerary=args.get("--player-route")
 if itinerary and itinerary not in ("promenade","towpath"):raise ValueError("Unrecognised route in "+name)
 route=bool(itinerary)
 if not data.get("scripted") or (walk==route) or args.get("--width")!=3840:raise ValueError("Unknown camera "+name)
 station=str(args.get("--site","0"))
 site={"0":"Bell Street","3":"Black Conduit","9":"Lily Quay"}[station]
 if itinerary=="promenade":site="Promenade across four stream boundaries"
 if itinerary=="towpath":
  site="Towpath along Lily Quay"
  station="9"
 framing=(itinerary or "walk")+"-"+station+"-"+str(args.get("--climate","dry"))+"-"+str(args.get("--yaw","0"))+"-"+str(args.get("--zoom","1"))
 length=int(args["--frames"])
 times=proof/('Live-'+name+'.log')
 timed=times.is_file()
 display='No live sample for this camera.'
 build=re.search(r'Saint Orra build ([0-9a-f]{8})',lines)
 if timed:
  log=times.read_text()
  liveBuild=re.search(r'Saint Orra build ([0-9a-f]{8})',log)
  at=re.search(r'Presentation intervals n=(\d+) median ([.\d]+) ms p95 ([.\d]+) ms',log)
  miss=re.search(r'Presentation intervals p99.9 [^\n]+ over 1/30 s (\d+) of (\d+)',log)
  display='Live sample incomplete.'
  dropped=re.search(r'Presentation dropped (\d+),',log)
  if at and miss:
   display=f'Live window · {at[2]} ms median · {at[3]} ms p95 · {miss[1]} of {miss[2]} intervals over 33.33 ms'
  screen=re.search(r'Window submitted (\d+), completed (\d+), failed (\d+), presented (\d+)',log)
  if screen:display+=f' · {screen[4]} of {screen[1]} presented'
  if dropped and int(dropped[1]):display+=f' · {dropped[1]} dropped'
  if liveBuild and build and liveBuild[1]!=build[1]:display+=' · Different builds'
  if liveBuild:display+=' · Live build '+liveBuild[1]
 shot=proof/(name+'.log')
 if shot.is_file():
  gpu=re.search(r'GPU median ([.\d]+) ms p95 ([.\d]+) ms',shot.read_text())
  late=re.search(r'GPU over 1/30 s (\d+) of (\d+)',shot.read_text())
  if gpu:display+=f' · Export GPU {gpu[1]} ms median and {gpu[2]} ms p95'
  if late:display+=f' · {late[1]} of {late[2]} over 33.33 ms'
 if build:display+=' · Recording build '+build[1]
 return f'<option value="{name}" data-count="{length}" data-place="{station}" data-route="{int(route)}" data-path="{itinerary or "walk"}" data-framing="{h(framing,quote=True)}" data-timed="{int(timed)}" data-intervals="{h(display,quote=True)}">{name} · {site} · {length} frames</option>'
movies="".join(take(p) for p in ('Towpath35','Towpath32','Water35','Water31','Water29-Before','Basins24','Meridian24','Promenade19','Basins22','Harbour19','Chambers18','Parish16','Tackle15','Wharf13','Quarry14','Shelter13','Setts12','Casements11','Foundry08'))
# Paired native controls. A set is eligible only when all four runs were
# taken with matching camera, site, frame range, build and asset count.
def station(name,site,climate):
    folder = root/name
    manifest=folder/'frames.json'
    receipt=proof/(name+'.json')
    result=json.loads(receipt.read_text())
    index=json.loads(manifest.read_text())
    options=["--width","3840","--traverse","--site",str(site),"--climate",str(climate),"--frames","35","--capture-from","31"]
    if (digest(manifest)!=result['manifest_sha256'] or result['options']!=options or
        index['receipt']!=result['receipt'] or index['sparse'] or result['pictures']!=35 or
        result['width']!=3840 or result['height']!=2160 or result['pngs']!=4):
        raise ValueError("Unpaired film or mismatched receipt "+name)
    if len(index['frames'])!=4:raise ValueError("Missing readback "+name)
    for i,(f,file,pin) in enumerate(index['frames'],31):
        if f!=i or file!=f"{i:04d}.png" or digest(folder/file)!=pin:
            raise ValueError("Mismatched readback "+name)
    return result['receipt'].split()[3],result['ray_mode'],result['assets']
def stations():
    groups={}
    for manifest in sorted(root.glob('Wet[0-9]*/frames.json')):
        suffix=manifest.parent.name[3:]
        if not suffix.isnumeric():continue
        names=[('Calm',9,2180),('Gust',9,2375),('Wet',9,104),('Lock',3,104)]
        if not all((proof/(n+suffix+'.json')).is_file() for n,_,_ in names):continue
        captures={station(n+suffix,site,climate) for n,site,climate in names}
        if len(captures)!=1:raise ValueError("Mixed station recordings "+suffix)
        build,rays,assets=next(iter(captures))
        if not re.fullmatch('[0-9a-f]{64}',build):raise ValueError("Missing build")
        groups[suffix]=build[:8]
    if not groups: return ''
    return (Path('OrraMetal')/'WaterStudy.html').read_text().replace('__STATIONS__',json.dumps(groups))
waterPanel=stations()


images=['Vale','Gas','Quay','Terrace','Arch','Oriel','Sewer','Monuments','Storm']
def view(s):
 image=root/s/'0008.png'
 receipt=root/s/'frames.json'
 if not image.is_file() or not receipt.is_file():return False
 if [8,image.name,digest(image)] not in json.loads(receipt.read_text())['frames']:raise ValueError("Frame differs from receipt "+s)
 return True
def captures(family):
 return [(p+'-'+family) for p in series if view(p+'-'+family)]
labels={'Vale':'Daylight at the florist','Gas':'Lanterns at the florist','Quay':'Lily Quay','Terrace':'The court','Arch':'Gate and crossing','Oriel':'Warehouse return','Sewer':'Black Conduit','Monuments':'Burial walk','Storm':'The storm'}
groups=['EnvironmentAtlas','Masonry','Waterside','Plants','StreetReview','WindowStudy','Gutter','Drainage','StormResearch','RainAndStreet','Waterworks']
groups.extend(p for p in ('HarbourReview','Quarry','Bank','WharfLofts','Arcade','Interceptor','Cargo','Litter','Standpipe','Blind','Glazing','Forecourt','Plane','Habitat','Estate','Tributes','Crevices','Collector','Rodent','Promenade','Lighter','Bays','TideBook','Harbour','Season','Flight','RockDoves','Wildlife','Margins','Home','Ledger','Streetwork','QuayTimber','Cabinet','Sward','Rootwork','Wires') if (Path('OrraMetal')/(p+'.md')).is_file())
nav=''
record=''
seen=set()
for group in groups:
 content=(Path('OrraMetal')/(group+'.md')).read_text()
 title=content.splitlines()[0].strip('# ')
 links=[]
 for text,url in re.findall(r'\[([^\]\n]+)\]\((https?://[^)\s]+)\)',content):
  if url in seen:continue
  seen.add(url)
  links.append('<li><a href="'+h(url,quote=True)+'">'+h(text)+'</a><small>'+h(url.split('/')[2].removeprefix('www.'))+'</small></li>')
 record+='<details open><summary>'+h(title)+' <small>'+str(len(links))+'</small></summary><p><a href="../../../OrraMetal/'+group+'.md">Read the study and limitations</a></p><ul>'+''.join(links)+'</ul></details>'
for f in images:
 for s in captures(f):
  nav+='<option value="'+s+'">'+labels[f]+' · '+s.split('-')[0]+'</option>'
plates=captures("Vale")
assert plates and len(seen)>30
out='''<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Saint Orra · Street studies</title>
<style>
:root{color-scheme:dark;background:#101313;color:#f5ebdc;font-family:system-ui,sans-serif;line-height:1.55}
body{max-width:1370px;margin:4vw auto;padding:0 5vw}h1,h2,summary{font-family:Georgia,serif;font-weight:normal;letter-spacing:-.025em;line-height:1.14}h1{font-size:clamp(42px,7vw,114px);margin:.14em 0}h2{font-size:clamp(33px,4vw,60px);margin:1.3em 0 .3em}
header,small,footer{color:#cab18d}header{letter-spacing:.21em;font-size:.84rem}p{max-width:76ch;color:#c3cac4}
figure{margin:1.2em 0}img{width:100%;height:auto;display:block;background:#202623;aspect-ratio:16/9}a{color:#ede0c9;text-underline-offset:.25em;text-decoration-color:#836842}nav,figcaption{display:flex;gap:1rem;flex-wrap:wrap;align-items:center;justify-content:space-between;margin:1em 0}
select,input{max-width:100%;font:inherit;background:#222b28;color:inherit;padding:.6em;border:1px solid #625444;border-radius:0}input{width:min(28em,86vw)}
details{border-top:1px solid #4b493d;padding:1.25em 0}summary{font-size:clamp(24px,3.5vw,41px);cursor:pointer}summary small{font:15px system-ui}ul{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,19rem),1fr));padding:0;gap:1.2rem;list-style:none}li{min-width:0;overflow-wrap:anywhere}li small{display:block;margin-top:.4em}footer{border-top:1px solid #4b493d;padding:1.5em 0}a:hover{color:#d09554}

#compareFrame{position:absolute;inset:0;pointer-events:none;overflow:hidden;clip-path:inset(0 57% 0 0)}
#split{accent-color:#ddb780;flex:1;min-width:80px;cursor:ew-resize}#pairState{font-variant-numeric:tabular-nums}
#monitor{width:100%;aspect-ratio:16/9;overflow:hidden;position:relative;background:#090b0b}
video{position:absolute;display:block;aspect-ratio:16/9;width:100%;inset:0 auto auto 0}#counter{font-variant-numeric:tabular-nums}
.frames{display:flex;flex-wrap:wrap;gap:.4em}
button{color:#ebdeca;background:#2d3231;border:1px solid #71634c;padding:.5em .85em;border-radius:3px;cursor:pointer;font-size:.95em}
button:hover,button:focus-visible{background:#684d32;color:white}
.pair{position:relative;background:#191a19}
.pair #old{position:absolute;inset:0;clip-path:inset(0 55% 0 0);z-index:1}
#edge{accent-color:#ddb780;flex:1;min-width:80px;cursor:ew-resize}
</style>
<header>SAINT ORRA &nbsp; / &nbsp; ENVIRONMENT &nbsp; / &nbsp; FIELD NOTES</header>
<h1>Street studies</h1>
<p>Work in progress. Inspect the native street, then follow a reference back to its museum, archive or publication. Each study distinguishes viewed material, catalogue evidence and design choices.</p>
<figure><nav><label for="place">Native plates · 3840 × 2160</label><select id="place">'''+nav+'''</select></nav><a id="full"><img id="plate" alt="Selected gameplay frame"></a>
<figcaption><span id="title"></span><a id="original">Original PNG</a><a id="receipt">Frame receipt</a></figcaption><div id="compare">
  <div class="pair"><img id="old" alt="Earlier view"><img id="fresh" alt="Current view"></div>
  <nav><label for="edge" id="earlier">Earlier</label><input type="range" min="0" max="100" value="45" id="edge" aria-label="Portion of the frame showing the earlier view"><span id="later"></span></nav>
</div></figure>
'''+waterPanel+'''\n<h2>Motion review</h2>
<nav><label for="movie">Gameplay take</label><select id="movie">'''+movies+'''</select></nav>
<div id="monitor"><video controls muted playsinline preload="metadata" id="reel"></video>
<div id="compareFrame" hidden><video id="former" muted playsinline preload="none"></video></div></div>
<nav><label for="previousTake">Compare a paused frame</label><select id="previousTake"></select>
<label id="splitLabel" for="split" hidden>Other take on the left</label><input id="split" type="range" min="0" max="100" value="43" hidden>
<output id="pairState" aria-live="polite"></output></nav>
<nav><label for="finder">Inspect a region of the original recording</label><select id="finder"><option value="all">Full view</option><option value="wall">Wall · 740 × 492</option><option value="road">Road · 768 × 428</option><option value="splash">Cargo shadow · 1014 × 320</option><option value="canal">Wharf · 1344 × 720</option><option value="load">Sling · 1104 × 912</option><option value="sill">Shop · 1060 × 916</option><option value="freight">Painted boards · 760 × 960</option><option value="silhouette">Bank and birds · 704 × 576</option><option value="casting">Ward iron · 618 × 482</option></select>
<div class="frames"><button type="button" id="back">−1 frame</button><button type="button" id="next">+1 frame</button></div><output id="counter"></output></nav>
<nav><div class="frames"><button data-frame="0">Start</button><button data-frame="32" id="pulse">Flash · 32</button><button data-frame="56">Wall · 56</button><button data-frame="59">Wall · 59</button><button data-frame="69" id="rail">Rail · 69</button><button data-frame="119">Road · 119</button><button data-frame="179" id="last">End</button></div><a id="take">Open original take</a><a id="proof">Movie receipt</a><a id="live">Live timings</a></nav>
<p><output id="intervals"></output></p>
<p>All takes use a scripted 60 Hz clock at 4K. More than one system changed. On Bell Street, jump to the flash, then check the shaded wall to the right of the lamp. Switching takes preserves time and region for the same camera setup. Changes in the player's path can still move objects within the frame. Region inspection pauses the take. Use the frame buttons or return to full view to resume playback. The recorded cadence does not indicate live performance. <a href="../../../OrraMetal/StreetReview.md">Read the observations and timing</a></p>
<script>
const reel=document.getElementById('reel'), movie=document.getElementById('movie');
const finder=document.getElementById('finder'),monitor=document.getElementById('monitor');
function frameArea(){
 const [x,y,w,h]=({all:[0,0,3840,2160],wall:[2740,315,740,492],road:[2180,1170,768,428],splash:[0,1072,1014,320],canal:[470,102,1344,720],load:[0,0,1104,912],sill:[0,0,1060,916],freight:[0,190,760,960],silhouette:[3136,558,704,576],casting:[2250,1320,618,482]})[finder.value];
 monitor.style.aspectRatio=w+' / '+h;
 reel.style.width=(384000/w)+'%';reel.style.left=(-100*x/w)+'%';reel.style.top=(-100*y/h)+'%';
 former.style.cssText=reel.style.cssText;
 reel.controls=finder.value==='all';
}
finder.onchange=()=>{reel.pause();frameArea()};
function seek(frame){
 const index=Math.min(Number(movie.selectedOptions[0].dataset.count)-1,Math.max(0,frame));
 reel.pause();reel.currentTime=(index+.15)/60;
}
for(const [key,delta] of [['back',-1],['next',1]])document.getElementById(key).onclick=()=>seek(Math.floor(reel.currentTime*60)+delta);
reel.ontimeupdate=()=>{document.getElementById('counter').textContent='Frame '+Math.min(Number(movie.selectedOptions[0].dataset.count)-1,Math.floor(reel.currentTime*60))};
const refMenu=document.getElementById('previousTake'),former=document.getElementById('former');
const comparison=document.getElementById('compareFrame'),split=document.getElementById('split'),splitLabel=document.getElementById('splitLabel');
const pairState=document.getElementById('pairState');
let priorFraming='';
function matchingTakes(){
 const prev=refMenu.value,active=movie.selectedOptions[0];
 refMenu.replaceChildren(new Option('One recording',''));
 for(const o of movie.options){
  if(o.dataset.framing!==active.dataset.framing||o===active)continue;
  let item=new Option(o.value,o.value);
  item.dataset.count=o.dataset.count;
  refMenu.add(item);
  if(o.value===prev)item.selected=true;
 }
 refMenu.disabled=refMenu.options.length<2;
 compareStill();
}
function compareStill(){
 split.hidden=splitLabel.hidden=comparison.hidden=true;
 pairState.textContent='';
 if(!refMenu.value)return;
 if(!reel.paused){pairState.textContent='Pause to compare';return}
 if(reel.readyState<2||reel.seeking)return;
 const frame=Math.min(Number(movie.selectedOptions[0].dataset.count)-1,Math.floor(reel.currentTime*60));
 if(frame>=Number(refMenu.selectedOptions[0].dataset.count)){pairState.textContent='Outside the other take';return}
 const requested=refMenu.value+'.mp4';
 if(former.getAttribute('src')!==requested){
  former.preload='auto';
  former.src=requested;
  former.load();
  pairState.textContent='Loading '+refMenu.value;
  return;
 }
 if(!former.readyState||former.seeking)return;
 if(Math.floor(former.currentTime*60)!==frame){
  former.currentTime=(frame+.15)/60;
  return;
 }
 if(former.readyState<2)return;
 split.hidden=splitLabel.hidden=comparison.hidden=false;
 splitLabel.textContent=refMenu.value+' on the left';
 pairState.textContent=movie.value+' on the right · Frame '+frame;
}
refMenu.onchange=()=>{reel.pause();compareStill()};
split.oninput=()=>comparison.style.clipPath='inset(0 '+(100-Number(split.value))+'% 0 0)';
for(const event of ['seeking','play','pause','seeked','loadeddata'])reel.addEventListener(event,compareStill);
for(const event of ['loadedmetadata','seeked','loadeddata','canplay'])former.addEventListener(event,compareStill);
former.addEventListener('error',()=>{comparison.hidden=true;pairState.textContent='Other recording unavailable'});

function loadTake(){
 if(!movie.value)return;
 const option=movie.selectedOptions[0],frames=Number(option.dataset.count),wharf=option.dataset.place==='9',framing=option.dataset.framing;
 const at=Number.isFinite(reel.currentTime)&&framing===priorFraming?Math.min(reel.currentTime,(frames-1)/60):0;
 document.getElementById('intervals').textContent=option.dataset.intervals;
 document.getElementById('live').hidden=option.dataset.timed!=='1';
 document.getElementById('last').dataset.frame=String(frames-1);
 for(const key of document.querySelectorAll('[data-frame]'))key.hidden=Number(key.dataset.frame)>=frames||(wharf&&key.id!=='last'&&!['0','32','69'].includes(key.dataset.frame));
 document.getElementById('pulse').textContent=option.dataset.path==='towpath'?'Flash · 32':option.dataset.route==='1'?'Start · 32':wharf?'Approach · 32':'Flash · 32';
 document.getElementById('rail').textContent=option.dataset.path==='towpath'?'Turn · 69':option.dataset.route==='1'?'Run · 69':wharf?'Doors · 69':'Rail · 69';
 document.getElementById('last').textContent='End · '+(frames-1);
 if(framing!==priorFraming)finder.value='all';
 priorFraming=framing;
 frameArea();
 reel.pause();
 reel.onloadedmetadata=()=>{reel.currentTime=Math.min(reel.duration,at)};
 reel.src=movie.value+'.mp4';
 matchingTakes();
 document.getElementById('take').href=reel.src;
 const evidence='../../../Saved/OrraMetal/Environment/';
 document.getElementById('proof').href=evidence+movie.value+'.proof';
 document.getElementById('live').href=evidence+'Live-'+movie.value+'.log';
}
for(const key of document.querySelectorAll('[data-frame]'))key.onclick=()=>{
 seek(Number(key.dataset.frame));
};
movie.onchange=loadTake;loadTake();
</script>
<h2>Working observations</h2>
<p>At Lily Quay choose Water31, then Water29-Before and the Cargo shadow crop. Step through 30–37. The soft grey patch under a hard diagonal is strongest near the flash. In Towpath32, a separate player route, stay with the left side as the figure turns. The hull is hard to separate from its reflection. The stationary controls above use another view.</p>
<p>At 6:05.26 and 6:05.49 in <a href="https://www.youtube.com/watch?v=Z-hNpb8Ugq8&amp;t=365s">Death Stranding 2</a>, a narrow strip on the vehicle and a dim patch on the setts survive beneath a nearly black lamp post. At 6:13.11 the post still reads cleanly against the far haze. Interface graphics cover the lower centre. In Bell Street frame 32 the lightning return spreads across most of the right lane. Inspect its edge at frames 31 and 33 as well.</p>
<p>For rain, compare the spread of streak directions against still stone and over changing reflections. <a href="https://amt.copernicus.org/articles/11/1377/2018/amt-11-1377-2018.html#section3">Bringi and colleagues, figures 4 and 5</a> measured greater variability of drop speeds during a storm. Their measurements do not prescribe a universal speed spread for this street.</p>
<p>At the quay, look for paired doors beneath the upper windows. The contact test covered 54 distinct bays with three capsule radii. The gate stays closed. At Lily Quay, compare Harbour19 and Basins22 at frames 15, 40, 80 and 100. On the paused frame use the divider to check where shutters, cargo, the bank and shore birds actually differ. Equal frame numbers can still show different poses on the same clock. <a href="../../../OrraMetal/TideBook.md">See the site diary.</a> In the sewer, compare the revised ribs and the right-hand gas main with the earlier bare wall. <a href="../../../OrraMetal/HarbourReview.md">Read the findings and unresolved defects.</a></p>
<h2>Field books</h2><nav><label for="search">'''+str(len(seen))+''' source links</label><input type="search" id="search" placeholder="Find a subject, title or collection"></nav>'''+record+'''
<footer>All plates are local gameplay captures. External pages retain their own credits and rights. No generated concept imagery.</footer>
<script>
const menu=document.getElementById('place'), plate=document.getElementById('plate');
const compare=document.getElementById('compare'),edge=document.getElementById('edge'),old=document.getElementById('old'),fresh=document.getElementById('fresh');
function show(){
 const p=menu.value+'/',label=menu.selectedOptions[0].textContent;
 plate.alt=label;plate.src=p+'0008.png';document.getElementById('full').href=plate.src;document.getElementById('original').href=plate.src;
 document.getElementById('title').textContent=label;
 document.getElementById('receipt').href=p+'frames.json';
 const earlier=menu.options[menu.selectedIndex-1];
 const matched=earlier&&earlier.value.split('-')[1]===menu.value.split('-')[1];
 compare.hidden=!matched;plate.hidden=!!matched;plate.style.display=matched?'none':'block';
 if(matched){
   old.src=earlier.value+'/0008.png';fresh.src=plate.src;
   document.getElementById('earlier').textContent=earlier.value.split('-')[0];
   document.getElementById('later').textContent=menu.value.split('-')[0];
 }
}
edge.oninput=()=>old.style.clipPath='inset(0 '+(100-Number(edge.value))+'% 0 0)';
menu.value="'''+plates[-1]+'''";show();menu.onchange=show;
document.getElementById('search').oninput=e=>{let q=e.target.value.toLowerCase().trim();for(const d of document.querySelectorAll('details')){let hits=0;for(const item of d.querySelectorAll('li')){item.hidden=!item.textContent.toLowerCase().includes(q);hits+=!item.hidden}d.hidden=!!q&&!hits;if(q)d.open=true}};
</script></html>'''
(root/'StreetStudies.html').write_text(out)
print(len(seen),'source URLs and',nav.count('<option'),'verified plate paths')
