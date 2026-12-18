"use strict";
const fs=require("fs"),vm=require("vm"),ok=require('assert/strict');
const html=fs.readFileSync(process.argv[2]||require('path').join(__dirname,'../../../ArmStudy.html'),"utf8");
const info=JSON.parse(fs.readFileSync(require('path').join(__dirname,'Files.json'),'utf8'));
const digest=content=>require('node:crypto').createHash('sha256').update(content).digest('hex');
ok.equal(digest(html),info.sha256);
const data=html.match(/<script id="data" type="application\/json">(.+?)<\/script>/s)[1];
const source=html.match(/<script>\n(.+?)<\/script>/s)[1].replace(/('data:video\/mp4;base64,).+?';/,"$1';");
ok.equal(digest(data),info.geometry);
const tr=JSON.parse(data).tracks;
const items=html.match(/data:video\/mp4;base64,([\w+/=]+)'/g);ok.equal(items.length,1);
const sha=require('node:crypto').createHash('sha256').update(Buffer.from(items[0].slice(22,-1),'base64')).digest('hex');
ok.equal(sha,JSON.parse(data).source);
const all=fs.readFileSync(require('path').join(__dirname,'../Timeline.csv'),'utf8').trim().split('\n').slice(1).map(e=>e.split(',').map(Number));
ok.equal(all.length,840);
const hint=x=>[(Math.abs(x)<.05?0:x).toFixed(1).replace('-','−'),'°'].join('');
for(const narrow of [false,true]){
 const ids=Object.create(null),noop=()=>{};
 const obj=tag=>({tagName:tag.toUpperCase(),children:[],dataset:{},append(child){this.children.push(child)},setAttribute(k,v){this[k]=v},getAttribute(k){return this[k]},setPointerCapture:noop});
 for(const [_,t,id] of html.matchAll(/<(\w+) [^>]*?\bid="(\w+)"/g)) {ok(!ids[id]); ids[id]=obj(t)}
 const el=k=>{ok(ids[k],k);return ids[k]};
 el('data').textContent=data;
 const draw=[[],[]],arc=[[],[]],st=[0,0];
 for(const [i,k]of ['left','right'].entries())el(k).getContext=()=>({
  save(){st[i]++},restore(){st[i]--},drawImage(vid,...r){draw[i]=r},lineTo:noop,moveTo:noop,beginPath:noop,stroke:noop,fill:noop,
  arc(x,y){arc[i].push([x,y])},scale(x,y){ok.equal(x,2);ok.equal(y,2)},translate(x,y){ok.equal(x,-154);ok.equal(y,-198)}});
 let cb=null;
 const video=el('src'); Object.assign(video,{load:noop,paused:true,currentTime:0,duration:5,videoWidth:1920,videoHeight:1080,readyState:4,
 seeking:false,pause(){this.paused=true},async play(){this.paused=false},requestVideoFrameCallback(c){cb=c;return 1},cancelVideoFrameCallback(){cb=null}});
 let later=[];
 const flush=()=>{let q=later;later=[];for(const task of q)task()};
 const browser={atob,URL,Blob,setTimeout:fn=>later.push(fn),requestAnimationFrame:fn=>later.push(fn),window:{matchMedia:s=>({matches:narrow}),addEventListener(k,fn){this[k]=fn}},
 document:{getElementById:el,body:obj('body'),createElement:obj},performance,console};
 vm.runInNewContext(source+';this.view=()=>[active,mode,bones,closeUp,live];',browser);
 video.onloadeddata();ok.equal(browser.view()[0],355);ok.equal(browser.view()[1],narrow?2:0);
 el('joints').onclick();el('crop').onclick();
 ok(browser.view()[3]);ok(browser.view()[2]);
 const check=f=>{
    ok.equal(el('time').value,String(f));
    ok.equal(el('frame').textContent.split(' ')[0],"F"+f);
    ok.equal(el('speed').textContent,(all[f][3]/100).toFixed(2)+' m/s');
    for(const i of [0,1]){
      ok.deepEqual(draw[i],[i===1?966:10,68,944,720,0,0,944,720]);
      ok.deepEqual(arc[i].slice(-8),tr[i][f-244].slice(2,4).flat());
      for(const j of [0,1,2]){
       const x=all[f][4+i*3+j],v=tr[i][f-244][1][j];
       ok(Math.abs(x-v)<.000052);ok.equal(el(['s','a','b'][j]+i).textContent,hint(v));
      }
      for(const [x,y] of arc[i].slice(-8))ok(x>154&&x<626&&y>198&&y<558);
    }
    ok.deepEqual(st,[0,0]);
 };
 el('play').onclick();ok(cb);ok(!video.paused);
 for(let f=244;f<=543;f++){video.currentTime=(f-244)/60;cb(0,{mediaTime:video.currentTime});check(f)}
 const old=cb;
 for(let f=543;f>=244;f--){el('time').value=String(f);el('time').oninput();video.onseeked();check(f)}
 old(0,{mediaTime:4});check(244);ok(video.paused);
 el('prev').onclick();check(244);
 for(const k of el('steps').children){k.onclick();check(+k.value)}
 el('now').onclick();el('hold').onpointerdown({pointerId:44});ok.equal(browser.view()[1],1);browser.window.blur();ok.equal(browser.view()[1],2);
 el('old').onclick();el('hold').onpointerdown({pointerId:17});ok.equal(browser.view()[1],2);el('hold').onpointercancel();ok.equal(browser.view()[1],1);
 el('next').onclick();check(460);el('prev').onclick();check(459);
 ok.equal(browser.view()[4],false);
 flush();
 // A completed seek may precede the decoder being able to paint.
 video.readyState=1;
 el('steps').children[3].onclick();
 video.onseeked();
 flush();
 ok.equal(browser.view()[0],459);
 video.readyState=4;
 video.oncanplay?.();
 ok.equal(browser.view()[0],373,'paint when a decoded frame arrives after seek');
 check(373);
 // Old callbacks after a later jump must leave both arm traces intact.
 el('steps').children[2].onclick();
 el('steps').children[4].onclick();
 flush();check(392);
 // A loop which finishes after a stopped seek can return to zero once.
 video.seeking=true;
 el('steps').children[3].onclick();
 video.currentTime=0;
 video.seeking=false;
 video.onseeked();
 flush();check(373);
 // A decoder can stay in seeking after reporting the correct time.
 // Re-request this frame only if the user has not made a newer choice.
 let attempts=0, media=video.currentTime;
 Object.defineProperty(video,'currentTime',{configurable:true,get(){return media},set(t){media=t;attempts++;video.seeking=attempts===1}});
 flush();attempts=0;
 el('steps').children[2].onclick();
 ok(video.seeking);
 ok.equal(browser.view()[0],373);
 flush();ok.equal(attempts,2);ok(!video.seeking);check(355);
 attempts=0;
 el('steps').children[2].onclick();ok(video.seeking);
 el('steps').children[4].onclick();ok(!video.seeking);
 flush();ok.equal(attempts,2);check(392);
 delete video.currentTime;video.currentTime=media;
 // A queued seek cannot interrupt play.
 el('steps').children[2].onclick();
 el('play').onclick();ok(cb);ok(!video.paused);
 video.currentTime=(409-244)/60;cb(0,{mediaTime:video.currentTime});flush();check(409);
 ok.equal(video.currentTime,(409-244)/60);
 el('play').onclick();ok(video.paused);flush();check(409);
 console.log(narrow?'small':'full','300 timestamps forward and backward, both crops, 4800 joint markers, six jumps, cancellation, late readiness, stalled seek and loop recovery passed');
}