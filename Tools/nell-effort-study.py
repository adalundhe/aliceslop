#!/usr/bin/env python3
"""Build an offline, frame-linked review beside the published dash-jump film."""
import argparse
import json
import math
from pathlib import Path
import re
import runpy
import subprocess

ROOT = Path(__file__).resolve().parents[1]
MOVIE = "Nell-Yard-Dash-Jump.mp4"


def paths():
    # Same indexing as UpdateEffort. Limb and wall rows have two sides.
    header = (ROOT / "AliceSlop/Source/AliceSlop/OrraTissueData.h").read_text()

    def rows(section):
        block = header.split(f"FUnit {section}[", 1)[1].split("};", 1)[0]
        return re.findall(r"// ([^\n]+)", block)

    names = {"GluteMax": "Gluteus maximus", "GluteMed": "Gluteus medius", "GluteMin": "Gluteus minimus",
             "Brevis": "Adductor brevis", "RectusFemoris": "Rectus femoris", "TFL": "Tensor fasciae latae",
             "SCM": "Sternocleidomastoid", "PecMinor": "Pectoralis minor", "Levator": "Levator scapulae",
             "Tibialis": "Tibialis anterior", "TibPosterior": "Tibialis posterior", "Latissimus": "Latissimus dorsi"}
    labels = []
    limbs = rows("Limb")
    for index, key in enumerate(limbs):
        group = "Leg" if index < limbs.index("Biceps") else "Torso" if key == "SCM" else "Arm"
        labels.extend((group, names.get(key, key) + " · " + side) for side in ("L", "R"))
    labels.extend(("Torso", key.replace(".", " · ")) for key in rows("Axial"))
    labels.extend(("Torso", key + " · " + side) for key in rows("Wall") for side in ("L", "R"))
    if len(labels) != 112 or len(set(labels)) != 112:
        raise ValueError("Muscle path layout changed. Check OrraWork.inl before labelling this capture.")
    return labels


def study(log):
    reader = runpy.run_path(str(Path(__file__).with_name("check-nell-jump-recordings.py")))
    data, _ = reader["records"](log, 11)
    labels = paths()

    def sample(stream, frame, size, key=""):
        values = list(map(float, data.get((stream, frame, key), "").split()))
        if len(values) != size or not all(map(math.isfinite, values)):
            raise ValueError(f"Missing or invalid {stream} {key} at frame {frame}")
        return values

    traces, endurance, loads, events = [], [], [[] for _ in labels], []
    grounded = True
    for i in range(480):
        running, age, *body, count = sample("EFFORT", i, 11)
        breath = sample("BREATH", i, 5)
        if count != len(labels) or not all(0 <= v <= 1 for v in body + breath):
            raise ValueError(f"Invalid exertion or breathing at frame {i}")
        traces.append(body + breath)
        endurance.append(reader["endurance"](data["ENDURANCE", i, ""], i))
        if i % 12 == 0:
            for k, series in enumerate(loads):
                index, value = sample("FATIGUE", i, 2, str(k))
                if index != k or not 0 <= value <= 1:
                    raise ValueError(f"Invalid fatigue path {k} at frame {i}")
                series.append(value)
        ground = data["COURSE", i, ""].split()[2] == "1"
        _, press, linked, _ = sample("DASH_JUMP", i, 4)
        if running and not events:
            events.append(("Dash", i))
        if press:
            events.append(("Gather" if linked else "Return" if i < 335 else "Vertical", i))
        if linked and ground != grounded:
            events.append(("Touchdown" if ground else "Takeoff", i))
        if ("ROLL_HAND", i, "") in data and ("ROLL_HAND", i-1, "") not in data:
            events.append(("Palm", i))
        if i and age < 0 <= previous_age:
            events.append(("Exit", i))
        grounded, previous_age = ground, age
    if [name for name, _ in events] != ["Dash", "Gather", "Takeoff", "Touchdown", "Palm", "Exit", "Return", "Vertical"]:
        raise ValueError(f"Unverified dash sequence in {log.name} — check the recording first")
    return dict(labels=labels, traces=list(zip(*traces)), endurance=list(zip(*endurance)), loads=loads, events=events)


