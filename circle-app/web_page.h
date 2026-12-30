#pragma once
namespace pcstats_pi {
static constexpr char WEB_PAGE[]=R"PCSTATS(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>PC Stats Display Pi</title><style>
:root{color-scheme:dark;font:16px system-ui;background:#0a1422;color:#e2e8f0}*{box-sizing:border-box}body{max-width:1250px;margin:auto;padding:24px}h1{font-size:26px;margin:0}h2{font-size:20px;margin:0 0 14px}header{display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap;margin-bottom:24px}button,select,a.btn{font:inherit;border:1px solid #456079;background:#193047;color:#e2e8f0;border-radius:8px;padding:10px 14px;cursor:pointer}button[aria-pressed=true]{background:#126b86;border-color:#38bdf8}button:disabled{opacity:.55;cursor:default}a{color:#67d6ff}#cards{display:grid;grid-template-columns:repeat(auto-fit,minmax(160px,1fr));gap:12px;margin:16px 0}#cards button{text-align:left;border-top:4px solid var(--c);min-height:105px}#cards strong{display:block;font-size:29px;margin-top:10px;color:var(--c)}section{background:#111f30;border:1px solid #2b4259;border-radius:12px;padding:18px;margin:16px 0}.muted{color:#a2b6ca;font-size:14px}.row{display:flex;flex-wrap:wrap;align-items:center;gap:10px}canvas{display:block;width:100%;height:280px;margin-top:18px}ul{padding-left:20px;line-height:2.3}#notice{min-height:24px}#files a{margin-left:10px}footer{color:#a2b6ca;font-size:13px;margin:20px 0}
</style></head><body>
<header><div><h1>PC Stats Display Pi</h1><div class="muted">Live local network telemetry</div></div><div class="row"><select id="pc" aria-label="Computer"></select><button id="units">°C / °F</button></div></header>
<div id="notice" role="status">Connecting…</div><div id="hardware" class="muted"></div><div id="cards"></div>
<section><h2 id="graphTitle">History</h2><div class="row" id="ranges"></div><canvas id="chart"></canvas><div id="graphInfo" class="muted"></div></section>
<section><h2>SD recordings</h2><div id="recordStatus" class="muted"></div><p class="muted">Download completed records, including those from offline computers. Buffered samples are not included until written.</p>
<div class="row"><button id="refreshLogs">Browse recordings</button><select id="machines" aria-label="Recorded computer"></select><button id="moreMachines" hidden>More computers</button></div><ul id="files"></ul><button id="moreFiles" hidden>More days</button><div id="logNotice" role="status" class="muted"></div></section>
<footer>v0.1.0-preview.6 · Read-only · HTTP on trusted LAN only</footer>
<script>
'use strict';
const $=id=>document.getElementById(id), labels=['CPU temperature','CPU load','GPU temperature','GPU load','RAM usage','VRAM usage','Cable 1 temperature','Cable 2 temperature'], spans=['10 min','30 min','1 hour','3 hours','6 hours','12 hours'];
const temp=i=>i===0||i===2||i>=6, color=n=>'#'+n.toString(16).padStart(6,'0');
let hosts=[],metric=0,range=0,f=false,busy=false,lastGraph=0,graph=null,machineOffset=0,fileOffset=0;
let tasks=[];
async function api(path){const res=await fetch(path,{cache:'no-store'});if(!res.ok)throw Error('HTTP '+res.status);return res.json()}
function queue(fn){if(tasks.length<4)tasks.push(fn);run()}
function option(select,value,text){const o=document.createElement('option');o.value=value;o.textContent=text;select.append(o)}
function current(){return hosts.find(h=>h.id===$('pc').value)}
function render(){
 const h=current();$('hardware').textContent=h?h.cpu+' · '+h.gpu+' · RX '+(h.down??'—')+' KiB/s · TX '+(h.up??'—')+' KiB/s':'No computers discovered';
 $('cards').replaceChildren();
 labels.forEach((label,i)=>{const b=document.createElement('button'),name=document.createElement('span'),v=document.createElement('strong');name.textContent=label;let n=h?.values[i];v.textContent=(h?.faults&(1<<(i-6)))&&i>=6?'Fault':n==null?'—':(temp(i)&&f?n*1.8+32:n).toFixed(1)+(temp(i)?(f?' °F':' °C'):'%');b.style.setProperty('--c',h?color(h.colors[i]):'#94a3b8');b.append(name,v);b.onclick=()=>{metric=i;lastGraph=0;graph=null;draw();run()};$('cards').append(b)});
 $('graphTitle').textContent=(h?h.name+' · ':'')+labels[metric];$('units').textContent=f?'°F':'°C';
}
function draw(){const el=$('chart'),c=el.getContext('2d'),w=el.clientWidth||800,h=el.clientHeight||280,d=window.devicePixelRatio||1;el.width=w*d;el.height=h*d;c.scale(d,d);const left=54,right=w-12,top=12,bottom=h-32;
 c.font='12px system-ui';c.strokeStyle='#334d64';c.fillStyle='#a2b6ca';c.lineWidth=1;
 const min=graph?.min??0,max=graph?.max??1000;
 for(let i=0;i<=4;i++){const y=top+(bottom-top)*i/4;c.beginPath();c.moveTo(left,y);c.lineTo(right,y);c.stroke();c.fillText(((max-(max-min)*i/4)/10).toFixed(0),4,y+4)}
 for(let i=0;i<=6;i++){const x=left+(right-left)*i/6;c.beginPath();c.moveTo(x,top);c.lineTo(x,bottom);c.stroke()}
 c.fillText(spans[range]+' ago',left,bottom+22);c.textAlign='right';c.fillText('Now',right,bottom+22);c.textAlign='left';
 if(!graph){$('graphInfo').textContent='Waiting for history…';return}
 c.strokeStyle=color(current()?.colors[metric]??0x38bdf8);c.lineWidth=2;c.beginPath();let pen=false;
 graph.points.forEach((v,i)=>{if(v===null){pen=false;return}const x=left+(right-left)*i/(graph.points.length-1),y=bottom-(bottom-top)*(v-min)/(max-min);if(pen)c.lineTo(x,y);else c.moveTo(x,y);pen=true});c.stroke();$('graphInfo').textContent=graph.samples+' valid samples · 12 h live RAM history';
}
async function status(){const s=await api('/api/status');const old=$('pc').value;hosts=s.hosts;$('pc').replaceChildren();hosts.forEach(h=>option($('pc'),h.id,h.name+(h.live?'':' (offline)')));if(hosts.some(h=>h.id===old))$('pc').value=old;else if($('pc').value!==old){graph=null;lastGraph=0;}$('notice').textContent=hosts.length?hosts.length+' discovered · '+(current()?.live?'Live':'Offline'):'Waiting for telemetry';$('recordStatus').textContent=s.sd?s.queued+' buffered · '+s.saved+' records saved this boot · '+s.errors+' errors':'SD unavailable';render()}
async function refreshGraph(){const id=$('pc').value,m=metric,r=range,unit=f?'f':'c';if(!id){graph=null;draw();return}const g=await api('/api/graph?id='+id+'&metric='+m+'&range='+r+'&unit='+unit);if(id===$('pc').value&&m===metric&&r===range&&unit===(f?'f':'c')){graph=g;lastGraph=Date.now();draw()}}
async function run(){if(busy)return;busy=true;try{if(tasks.length)await tasks.shift()();else if(!document.hidden){await status();if(Date.now()-lastGraph>7000)await refreshGraph()}}catch(e){$('notice').textContent='Request failed: '+e.message}finally{busy=false;if(tasks.length)setTimeout(run,100)}}
function resetGraph(){graph=null;lastGraph=0;render();draw();run()}
$('pc').onchange=resetGraph;$('units').onclick=()=>{f=!f;resetGraph()};
spans.forEach((s,i)=>{const b=document.createElement('button');b.textContent=s;b.setAttribute('aria-pressed',i===0);b.onclick=()=>{range=i;Array.from($('ranges').children).forEach((x,j)=>x.setAttribute('aria-pressed',i===j));resetGraph()};$('ranges').append(b)});
window.addEventListener('resize',draw);
async function machines(append){$('logNotice').textContent='Reading SD directory…';if(!append){machineOffset=0;$('machines').replaceChildren();$('files').replaceChildren()}try{const r=await api('/api/log-machines?offset='+machineOffset);r.items.forEach(id=>option($('machines'),id,hosts.find(h=>h.id===id)?.name||id));machineOffset+=r.items.length;$('moreMachines').hidden=!r.more;$('logNotice').textContent=r.items.length?'Select a recorded computer.':'No recording directories';if(!append&&$('machines').value)await files(false)}catch(e){$('logNotice').textContent='No recordings available or SD read failed: '+e.message}}
async function files(append){const id=$('machines').value;if(!id)return;if(!append){fileOffset=0;$('files').replaceChildren()}$('logNotice').textContent='Reading days…';try{const r=await api('/api/log-files?id='+id+'&offset='+fileOffset);if(id!==$('machines').value)return;r.items.forEach(day=>{const li=document.createElement('li');li.textContent=day?new Date(day*86400000).toISOString().slice(0,10):'Undated';const csv=document.createElement('button'),raw=document.createElement('button');csv.textContent='Download CSV';raw.textContent='PSR';csv.onclick=()=>queue(()=>download(id,day,true));raw.onclick=()=>queue(()=>download(id,day,false));li.append(' ',csv,' ',raw);$('files').append(li)});fileOffset+=r.items.length;$('moreFiles').hidden=!r.more;$('logNotice').textContent=r.items.length?'Choose CSV for a spreadsheet or PSR for the original recording.':'No saved days yet.'}catch(e){$('logNotice').textContent='SD read failed: '+e.message}}
const csvHeader='machine_id,computer_name,utc_iso,utc_epoch_ms,clock_source,receiver_uptime_ms,sender_session,sender_sequence,event,cpu_temp_c,cpu_load_pct,gpu_temp_c,gpu_load_pct,ram_pct,vram_pct,cable1_temp_c,cable2_temp_c,cable1_fault,cable2_fault,down_kib_s,up_kib_s';
const crcTable=Uint32Array.from({length:256},(_,n)=>{for(let j=0;j<8;j++)n=(n>>>1)^((n&1)?0xedb88320:0);return n>>>0});
function crc32(bytes,off){let c=0xffffffff;for(let i=off;i<off+96;i++)c=(c>>>8)^crcTable[(c^bytes[i])&255];return (c^0xffffffff)>>>0}
function convertCsv(buffer,id,day){
 const b=new Uint8Array(buffer),v=new DataView(buffer),parts=[csvHeader+'\r\n'];let good=0,bad=0;
 for(let o=0;o<b.length;o+=100){
   if(o+100>b.length||b[o]!==80||b[o+1]!==83||b[o+2]!==82||b[o+3]!==52||crc32(b,o)!==v.getUint32(o+96,true)){bad++;continue}
   const utc=v.getUint32(o+4,true)+v.getUint32(o+8,true)*4294967296,valid=b[o+36],fault=b[o+37],kind=b[o+38],clock=b[o+39],flags=b[o+56];
   const name=String.fromCharCode(...b.subarray(o+60,o+96)).replace(/\x00+$/,'');
   const session=Array.from(b.subarray(o+40,o+48),n=>n.toString(16).padStart(2,'0')).join('');
   if(fault>3||kind>3||clock>2||flags>3||(valid&(fault<<6))||!(/^[A-Za-z0-9_-]{1,36}$/).test(name)||session==='0000000000000000'||(utc?(utc<1577836800000||utc>4102444799999||!clock||Math.floor(utc/86400000)!==day):(day!==0||clock!==0))){bad++;continue}
   const row=[id,name,utc?new Date(utc).toISOString():'',utc||'',['unknown','sender','ntp'][clock],v.getUint32(o+12,true),session,v.getUint32(o+16,true),['sample','telemetry_lost','telemetry_resumed','cable_fault_changed'][kind]];
   for(let i=0;i<8;i++)row.push((valid&(1<<i))?(v.getUint16(o+20+2*i,true)/10).toFixed(1):'');
   row.push(kind===1?'':fault&1,kind===1?'':(fault>>1)&1,flags&1?v.getUint32(o+48,true):'',flags&2?v.getUint32(o+52,true):'');
   parts.push(row.join(',')+'\r\n');good++;
 }
 return {parts,good,bad};
}
async function download(id,day,csv){
 $('logNotice').textContent='Downloading recording… live browser refresh paused.';
 try{
   const r=await fetch('/api/download?id='+id+'&day='+day,{cache:'no-store'});
   if(!r.ok)throw Error('HTTP '+r.status);
   const data=await r.arrayBuffer(),expected=Number(r.headers.get('Content-Length'));
   if(!expected||expected!==data.byteLength||expected%100)throw Error('Incomplete recording');
   let blob,report;
   if(csv){const result=convertCsv(data,id,day);if(!result.good)throw Error('No valid records');blob=new Blob(result.parts,{type:'text/csv;charset=utf-8'});report=result.good+' valid rows; '+result.bad+' invalid skipped.'}
   else{blob=new Blob([data],{type:'application/octet-stream'});report=data.byteLength+' bytes downloaded.'}
   const url=URL.createObjectURL(blob),a=document.createElement('a');a.href=url;a.download=id+'-'+(day?new Date(day*86400000).toISOString().slice(0,10):'undated')+(csv?'.csv':'.psr');document.body.append(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),30000);$('logNotice').textContent=report;
 }catch(e){$('logNotice').textContent='Download failed: '+e.message}
}
$('refreshLogs').onclick=()=>queue(()=>machines(false));$('moreMachines').onclick=()=>queue(()=>machines(true));$('machines').onchange=()=>queue(()=>files(false));$('moreFiles').onclick=()=>queue(()=>files(true));
draw();run();setInterval(run,2500);
</script></body></html>)PCSTATS";
}
