const $=id=>document.getElementById(id);
const esc=v=>String(v??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const fmt=v=>Number(v).toFixed(1);
let snapshot=null,pending=false,eventSignature='';

let language='en';
const t=(en,ar)=>language==='ar'?ar:en;
const staticTranslations={"Waiting for QNX": "بانتظار QNX", "Disconnected": "غير متصل", "0 events": "0 أحداث", "Session not started": "الجلسة لم تبدأ", "Waiting for connection evidence…": "بانتظار إثبات الاتصال…", "FREE PLAY · FOUR VIRTUAL COLLARS": "FREE PLAY · أربعة أطواق افتراضية", "Your pack, in view": "كلهم جدام عينج", "See who moves away, how far they go, and when they return.": "شوفي من يبتعد، شكثر وصل، ومتى يرجع للمجموعة.", "Start play session": "ابدئي اللعب", "Waiting for collar positions from QNX": "ننتظر مواقع الأطواق من QNX", "A virtual map. No physical collars or real GPS.": "خريطة افتراضية، من غير أجهزة أو GPS فعلي.", "Play area": "منطقة اللعب", "Demo range: 20 m": "النطاق التجريبي: 20 م", "Map of Bella, Estella, Brave and Blessy and their distance from their owner": "خريطة مواقع Bella وEstella وBrave وBlessy والمسافة من صاحبتهم", "20 m range": "نطاق 20 متر", "You": "إنتِ", "10 m": "10 م", "Simulated positions": "مواقع افتراضية", "Positions and distances calculated inside QNX": "الموقع والمسافة محسوبان داخل QNX", "— / 4 in range": "— / 4 داخل النطاق", "Playing": "لعب", "Moving away": "ابتعاد", "Out of range": "خارج النطاق", "Returning": "رجوع", "Pack event log": "سجل المجموعة", "Start a play session to track departures and returns.": "ابدئي اللعب حتى نتابع الابتعاد والرجوع.", "Bella · Estella · Brave · Blessy": "الأسماء: Bella · Estella · Brave · Blessy", "Where does the live data come from?": "هذي بيانات فعلية من وين؟", "The collars are simulated. A C program inside QNX moves each collar, calculates distances and detects departures and returns. QEMU sends the output over a virtual serial port to a local bridge on the Mac. The screen only draws the received data.": "الأطواق افتراضية. برنامج C داخل QNX يحرك كل طوق، يحسب المسافة ويحدد الخروج والرجوع. QEMU يوصل النتائج عبر منفذ تسلسلي إلى جسر محلي على الماك، والشاشة ترسم البيانات المستلمة فقط.", "Language": "اللغة", "Interface language": "لغة الواجهة"};
const staticText=[];
const walker=document.createTreeWalker(document.body,NodeFilter.SHOW_TEXT);
while(walker.nextNode()){
 const node=walker.currentNode, en=node.nodeValue;
 if(Object.prototype.hasOwnProperty.call(staticTranslations,en))staticText.push({node,en,ar:staticTranslations[en]});
}
const staticLabels=[...document.querySelectorAll('[aria-label]')].map(node=>({node,en:node.getAttribute('aria-label')})).filter(x=>staticTranslations[x.en]);
function setLanguage(value){
 language=value==='ar'?'ar':'en';
 document.documentElement.lang=language;document.documentElement.dir=language==='ar'?'rtl':'ltr';
 staticText.forEach(x=>{x.node.nodeValue=t(x.en,x.ar);});
 staticLabels.forEach(x=>x.node.setAttribute('aria-label',t(x.en,staticTranslations[x.en])));
 $('language').value=language;
 eventSignature='';
 if(snapshot)render(snapshot);
}
$('language').addEventListener('change',event=>setLanguage(event.target.value));

function connection(data){
 $('connection').className='pill '+(data.connected?'live':'off');
 $('connection-text').textContent=data.connected?t('Connected to QNX 8.0','متصل بـ QNX 8.0'):t('Connection not ready','الاتصال غير جاهز');
 const s=data.state;
 $('start').disabled=!data.connected||!s||s.running||pending;
 $('start').textContent=pending?t('Waiting for QNX…','بانتظار رد QNX…'):s?.running?t('Demo running','التجربة شغّالة'):s?.done?t('Replay demo','أعيدي التجربة'):START_LABEL();
 $('session').textContent=s?.run_id?t(`Session ${s.run_id} · ${s.done?'completed & logged':s.running?'running':'ready'}`,`الجلسة ${s.run_id} · ${s.done?'اكتملت ومحفوظة':s.running?'شغّالة الآن':'جاهزة'}`):t('Session not started','الجلسة لم تبدأ');
 $('evidence').textContent=data.meta?t(`Source: ${data.meta.os} ${data.meta.release} · Message ${s?.seq??'—'} · QNX tests: ${data.tests?.passed??0} passed, ${data.tests?.failed??0} failed · Log: ${data.session}`,`المصدر: ${data.meta.os} ${data.meta.release} · رسالة رقم ${s?.seq??'—'} · اختبارات داخل QNX: ${data.tests?.passed??0} ناجحة، ${data.tests?.failed??0} فاشلة · سجل: ${data.session}`):t('Waiting for QNX to boot and pass its tests…','بانتظار إقلاع النظام ونجاح اختباراته…');
}
function banner(title,sub,badge,style=''){
 $('banner').className='banner '+style;$('status-title').textContent=title;$('status-sub').textContent=sub;$('status-badge').textContent=badge;
}
function steps(index){[...$('steps').children].forEach((node,i)=>node.className='step '+(i===index?'current':i<index?'past':''));}
function events(data,format){
 const rows=(data.events??[]).filter(e=>!e.module&&e.run_id===data.state?.run_id);
 const signature=rows.map(e=>e.event_id).join(',')+':'+data.state?.run_id;
 if(signature===eventSignature)return;eventSignature=signature;
 $('event-count').textContent=t(`${rows.length} ${rows.length===1?'event':'events'}`,`${rows.length} أحداث`);
 if(!rows.length){$('events').innerHTML=t('<li class="empty">Events appear during the demo and remain logged after it ends.</li>','<li class="empty">الأحداث تظهر هنا وقت التجربة، وتبقى محفوظة بعد انتهائها.</li>');return;}
 const start=rows[0].qnx_ms;
 $('events').innerHTML=[...rows].reverse().map(e=>{const r=format(e);return `<li><span class="event-icon ${r.color??''}">${r.icon??'•'}</span><div><div class="event-title">${esc(r.title)}</div><div class="event-info">${t('After','بعد')} ${fmt((e.qnx_ms-start)/1000)} ${t('s','ث')} · ${esc(r.info??'')}</div></div></li>`;}).join('');
}
async function send(action,extra={}){
 if(pending)return;pending=true;$('error').textContent='';if(snapshot)render(snapshot);
 try{
  const response=await fetch('/api/command',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action,...extra})});
  const result=await response.json();
  if(!response.ok||!result.accepted)throw Error(result.error||result.reason||t('QNX did not confirm the command','لم يؤكد QNX تنفيذ الأمر'));
 }catch(error){$('error').textContent=t('Command not confirmed: ','ما تأكد تنفيذ الأمر: ')+error.message;}
 finally{pending=false;await pollOnce();}
}
async function pollOnce(){
 try{const response=await fetch('/api/state',{cache:'no-store'});if(!response.ok)throw Error('HTTP '+response.status);snapshot=await response.json();render(snapshot);}
 catch(error){if(snapshot){snapshot={...snapshot,connected:false};render(snapshot);}else connection({connected:false});banner(t('Connection lost','الاتصال منقطع'),t('Any readings shown are the last received data. Controls are disabled.','القراءات الظاهرة، إن وجدت، هي آخر بيانات مستلمة. الأزرار متوقفة.'),t('Disconnected','غير متصل'),'off');}
}
async function poll(){await pollOnce();setTimeout(poll,400);}
$('start').addEventListener('click',()=>send('start'));
const START_LABEL=()=>t('Start play session','ابدئي اللعب');
const colors=['#8760c5','#238b8e','#d58027','#4272bd'];
function render(data){
 connection(data);if(window.renderBark)window.renderBark(data);if(window.renderActivity)window.renderActivity(data);if(window.renderOuting)window.renderOuting(data);if(window.renderHomeTraining)window.renderHomeTraining(data);if(window.renderLost)window.renderLost(data);
 const a=data.state?.activity,o=data.state?.outing;
 if(a?.unified&&o?.id===a.run_id&&!data.state.running){
  const mapped=(data.events??[]).filter(e=>e.module==='outing'&&e.outing_id===o.id).map(e=>({...e,module:undefined,run_id:o.id,qnx_ms:e.elapsed_s*1000,type:e.type==='outing_started'?'session_started':e.type==='outing_ended'?'session_completed':e.type}));
  data={...data,events:mapped,samples:[],state:{...data.state,run_id:o.id,running:o.active,done:o.done,phase:o.active?'playing':'complete',dogs:a.dogs.map(d=>({...d,x:d.x-a.owner.x,y:d.y-a.owner.y,distance:d.owner_distance_m,outside:d.owner_distance_m>20,peak:Math.max(d.owner_distance_m,...mapped.filter(e=>e.dog_id===d.id).map(e=>e.peak||0))}))}};
 }
 const s=data.state;if(!s)return;
 const outside=s.dogs.filter(d=>d.outside),returned=data.events.filter(e=>e.run_id===s.run_id&&e.type==='dog_returned');
 if(!data.connected)banner(t('Connection lost — last known positions','الاتصال منقطع — مواقع سابقة'),t('Current collar positions cannot be confirmed until QNX reconnects.','ما نقدر نأكد مواقع الأطواق الحالية إلى أن يرجع اتصال QNX.'),t('Disconnected','غير متصل'),'off');
 else if(outside.length){const d=outside[0];banner(t(`${d.name} is out of range`,`${d.name} خارج نطاق اللعب`),t(`${fmt(d.distance)} m from you · Peak distance: ${fmt(d.peak)} m`,`يبعد ${fmt(d.distance)} م عنج · أعلى بعد مسجل ${fmt(d.peak)} م`),t('Range alert','تنبيه ابتعاد'),'alert');}
 else if(returned.length){const e=returned.at(-1);banner(t(`${e.dog_name} returned to range`,`${e.dog_name} رجع داخل النطاق`),s.done?t(`Session complete. Peak distance: ${fmt(e.peak)} m. The event is logged.`,`اكتملت الجلسة. أعلى بعد له كان ${fmt(e.peak)} م، والحدث محفوظ.`):t('Back with the pack. Position tracking continues.','رجع للمجموعة؛ نكمل متابعة المواقع.'), t('4 / 4 in range','4 / 4 داخل النطاق'));}
 else banner(t('All four dogs are in range','الأربعة داخل نطاق اللعب'),s.running?t('Positions update from the simulation inside QNX.','المواقع تتحدث من المحاكاة داخل QNX.'):t('Start play. In this demo, Brave moves away and then returns.','ابدئي اللعب؛ في هالتجربة Brave يبتعد ثم يرجع.'),t('4 / 4 in range','4 / 4 داخل النطاق'));
 $('group-count').textContent=t(`${4-outside.length} / 4 in range`,`${4-outside.length} / 4 داخل النطاق`);
 $('dogs').innerHTML=s.dogs.map((d,i)=>`<article class="dog-card ${d.outside?'outside':''}" style="--dog:${colors[i]}"><div class="dog-name"><span class="dog-dot"></span>${esc(d.name)}</div><div class="distance">${fmt(d.distance)} <span>${t('m','م')}</span></div><div class="dog-state">${d.outside?t('Out of range · needs attention','خارج النطاق · يحتاج انتباه'):t('In play range','داخل نطاق اللعب')}</div><div class="collar-id">${esc(d.id)}</div></article>`).join('');
 $('markers').innerHTML=s.dogs.map((d,i)=>`<g class="marker" transform="translate(${300+d.x*5},${220-d.y*5})"><circle r="${d.outside?16:12}" fill="white" stroke="${d.outside?'#bd3944':colors[i]}" stroke-width="${d.outside?3:2}"/><circle r="6" fill="${colors[i]}"/><text y="-22" text-anchor="middle" class="dog-label" fill="${d.outside?'#bd3944':colors[i]}">${esc(d.name)}</text></g>`).join('');
 const samples=data.samples.filter(p=>p.run_id===s.run_id).slice(-55);
 $('trails').innerHTML=s.dogs.map((d,i)=>`<polyline points="${samples.map(p=>{const q=p.dogs[i];return `${300+q.x*5},${220-q.y*5}`;}).join(' ')}" fill="none" stroke="${colors[i]}" stroke-width="2" opacity=".25"/>`).join('');
 steps(s.phase==='ready'||s.phase==='playing'?0:s.phase==='moving_out'?1:s.phase==='outside'?2:3);
 events(data,e=>({mode_changed:{title:t('Switched to '+(e.mode==='on_leash'?'On Leash':'Free Play'),'تبدّل الوضع إلى '+(e.mode==='on_leash'?'بالليش':'اللعب الحر')),info:t('Same outing; measurements continue','نفس الطلعة؛ القياسات مستمرة'),icon:'↔'},session_started:{title:t('Play session started','بدأت جلسة اللعب'),info:t('Four independent virtual collars','أربعة أطواق مستقلة'),icon:'▶'},dog_left_range:{title:t(`${e.dog_name} crossed the range boundary`,`${e.dog_name} تجاوز نطاق اللعب`),info:t(`${fmt(e.distance)} m · ${e.dog_id}`,`${fmt(e.distance)} م · ${e.dog_id}`),color:'red',icon:'!'},dog_returned:{title:t(`${e.dog_name} returned to range`,`${e.dog_name} رجع داخل النطاق`),info:t(`Returned at ${fmt(e.distance)} m · Peak distance: ${fmt(e.peak)} m`,`رجع عند ${fmt(e.distance)} م · أبعد نقطة ${fmt(e.peak)} م`),color:'green',icon:'✓'},session_completed:{title:t('Play session completed','اكتملت جلسة اللعب'),info:t('Departure and return preserved in the log','الابتعاد والرجوع محفوظين في السجل'),color:'green',icon:'✓'}}[e.type]??{title:e.type}));
}
poll();
