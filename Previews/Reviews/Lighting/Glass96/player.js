'use strict';
const $=id=>document.getElementById(id);
const descriptions={
 Lens96:['Quayside','Nell walks into the rain. Watch the rails and the edge of the roof through the flash. The sharp taps in the first cluster still sound mechanical.'],
 'D60-Walk':['Bell Street','The lamp slides out to the side as Nell passes under the arch. Fewer droplets hit the glass, and the original mix has a lower contact gain.'],
 'V61-Mantle':['Vault','The camera stays dry. Listen for the change under cover. The body and barrier are difficult to separate for much of this earlier take.'],
 'V61-Turns':['Turning','A dry filter in an active storm. Look for the bright diagonal strokes to the right of the turning silhouette.']
};
const primary=$('film'),second=$('compare');
let key='',record=null,events=[],audioMode='mute',experiment='tap',split=false,context=null,playing=null,request=0,current=0,viewRevision=0,pausedAt=-1;
const scripts={},buffers=new Map();
const sec=n=>(n/60).toFixed(3)+' s';
const status=t=>$('warning').textContent=t;
const movieTime=()=>Math.min(record.count-1,Math.floor(primary.currentTime*60+.0001));
const path=tag=>window.captures[tag].file;
function resetAudio(){
 ++request;
 if(playing){try{playing.stop()}catch{}playing.disconnect();playing=null}
 primary.muted=true;
}
function audioContext(){
 if(!context){const Audio=window.AudioContext||window.webkitAudioContext;if(!Audio)throw Error('This browser does not support Web Audio.');context=new Audio()}
 return context;
}
function prepareAudio(){
 if(audioMode==='mute'||(audioMode==='film'&&experiment==='tap'))return Promise.resolve();
 if(!events.length)return Promise.resolve();
 const sourceKey=key;
 if(!scripts[key])scripts[key]=new Promise((resolve,reject)=>{
    const tag=document.createElement('script');
    tag.src=sourceKey+'.js';tag.onload=()=>resolve();tag.onerror=()=>reject(Error('The listener data could not be loaded.'));
    document.head.append(tag);
 });
 return Promise.all([audioContext().resume(),scripts[key]]);
}
function values(encoded){
 const str=atob(encoded),raw=new Uint8Array(str.length);
 for(let i=0;i<str.length;i++)raw[i]=str.charCodeAt(i);
 return new Float32Array(raw.buffer);
}
function stem(){
 const id=key+'|'+experiment+'|'+audioMode;
 if(buffers.has(id))return buffers.get(id);
 const data=window.listenData[key];
 const bed=audioMode==='tap'?null:values(data.street),drops=audioMode==='street'?null:values(data[experiment]);
 const num=record.count*800;
 if(bed&&bed.length!==num*2||drops&&drops.length!==num*2)throw Error('Listener length mismatch');
 const out=audioContext().createBuffer(2,num,48000);
 for(let c=0;c<2;++c){
    let w=out.getChannelData(c);
    for(let n=0;n<num;++n)w[n]=(bed?bed[n*2+c]:0)+(drops?drops[n*2+c]:0);
 }
 buffers.set(id,out);return out;
}
async function sync(){
 resetAudio();
 const run=request;
 if(primary.paused||primary.ended||audioMode==='mute'||split)return;
 if(experiment==='tap'&&audioMode==='film'||!events.length&&audioMode==='street'){primary.muted=false;return}
 if(!events.length)return;
 try{
   await prepareAudio();
   if(run!==request||primary.paused||primary.ended)return;
   const buf=stem(),ac=audioContext();
   playing=ac.createBufferSource();playing.buffer=buf;
   playing.connect(ac.destination);playing.start(0,Math.min(buf.duration,primary.currentTime));
 }catch(e){if(request===run)status(e.message)}
}
function explain(){
 for(const b of document.querySelectorAll('[data-track]')){
   b.setAttribute('aria-pressed',b.dataset.track===audioMode);
   b.textContent=b.dataset.track==='film'?(experiment==='tap'?'Film mix':'Trial mix'):b.textContent;
 }
 $('explain').textContent=audioMode==='mute'?'Select a sound to hear it during playback.':audioMode==='tap'?
 (!events.length?'The isolated contribution is silent throughout.':'Only the filter contribution, isolated before audio encoding.'):audioMode==='street'?
 (events.length?'The same listener sequence with only the glass switched off.':'Identical to the full mix. No glass contacts on this route.'):
 experiment==='tap'?'Original sound from this 4K recording.':'Recomputed from the recording’s listener data. The source film is unchanged.';
}
function plot(){
 const bar=$('taps'),cx=bar.getContext('2d');
 cx.clearRect(0,0,bar.width,bar.height);
 cx.fillStyle='#efbb78';
 for(const e of events){
    const h=6+43*e.drive/255;
    cx.fillRect(Math.round(e.at/(record.count*800)*(bar.width-3)),bar.height-h,3,h);
 }
}
function draw(k){
 current=Math.max(0,Math.min(record.count-1,k));
 $('frame').value=current;
 $('time').textContent='f'+String(current).padStart(3,'0')+' / '+(record.count-1);
 $('clock').textContent=sec(current)+' of '+sec(record.count);
 let n=0,j=0;for(const e of events){if(e.frame<=current)n++;if(e.frame===current)j++}
 $('meter').textContent=String(n);
 $('hits').textContent=events.length?(j?j+(j===1?' new impact':' new impacts')+' on this frame':events.length+' impacts in this take'):'Dry filter throughout';
}
function changeComparison(on){
 split=on;
 $('compare').hidden=$('divider').hidden=$('splitTools').hidden=!on;
 $('split').setAttribute('aria-pressed',on);
 $('split').textContent=on?'Close comparison':'Compare frame';
 $('stage').classList.toggle('busy',on&&second.seeking);
}
function updatePair(){
 if(!split)return;
 const target=(current+.25)/60;
 if(second.readyState<1)return;
 if(Math.abs(second.currentTime-target)>.0005)second.currentTime=target;
 $('stage').classList.toggle('busy',primary.seeking||second.seeking||second.readyState<2);
}
function toFrame(n){
 primary.pause();resetAudio();$('play').textContent='Play';
 draw(n);pausedAt=current;
 if(primary.readyState>0)primary.currentTime=current===0&&!split?0:(current+.25)/60;
 if(split)updatePair();
}
function openScene(name){
 if(name===key)return;
 ++viewRevision;
 primary.pause();resetAudio();changeComparison(false);status('');$('play').textContent='Play';
 key=name;record=window.captures[key];events=record.events;
 const pair=key==='Lens96'&&window.captures.Off99&&window.captures.On99;
 const source=pair?window.captures.On99:record;
 primary.src=source.file;
 second.removeAttribute('src');if(pair)second.src=path('Off99');
 $('split').hidden=!pair;
 $('name').textContent=descriptions[key][0];$('note').textContent=descriptions[key][1];
 $('duration').textContent=(record.count/60).toFixed(1)+' s';
 $('frame').max=record.count-1;
 $('build').textContent=source.build.slice(0,10);
 $('gpu').textContent=source.median+' / '+source.p95+' ms';
 $('timing').textContent=source.settings.options['--profile']?'Isolated passes':'GPU command';
 const match=record.cover.match(/(\d+) impacts, (\d+) merges, (\d+) exits, (\d+) overflow, (\d+) retained/);
 $('retained').textContent=match[5];
 $('balance').textContent=events.length?match[2]+' mergers and '+match[3]+' departures. A drop can sound before it merges or leaves the glass.':'Rain remains audible beyond the camera. No contacts were added to the listener.';
 let links=$('source');links.replaceChildren();
 const link=(t,body)=>{const a=document.createElement('a');a.href=path(t);a.textContent=body;a.target='_blank';a.rel='noopener';links.append(a)};
 if(pair){link('On99','Glass on');links.append(' · ');link('Off99','Image bypass');links.append(' · ');link(key,'First capture')}
 else link(key,'Open 4K recording');
 $('choice').hidden=!events.length;
 $('trial').querySelector('option[value="hot"]').hidden=key!=='D60-Walk';
 $('trial').value=experiment='tap';
 for(const b of document.querySelectorAll('[data-scene]'))b.setAttribute('aria-current',key===b.dataset.scene);
 pausedAt=0;explain();draw(0);plot();
}
async function toggle(){
 if(!primary.paused&&!primary.ended){primary.pause();return}
 status('');
 if(split)changeComparison(false);
 if(primary.ended||current===record.count-1||current===0)primary.currentTime=0;
 const rev=viewRevision;
 try{
    pausedAt=-1;
    const ready=prepareAudio();await ready;
    if(rev!==viewRevision)return;
    primary.muted=!(audioMode==='film'&&experiment==='tap');
    await primary.play();
 }catch(e){if(rev===viewRevision)status(e.message)}
}
function step(n){toFrame((pausedAt<0?movieTime():pausedAt)+n)}
function tick(){
 if(!primary.paused&&!primary.ended){
    draw(movieTime());
    requestAnimationFrame(tick);
 }
}
const readyPair=()=>{if(split)updatePair()};
second.onloadedmetadata=readyPair;
second.onseeked=readyPair;
second.oncanplay=readyPair;
primary.onloadedmetadata=()=>{if(pausedAt>0)toFrame(pausedAt)};
primary.onseeked=()=>{if(primary.paused)draw(pausedAt>=0?pausedAt:movieTime());readyPair()};
primary.onwaiting=resetAudio;
primary.onpause=()=>{resetAudio();$('play').textContent='Play';if(pausedAt<0){draw(movieTime());pausedAt=current}};
primary.onplaying=()=>{if(primary.paused)return;$('play').textContent='Pause';sync();tick()};
primary.onended=()=>{resetAudio();draw(record.count-1);pausedAt=current;$('play').textContent='Replay'};
primary.onerror=()=>status('The film could not be read. Keep the MP4 files next to this page.');
$('play').onclick=toggle;
$('back').onclick=()=>step(-1);$('next').onclick=()=>step(1);
$('frame').oninput=()=>toFrame(Number($('frame').value));
$('reset').onclick=()=>toFrame(0);
$('split').onclick=()=>{if(split){changeComparison(false);return}const n=primary.paused?current:movieTime();changeComparison(true);toFrame(n)};
$('wipe').oninput=()=>{$('stage').style.setProperty('--wipe',$('wipe').value+'%')};
$('expand').onclick=()=>{if($('stage').requestFullscreen)$('stage').requestFullscreen().catch(e=>status(e.message));else window.open(primary.src,'_blank','noopener')};
document.querySelectorAll('[data-scene]').forEach(b=>b.onclick=()=>openScene(b.dataset.scene));
document.querySelectorAll('[data-track]').forEach(b=>b.onclick=()=>{status('');audioMode=b.dataset.track;explain();sync()});
$('trial').onchange=()=>{experiment=$('trial').value;explain();sync()};
document.addEventListener('keydown',e=>{
 if(e.target.closest('input,select')||e.altKey||e.metaKey||e.ctrlKey)return;
 if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();step(e.key==='ArrowLeft'?-1:1)}
 if(e.code==='Space'&&!e.target.closest('a,button')){e.preventDefault();toggle()}
});
openScene('Lens96');
