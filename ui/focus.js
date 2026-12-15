// QNX owns sampled onset, episode boundaries, order and uncertainty.
// The event stream announces starts immediately. The snapshot reconciles history.
const el=id=>document.getElementById(id), set=(id,s)=>{if(el(id).textContent!==s)el(id).textContent=s};
const palette=[['#6747d3','#eae3ff','#fff8ed'],['#b14c78','#ffe3ed','#e7af71'],['#007d72','#d5f6ed','#7a544c'],['#99600b','#fff0ce','#d2894c']];
const choices=[...document.querySelectorAll('[data-case]')];
let packet,streamOK=false,selected=4,run=-1,session='',client=crypto.randomUUID(),sync=null;
let alerts=new Map(),sending=false,polling=false,issue='';
const arrival=e=>(e.arrival_us-e.session_start_us)/1000;
const offset=e=>(e.onset_us-e.session_start_us)/1000;
const sec=x=>(x/1000).toFixed(3)+' s';
const node=(tag,text)=>{const n=document.createElement(tag);n.textContent=text;return n};
function face(i){
 const colors=palette[i%palette.length];
 return '<svg aria-hidden="true" viewBox="0 0 40 40"><g stroke="#38293c" stroke-width="1.45" stroke-linejoin="round" fill="'+colors[2]+'"><path d="M13 11Q5 9 4 22Q4 31 12 27L28 27Q36 31 36 22Q35 9 27 11Z"/><path d="M10 22C8 16 10 10 14 10Q16 5 20 8Q25 5 27 11Q32 12 30 22Q31 32 20 32Q9 32 10 22Z"/><ellipse cx="20" cy="26" rx="7" ry="5" fill="#fff9ed"/></g><g fill="#38293c"><circle cx="15" cy="19" r="1.6"/><circle cx="25" cy="19" r="1.6"/><path d="M17 23q3-2 6 0q-3 6-6 0"/></g></svg>';
}
function color(n,i){
 const a=palette[i%palette.length]||palette[0];n.style.setProperty('--c',a[0]);n.style.setProperty('--bg',a[1]);
}
function feed(){
 const box=el('alerts');box.replaceChildren();
 if(!alerts.size)box.append(node('p',packet?.bark?.running?'Listening to the simulated collars…':'Start a scene to see individual alerts as QNX detects them.'));
 const arrivals=[...alerts.values()].sort((a,b)=>a.event_id-b.event_id).slice(-5);
 const delayed=packet?.bark?.comparison&&packet.bark.delay_ms>0;
 for(const [i,a] of arrivals.entries()){
    const div=node('div','');div.className='alert';div.dataset.event=a.event_id;
    color(div,packet?.bark?.dogs?.findIndex(d=>d.id===a.dog_id)??0);
    const dot=node('i','');dot.className='dot';
    if(delayed){
      div.classList.add('delivered');
      const badge=node('strong',String(i+1));
      const desc=node('div','');
      desc.append(node('b',a.dog_name),node('span',a.transport_ms?'Late report · '+(a.transport_ms/1000).toFixed(1)+' s delay':'Report received'));
      const stamp=node('time',sec(arrival(a)));
      stamp.append(node('span','Bark '+sec(offset(a))));
      div.append(badge,desc,stamp);
    }else div.append(dot,node('b',a.dog_name),node('span',a.replayed?'recorded':'started barking'),node('time',sec(offset(a))));
    box.append(div);
 }
 if(!alerts.size)box.firstChild.className='empty';
}
function choose(n){
 selected=n;for(const btn of choices)btn.setAttribute('aria-pressed',String(+btn.dataset.case===n));
}
function buttons(){
 const b=packet?.bark, busy=sending||b?.running||!!packet?.active;
 el('play').disabled=busy||!streamOK||!packet?.connected;
 choices.forEach(btn=>btn.disabled=busy);
 set('play',sending?'Starting…':packet?.active?'Session in progress':b?.running?'Listening…':b?.comparison&&b.fixture===selected?(selected>=4?'↻   Replay delay':'↻   Replay scene'):(selected>=4?'▶   Play delay':'▶   Play 7 seconds'));
 const choiceNote=b?.comparison&&b.done&&b.fixture!==selected?'Showing the previous run. Press Play to run the selected scene.':'';
 const m=issue||choiceNote||(packet?.active?'End the active session in All modes before starting a new scene.':'');
 el('notice').hidden=!m;set('notice',m);
 set('stream',streamOK?'STREAM ON':'RECONNECTING');el('stream').className=streamOK?'live':'';
}
function show(d){
 const b=d.bark;packet=d;buttons();
 el('connection').className=d.connected?'live':'';
 set('connection',d.connected?'QNX '+d.meta.release+' · Live':'No live connection');
 if(!d.connected||!b?.dogs){set('result','Waiting for QNX');set('detail','Previous bars are historical while disconnected.');set('run','Offline');return}
 const changed=run!==b.run_id;
 if(changed){
   run=b.run_id;alerts.clear();
   if(b.comparison)choose(b.fixture);buttons();
   feed();
 }
 const events=b.comparison?d.events:[], starts=events.filter(e=>e.type==='bark_started').sort((a,b)=>a.onset_us-b.onset_us);
 let found=false;
 for(const e of events.filter(x=>x.type==='bark_started'))if(!alerts.has(e.event_id)){alerts.set(e.event_id,{...e,replayed:true});found=true}
 if(found)feed();
 const delayed=b.comparison?b.delay_ms>0:selected>=4;
 const firstReport=b.dogs.find(dog=>dog.id===b.first_report_id);
 set('feedTitle',delayed?'Report arrival order':'Live alerts');
 set('timelineTitle',delayed?'When they barked':'Pack timeline');
 set('pairLabel',delayed?(b.corrected?'ORDER CORRECTED':validLabel(b)):'FIRST PAIR');
 function validLabel(x){return x.order==='unresolved'?'ORDER UNCERTAIN':x.first_report_id?'FIRST REPORT':'LATE REPORT TEST'}
 const first=b.dogs.find(dog=>dog.id===b.first_id), resolved=b.order==='ordered'&&!!first;
 const valid=b.comparison&&starts.length>1&&b.order!=='pending';
 const cutoff=b.sample_period_us/1000,gap=b.gap_us/1000;
 el('call').className=valid&&!resolved?'tie':'';
 set('run',b.comparison?'Run '+run+' · '+(b.done?'Complete':'In progress'):'Ready');
 set('result',valid?(resolved?first.name+' started first.':'Too close to call.'):b.running?'Listening…':'Four dogs. One moment.');
 set('detail',!valid?'Which dog needs your attention first? The collars sample every '+cutoff+' ms.':
     resolved?first.name+' started '+gap+' ms before '+starts[1].dog_name+'. Both dogs get separate alerts.':
     (gap?'The gap is only '+gap+' ms.':'Both starts landed in the same sample.')+' Within one sample, QNX leaves the order open.');
 if(delayed){
    const lag=b.comparison?(b.delay_ms/1000).toFixed(1):'2.5';
    if(b.corrected&&valid&&resolved&&firstReport){
       set('result',first.name+' barked first.');
       set('detail',firstReport.name+'’s report arrived first. '+first.name+'’s collar was delayed by '+lag+' s, but her bark began '+gap+' ms earlier.');
    }else if(!valid&&firstReport){
       set('result',firstReport.name+'’s report arrived.');
       set('detail','First to report. We’re waiting for the other collars before deciding who barked first.');
    }else if(!valid){
       set('result',b.running?'Listening…':'Which report arrives first?');
       set('detail','Bella’s signal will take an extra '+lag+' seconds. Watch the alerts, then compare the bark times.');
    }else if(!resolved){
       set('detail','Brave’s report arrived first. The barks were just '+gap+' ms apart. One sample is too close to name a leader.');
    }
 }
 const zoom=el('zoom');zoom.replaceChildren();
 if(delayed&&firstReport){
    const row=node('div','');row.className='pair arrivalPair';
    row.append(node('b','First report · '+firstReport.name),node('span','First bark · '+(valid?(resolved?first.name:'Unclear'):'Pending')));
    zoom.append(row);
 }else if(valid){
    const row=node('div','');row.className='pair';
    const label=e=>node('b',e.dog_name+'  '+sec(offset(e)));
    row.append(label(starts[0]),node('span',gap+' ms'),label(starts[1]));zoom.append(row);
 }else zoom.append(node('small','ONE SHARED SIMULATED CLOCK'));
 const ms=b.comparison?b.elapsed_ms:0;
 set('progress',(ms/1000).toFixed(2)+' / 7 s');
 const tracks=el('tracks'),records=el('history');
 tracks.replaceChildren();records.replaceChildren();
 const episodes=starts.map(a=>({a,z:events.find(e=>e.type==='bark_ended'&&e.episode_id===a.episode_id&&e.dog_id===a.dog_id)}));
 b.dogs.forEach((dog,i)=>{
   const row=node('div','');row.className='track';color(row,i);
   const name=node('div','');name.className='dog';name.innerHTML=face(i);name.append(dog.name);
   const lane=node('div','');lane.className='lane';
   const my=episodes.filter(x=>x.a.dog_id===dog.id);
   for(const {a,z} of my){
     const bar=node('span','');bar.className='bar'+(z?'':' active');
     bar.style.left=(offset(a)/70)+'%';bar.style.width=Math.max(.2,(z?z.duration_us/1000:ms-offset(a)-(a.transport_ms||0))/70)+'%';
     bar.title=dog.name+' · '+sec(offset(a))+' · '+(z?sec(z.duration_us/1000):'open');lane.append(bar);
     if(delayed&&a.transport_ms){
        const lag=node('span','');lag.className='lag';lag.style.left=offset(a)/70+'%';
        lag.style.width=Math.min(100-offset(a)/70,(arrival(a)-offset(a))/70)+'%';
        lag.title='From onset to receipt of the first positive sample';lane.append(lag);
     }
   }
   if(b.comparison&&b.running){const n=node('span','');n.className='needle';n.style.left=ms/70+'%';lane.append(n)}
   const active=b.comparison&&dog.active;
   const stat=node('span',active?(my[0]?.a.transport_ms?'Delayed':'Barking'):my.length?my.length+(my.length===1?' bark':' barks'):'Quiet');
   if(active)stat.className='active';
   row.append(name,lane,stat);tracks.append(row);
 });
 for(const {a,z} of episodes){
    const tr=node('tr','');
    for(const text of [a.dog_name,sec(offset(a)),a.arrival_us?sec(arrival(a)):'—',z?sec((z.end_us-z.session_start_us)/1000):'…',z?sec(z.duration_us/1000):'…',((a.detected_us-a.onset_us)/1000).toFixed(1)+' ms'])tr.append(node('td',text));
    records.append(tr);
 }
 set('rule',delayed?'Solid bars show barking. The dotted line ends when Bella’s report arrived.':'A gap under '+b.silence_gap_us/1000+' ms stays in the same episode.');
 set('n',episodes.length+(episodes.length===1?' episode · ':' episodes · ')+new Set(starts.map(e=>e.dog_id)).size+' of '+b.dogs.length+' dogs');
 set('explain','Timestamps are relative to the scene. Sample arrival is measured inside QNX before detection. QNX confirms two positive samples, then reports the first onset. Detection delay ends at the detector. Browser delivery is measured separately in the local log. The bars show full episodes, including short pauses.');
 set('os',d.meta.os+' '+d.meta.release+' · '+d.meta.machine+' · '+d.suites.reduce((n,s)=>n+(s?.passed||0),0)+' guest checks passed');
}
async function poll(){
 if(polling)return;polling=true;
 try{const r=await fetch('/api/focus',{signal:AbortSignal.timeout(2600)});if(!r.ok)throw Error();show(await r.json())}
 catch(e){show({connected:false})}finally{polling=false}
}
async function calibrate(){
 let best;
 try{
 for(let i=0;i<3;i++){
   const a=performance.now()*1000,c=await (await fetch('/api/clock')).json(),z=performance.now()*1000;
   if(c.session===session&&(!best||z-a<best.range))best={range:z-a,lo:c.host_us-z,hi:c.host_us-a,at:performance.now(),session};
 }
 if(best)sync=best;
 }catch{}
}
function receipt(e,received){
 const cal=sync;
 if(!cal||cal.session!==session||e.replayed||document.hidden)return;
 requestAnimationFrame(()=>requestAnimationFrame(()=>{
    if(document.hidden||!el('alerts').querySelector('[data-event="'+e.event_id+'"]')||performance.now()-cal.at>=15000)return;
    const body={session:cal.session,client_id:client,event_id:e.event_id,browser_received_us:received,render_us:performance.now()*1000,
      host_offset_low_us:cal.lo,host_offset_high_us:cal.hi,clock_age_ms:performance.now()-cal.at,visible:true,replayed:false};
    fetch('/api/receipt',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)}).catch(()=>{});
 }));
}
const stream=new EventSource('/api/bark-stream');
stream.addEventListener('ready',ev=>{
 const d=JSON.parse(ev.data);
 if(session!==d.session){run=-1;alerts.clear();sync=null;feed()}
 session=d.session;streamOK=true;buttons();calibrate();poll();
});
stream.addEventListener('health',ev=>{streamOK=JSON.parse(ev.data).connected;buttons()});
stream.onerror=()=>{streamOK=false;buttons()};
stream.addEventListener('bark',ev=>{
 const received=performance.now()*1000,e=JSON.parse(ev.data);
 if(e.type!=='bark_started'||e.home_id||e.outing_id||e.run_id<run)return;
 if(run!==e.run_id){alerts.clear();run=e.run_id}
 alerts.set(e.event_id,e);feed();receipt(e,received);poll();
});
for(const btn of choices)btn.onclick=()=>{choose(+btn.dataset.case);buttons()};
el('play').onclick=async()=>{
 sending=true;issue='';buttons();calibrate();
 try{
    const previous=packet?.bark?.run_id;const r=await fetch('/api/command',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action:'bark_start',fixture:selected})});
    const j=await r.json();if(!r.ok||!j.accepted)throw Error(j.error||j.reason||'Start refused');
    const limit=performance.now()+3000;
    while(packet?.bark?.run_id===previous&&performance.now()<limit){
       await new Promise(resolve=>setTimeout(resolve,65));await poll();
    }
 }catch(e){issue=e.message}
 finally{sending=false;buttons()}
};
poll();setInterval(poll,180);setInterval(calibrate,8000);