PAGE = r"""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Nell · Exertion study</title>
<style>
:root{color-scheme:dark;--ink:#f3ede4;--sub:#acb7be;--line:#324049;--gold:#edbe7a;--sea:#74d7cb}
*{box-sizing:border-box} body{margin:0;background:#0e151b;color:var(--ink);font:14px/1.45 system-ui,sans-serif;font-variant-numeric:tabular-nums}
main{max-width:1600px;padding:clamp(15px,3vw,48px);margin:auto}header,.row,.controls,nav,.key{display:flex;align-items:center;gap:9px;flex-wrap:wrap}
header,.row{justify-content:space-between}header{margin-bottom:22px}.tag,small{color:var(--sub);font-size:12px}
.tag{color:var(--gold);letter-spacing:.17em;text-transform:uppercase;font-weight:650;font-size:11px}
h1{font:400 clamp(28px,3vw,44px)/1.2 Georgia,serif;letter-spacing:-.025em;margin:6px 0 0}h2{font-size:15px;font-weight:550;margin:0}
.layout{display:grid;grid-template-columns:1.35fr 1fr;gap:clamp(20px,2.8vw,42px)}article,aside{min-width:0}
video{display:block;width:100%;aspect-ratio:16/9;background:#05080a;border-radius:6px;cursor:pointer}
button,select{background:#1a252e;color:inherit;border:1px solid var(--line);border-radius:5px;font:inherit;padding:6px 11px;cursor:pointer;max-width:100%}
button:hover,select:hover,button.active{border-color:var(--gold);color:var(--gold)}button:focus-visible,select:focus-visible,input:focus-visible{outline:2px solid var(--sea)}
#play{background:var(--gold);color:#171d21;border:0;min-width:70px;font-weight:650}
input{display:block;margin:12px 0;accent-color:var(--gold);width:100%;cursor:pointer}
.readout{margin-left:auto;font:13px ui-monospace,monospace}nav{margin:17px 0;gap:6px}nav button{background:transparent;font-size:12px;padding:5px 8px}
section{border-top:1px solid var(--line);padding:14px 0 16px}.key{font-size:12px;gap:6px 14px;margin:5px 0 9px;color:var(--sub)}
.key b{font-weight:550;margin-left:4px}.plot{position:relative;cursor:crosshair;background:repeating-linear-gradient(90deg,#27343c 0 1px,transparent 1px 12.5%),linear-gradient(#19232a,#121b22)}
.plot:after{position:absolute;inset:50% 0 auto;height:1px;background:#34434c;content:"";pointer-events:none;z-index:0}
svg{display:block;width:100%;height:clamp(82px,10.5vh,136px);position:relative;z-index:1;overflow:visible}
.cursor{position:absolute;inset:0 auto 0 var(--x);border-left:1px solid #fff;opacity:.8;pointer-events:none;z-index:2}
.axis{display:flex;justify-content:space-between;color:var(--sub);font-size:11px;padding-top:5px}
#local{margin-top:18px}#path{flex:1;min-width:165px}#problem{color:#ffac96}footer{color:var(--sub);font-size:12px;border-top:1px solid var(--line);padding-top:14px}
@media(max-width:940px){.layout{grid-template-columns:1fr;gap:0}main{max-width:770px}.readout{font-size:12px}}
</style>
<main>
<header><div><div class="tag">Rehearsal Yard &nbsp; / &nbsp; Movement study</div><h1>Nell · Dash jump</h1></div>
<small>8 seconds &nbsp; / &nbsp; 60 fps &nbsp; / &nbsp; 112 muscle paths</small></header>
<div class="layout"><article>
<video id="film" preload="auto" playsinline src="Nell-Yard-Dash-Jump.mp4" aria-label="Nell’s dash jump and two comparison jumps"></video>
<div id="problem" role="alert"></div>
<input id="scrub" type="range" min="0" max="479" value="0" aria-label="Film frame">
<div class="controls"><button id="play">Play</button><button id="prev" aria-label="Previous frame">−1</button><button id="next" aria-label="Next frame">+1</button>
<select id="speed" aria-label="Playback speed"><option value="1">1×</option><option value=".5">½×</option><option value=".25">¼×</option></select>
<span class="readout" id="clock"></span></div>
<nav id="marks" aria-label="Jump to event"></nav>
<small>Space plays or pauses. The arrows step a frame. Hold Shift to step 12 frames. Click a trace to seek.</small>
<section id="local"><div class="row"><h2>Muscle fatigue</h2><small id="stamp"></small></div>
<div class="controls" style="margin:12px 0"><select id="region" aria-label="Region"><option>Leg</option><option>Torso</option><option>Arm</option></select>
<select id="path" aria-label="Muscle path"></select></div><div id="muscle"></div>
<small>Each step holds the last recorded sample. The scale adapts to this path’s peak.</small></section>
</article><aside id="charts"></aside></div>
<footer>Model estimates from the recorded motion. Whole-body curves span 0–100% except heart rate, which spans 60–190 bpm.
Uptake tracks oxygen use above rest. Lactate is a relative index. Breaths per minute come from the animated respiratory cycle.
The dash cost check includes the burst reserve, outstanding debt and central drive. A full reserve alone cannot guarantee another dash.
Nell also needs ground contact and a free movement state. Only a forward running dash can lead into the long jump.</footer>
</main>
<script>
const {labels,traces,endurance,loads,events}=__DATA__;
const [heart,fuel,central,heat,debt,canPay]=endurance;
const $=id=>document.getElementById(id), film=$('film'), path=$('path'), region=$('region');
const gold='#edbe7a', sea='#74d7cb', rose='#f59f9a', blue='#a4baff';
const percent=v=>(100*v).toFixed(1)+'%';
const finePercent=v=>(100*v).toFixed(3)+'%';
let current=0,drawMuscle;
function chart(host,title,lines,local=false){
  const scale=local ? Math.max(.001,Math.ceil(Math.max(...lines[0][1])*1000)/1000) : 1;
  const section=document.createElement('section');
  section.innerHTML='<div class="row"><h2>'+title+'</h2><small></small></div><div class="key"></div>'+
    '<div class="plot"><svg viewBox="0 0 480 100" preserveAspectRatio="none" aria-hidden="true"></svg><i class="cursor"></i></div>'+
    '<div class="axis"><span>0 s</span><span>2</span><span>4</span><span>6</span><span>8 s</span></div>';
  host.append(section);
  const svg=section.querySelector('svg'),extra=section.querySelector('small');
  section.querySelector('.plot').onclick=e=>{
    const rect=e.currentTarget.getBoundingClientRect();
    seek(Math.floor((e.clientX-rect.left)*480/rect.width));
  };
  const readings=lines.map(([name,values,tint,format=percent,level=v=>v])=>{
    const key=document.createElement('span'),value=document.createElement('b');
    key.textContent=name; value.style.color=tint; key.append(value); section.querySelector('.key').append(key);
    const read=f=>value.textContent=format(values[local?Math.floor(f/12):f]);
    if(!level)return read;
    const d=values.map((v,i)=>local ? (i?'V':'M0 ')+(100-100*v/scale)+'H'+(i+1)*12 :
        (i?'L':'M')+i+' '+(100-100*level(v))).join('');
    const line=document.createElementNS('http://www.w3.org/2000/svg','path');
    line.setAttribute('d',d); line.setAttribute('stroke',tint); line.setAttribute('stroke-width','1.8');
    line.setAttribute('fill','none'); line.setAttribute('vector-effect','non-scaling-stroke'); svg.append(line);
    return read;
  });
  if(local)extra.textContent='Scale 0–'+percent(scale);
  return f=>{
    readings.forEach(read=>read(f));
    if(title==='Breathing')extra.textContent=(traces[8][f]*60).toFixed(1)+' breaths/min';
    if(title==='Endurance')extra.textContent=canPay[f]?'Dash cost covered':'Dash cost exceeds capacity';
  };
}
const panel=$('charts');
const render=[
  chart(panel,'Movement',[['Burst',traces[0],gold],['Leg strain',traces[1],rose],['Form',traces[2],sea]]),
  chart(panel,'Endurance',[
    ['Heart',heart,rose,v=>v.toFixed(1)+' bpm',v=>(v-60)/130],['Burst debt',debt,gold],
    ['Fuel',fuel,'inherit',finePercent,null],['Central fatigue',central,'inherit',finePercent,null],
    ['Heat stress',heat,'inherit',finePercent,null]]),
  chart(panel,'Metabolism',[['Uptake',traces[4],sea],['Lactate',traces[5],rose],['Warmth',traces[6],gold],['Flush',traces[7],blue]]),
  chart(panel,'Breathing',[['Demand',traces[3],gold],['Lung volume',traces[10],sea],['Collar lift',traces[11],blue]])
];
function readFrame(f){
  current=Math.max(0,Math.min(479,f)); $('scrub').value=current;
  document.body.style.setProperty('--x',100*current/480+'%');
  $('clock').textContent=(current/60).toFixed(3)+' s · F'+String(current).padStart(3,'0');
  $('stamp').textContent='Path '+path.value+' · Sample F'+Math.floor(current/12)*12;
  render.forEach(draw=>draw(current));
  drawMuscle(current);
  [...$('marks').children].forEach((btn,i)=>btn.classList.toggle('active',events[i][1]<=current && (!events[i+1] || events[i+1][1]>current)));
}
path.onchange=()=>{
  $('muscle').replaceChildren();
  drawMuscle=chart($('muscle'),'', [['Load',loads[+path.value],sea]],true);
  readFrame(current);
};
region.onchange=()=>{
  path.replaceChildren();
  labels.forEach(([group,label],i)=>{if(group===region.value)path.add(new Option(label,i))});
  path.onchange();
};
function seek(f){
  film.pause();readFrame(f);
  film.currentTime=(current+.25)/60;
}
events.forEach(([name,f])=>{
  const btn=document.createElement('button');btn.textContent=name;btn.onclick=()=>seek(f);
  btn.title='Frame '+f; $('marks').append(btn);
});
$('play').onclick=film.onclick=()=>{
  if(!film.paused)return film.pause();
  if(current===479)seek(0);
  film.play().catch(e=>{if(e.name!=='AbortError')$('problem').textContent=e.message});
};
$('prev').onclick=()=>seek(current-1);$('next').onclick=()=>seek(current+1);
$('speed').onchange=e=>film.playbackRate=+e.target.value;
$('scrub').oninput=e=>seek(+e.target.value);
document.onkeydown=e=>{
  if(e.target.matches('select,input') || e.metaKey || e.ctrlKey || e.altKey)return;
  if(e.code==='Space'){e.preventDefault();$('play').click()}
  if(['ArrowLeft','ArrowRight'].includes(e.key)){e.preventDefault();seek(current+(e.shiftKey?12:1)*(e.key==='ArrowLeft'?-1:1))}
};
film.onplay=()=>{$('play').textContent='Pause'};
film.onpause=()=>{$('play').textContent='Play'};
film.onended=()=>readFrame(479);
film.onerror=()=>$('problem').textContent='Keep Nell-Yard-Dash-Jump.mp4 beside this review.';
region.onchange();
if('requestVideoFrameCallback' in film){
  function presented(_,info){
    if(!film.paused && !film.seeking)readFrame(Math.round(info.mediaTime*60));
    film.requestVideoFrameCallback(presented);
  }
  film.requestVideoFrameCallback(presented);
}else{
  film.addEventListener('play',function advance(){
    if(!film.paused){readFrame(Math.floor(film.currentTime*60));requestAnimationFrame(advance)}
  });
}
</script></html>"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log", type=Path, default=ROOT / "AliceSlop/Saved/NellDashJump.log")
    parser.add_argument("--output", type=Path, default=ROOT / "Previews/Nell-Effort.html")
    args = parser.parse_args()
    movie = args.output.with_name(MOVIE)
    stamp = subprocess.check_output(["ffprobe", "-v", "error", "-select_streams", "v:0",
                                     "-show_entries", "stream=avg_frame_rate,nb_frames", "-of", "csv=p=0",
                                     str(movie)], text=True).strip()
    if stamp != "60/1,480":
        raise ValueError(f"Expected 480 frames at 60 fps in {movie}, found {stamp}")
    data = json.dumps(study(args.log), separators=(",", ":"), allow_nan=False).replace("<", r"\u003c")
    args.output.write_text(PAGE.replace("__DATA__", data), encoding="utf-8")
    print(f"Wrote {args.output} from {args.log}")


if __name__ == "__main__":
    main()
