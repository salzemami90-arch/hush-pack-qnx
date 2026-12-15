'use strict';
const labels={sync:'Clocks',offline:'Offline',buffer:'Buffer',corrected:'Replay',uncertain:'Close call',lost:'Lost data'};
const focus='corrected';
function meters(r){
 return [['Reconnections',r.rejoined],['Order corrected',r.corrected],['Too close to call',r.uncertain],['Missing evidence',r.incomplete]];
}
function measurements(r){
 return [['No early verdict while offline',r.withheld+' / '+r.offline],['Outages per collar',r.offline_by_collar?.join(' / ')||'First pass'],['Confirmed first per collar',r.first_by_collar?.join(' / ')||'First pass'],['Samples restored',num(r.restored)],['Samples deliberately lost',num(r.missing)],['Duplicates refused',num(r.replays)],['Largest simulated time error',ms(r.max_error_us)],['Decision / sample errors',r.errors]];
}
function progress(s){return s.stage==='load'?s.trials+' of 200 trials':'Trial '+(s.trials+1)+' of 200';}
function done(r){return r.trials+' trials · '+r.errors+' errors · '+r.rejoined+' of '+r.offline+' links restored';}
function signed(n){return (n>0?'+':'')+n;}
function panel(s){
 const rows=['Bella','Estella','Brave','Blessy'].map((d,i)=>{
  const off=s.offline&(1<<i);
  return '<div class="line"><b>'+d+'</b><small>'+signed(s.offsets[i])+' ms · '+signed(s.ppm[i])+' ppm</small><span class="'+(off?'offline':'online')+'">'+(off?'Offline':'Online')+'</span></div>';
 }).join('');
 const gap=ms(Math.abs(s.gap_us)),limit=ms(s.limit_us);
 const stories={
 sync:['Four different clocks','Two reference signals estimate how far each clock is off and how fast it drifts.'],
 offline:['Brave reports. Wait for Bella.','The owner can see Brave’s alert right away. Bella is offline, so QNX holds the decision on who started.'],
 buffer:[s.cached+' samples saved','Bella’s collar is storing samples during a 2.5 second outage. The other collars keep reporting.'],
 corrected:[s.decision+' barked first','Bella’s samples arrived late. After clock correction her bark leads by '+gap+', beyond the '+limit+' uncertainty window.'],
 uncertain:['Too close to call','A '+gap+' gap falls inside the '+limit+' uncertainty window. Both barks count. No leader is named.'],
 lost:['Missing evidence','Bella reconnects but '+s.missing+' samples are gone. Brave was heard first. Who started is unknown.'],
 load:['Testing new clock settings',s.trials+' trials finished. Decision in the latest control case: '+s.decision+'.']};
 const [title,detail]=stories[s.stage];
 return '<div class="dogs">'+rows+'<small>Clock offset in ms · Drift in parts per million</small></div>'+note(s.first_report==='none'?'Clock calibration':'First report · '+s.first_report,title,detail);
}
const $=id=>document.getElementById(id);
const num=n=>n.toLocaleString('en-US');
const ms=n=>(n/1000).toFixed(3)+' ms';
const note=(over,title,text)=>'<div class="note"><strong>'+over+'</strong><h2>'+title+'</h2><p>'+text+'</p></div>';
let timer,request=0,seen='',choice='',lastSignature='';
function view(d){
 const s=d.stages,r=d.result,last=s.at(-1),running=['booting','running'].includes(d.status);
 if(d.run!==seen){choice='';seen=d.run}
 const signature=[d.run,d.status,s.length,choice].join('|');
 if(signature===lastSignature)return;
 lastSignature=signature;
 $('system').textContent=d.guest?'QNX '+d.guest.release+' · QEMU':'Local simulation';
 $('start').disabled=running;
 $('start').textContent=running?'Test running…':d.run?'Run again':'Run stress test';
 $('state').className=d.status==='passed'&&!r.over_budget?'good':d.status==='error'||d.status==='failed'||r?.over_budget?'bad':'';
 $('state').textContent=r?(d.status==='passed'?'Passed':'Check failed')+' · '+done(r)+(r.over_budget?' · '+num(r.over_budget)+' timing misses':''):d.error||(
 d.status==='idle'?'Ready · A new test starts a separate QNX guest.':!last?'Starting QNX · Waiting for the first sample…':'Running · '+progress(last)+' · '+num(last.errors)+' errors');
 $('meters').innerHTML=r?meters(r).map(([k,v])=>'<div><b>'+num(v)+'</b><small>'+k+'</small></div>').join(''):'';
 $('review').hidden=!last;
 if(last){
  const picked=s.find(v=>v.stage===(choice||(r?focus:'')))||last;
  $('mode').textContent=running?'Live sample':r?'Review a moment':'Partial trace';
  $('counter').textContent=progress(picked);
  $('nav').hidden=running;
  $('nav').innerHTML=running?'':s.filter(v=>labels[v.stage]).map(v=>'<button aria-pressed="'+(v===picked)+'" data-stage="'+v.stage+'">'+labels[v.stage]+'</button>').join('');
  $('view').innerHTML=panel(picked);
 }
 $('proof').hidden=!r;
 if(r){
  const pairs=measurements(r).concat([['Frames processed',num(r.frames)],['99% of frames within',ms(r.p99_us)],['Slowest frame',ms(r.max_us)],['At or above '+ms(r.budget_us),num(r.over_budget)]]);
  $('data').innerHTML=pairs.map(([k,v])=>'<div class="line"><small>'+k+'</small><b>'+v+'</b></div>').join('')+'<p>QNX '+d.guest.release+' · '+d.guest.ipc+' · '+d.run+'</p><p>Measured inside the virtual machine. Display pauses and browser time are excluded. This is an experimental timing target, not a hardware guarantee.</p>';
 }
 $('nav').onclick=e=>{const k=e.target.dataset.stage;if(k){choice=k;view(d);$('nav').querySelector('[aria-pressed=true]').focus({preventScroll:true})}};
}
async function refresh(start=false){
 clearTimeout(timer);
 const id=++request;
 try{
  if(start){
   lastSignature='';$('start').disabled=true;$('state').textContent='Requesting a new QNX run…';
   const req=await fetch('/api/stress',{method:'POST',headers:{'Content-Type':'application/json'},body:'{}'});
   if(!req.ok&&req.status!==409)throw Error('Cannot start the test.');
  }
  const res=await fetch('/api/stress',{cache:'no-store'});
  if(!res.ok)throw Error('No telemetry.');
  const body=await res.json();
  if(id!==request)return;
  view(body);
  timer=setTimeout(refresh,['booting','running'].includes(body.status)?220:1800);
 }catch(e){
  if(id!==request)return;
  lastSignature='';$('state').textContent='Bridge disconnected · Waiting for the local server…';
  $('state').className='bad';$('start').disabled=true;$('mode').textContent='Last sample';
  timer=setTimeout(refresh,1500);
 }
}
$('start').onclick=()=>refresh(true);
refresh();
