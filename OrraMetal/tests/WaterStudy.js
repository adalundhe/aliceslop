const fs=require('node:fs'), vm=require('node:vm'),assert=require('node:assert/strict');
const page=fs.readFileSync("Previews/Reviews/Environment/StreetStudies.html","utf8");
const programs=Array.from(page.matchAll(/<script>([\s\S]*?)<\/script>/g),m=>m[1]);
programs.forEach(s=>new vm.Script(s));
const panel=programs.find(s=>s.includes("const groups="));
assert(panel&&!panel.includes('__STATIONS__'));
const menu=new Map,shots=[];
function tag(){
   return {value:'',options:[],dataset:{},setAttribute(k,v){this[k]=v},style:{setProperty(k,v){this[k]=v}},
   replaceChildren(...items){this.options=items}, add(item){this.options.push(item)},
   get selectedOptions(){return this.options.filter(item=>item.value===this.value)},
   naturalWidth:3840,naturalHeight:2160, decode(){return Promise.resolve()}};
}
function Option(textContent,value){Object.assign(this,{textContent,value})}
for(let f=31;f<=34;f++){let b=tag();b.dataset.picture=String(f);shots.push(b)}
function q(name){if(!menu.has(name))menu.set(name,tag());return menu.get(name)}
function run(source){
  q('[name=bay]').value='9';q('.waterRange').value='50';
  const document={getElementById(k){assert.equal(k,'waterStudy');return{querySelector:q, querySelectorAll(){return shots}}}};
  vm.runInNewContext(source,{document,Option});
}
(async()=>{
run(panel);
await new Promise(setImmediate);
const l=q('#port'),r=q('#starboard'),box=q('.ports'),crop=q('[name=crop]');
assert.match(l.value,/Gust|Wet/);
assert.match(r.value,/Wet/);
assert.equal(crop.value,'margin');
assert.equal(box.style.visibility,'visible');
assert.equal(box.style.aspectRatio,'684/310');
await shots[0].onclick();
assert.match(q('a.l').href,/0031.png/);
await shots[3].onclick();
assert.match(q('a.r').href,/0034.png/);
l.value=r.value;await l.onchange();
assert.match(q('output').textContent,/Same capture/);
q('[name=bay]').value='3';q('[name=bay]').onchange();
await new Promise(setImmediate);
assert(l.value.startsWith("Lock")&&r.value.startsWith("Lock"));
assert.equal(box.style.aspectRatio,'3840/2160');
q('img.left').naturalWidth=3839;
await shots[1].onclick();
assert.equal(box.style.visibility,'hidden');
q('img.left').naturalWidth=3840;
await shots[2].onclick();
assert.equal(box.style.visibility,'visible');
let reject;
q('img.left').decode=()=>new Promise((ok,fail)=>reject=fail);
const stale=shots[1].onclick();
q('img.left').decode=()=>Promise.resolve();
await shots[2].onclick();
reject(Error('Interleaved image load'));await stale;
assert.equal(box.style.visibility,'visible');
assert.match(q('output').textContent,/Picture 33/);
console.log("Matched quay, conduit, crop, links, swapped dimensions, stale readback and recovery passed");
})().catch(e=>{console.error(e);process.exit(1)})
