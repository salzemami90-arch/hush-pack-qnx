/* Display only: QNX owns bark detection, episode boundaries and timestamps. */
let barkStreamReady=false,barkStreamSession='',barkClock=null,barkRun=0,barkLanguage=language;
let liveBarks=new Map(),seenBarks=new Set(),barkClient=crypto.randomUUID(),barkStreamGap=false;
const barkSeconds=(us,base=0)=>((us-base)/1e6).toFixed(3)+' s';
function translateBark(){document.querySelectorAll('[data-en]').forEach(n=>n.textContent=language==='ar'?n.dataset.ar:n.dataset.en);}
function phoneRender(){
 const rows=[...liveBarks.values()];
 $('bark-live').innerHTML=rows.length?rows.map(e=>`<article class="bark-alert ${e.ended?'ended':''}" data-bark-alert="${e.event_id}"><strong>${esc(e.dog_name)} ${e.ended?t('stopped','وقف'):t('started barking','بدأ ينبح')}</strong><small>${t('Episode','حدث')} ${e.episode_id} · ${t('Onset','بداية')} ${barkSeconds(e.onset_us,e.session_start_us)}</small><small>${e.ended?t('Episode ended after the silence window.','انتهى الحدث بعد فترة الصمت.'):t('Detected by QNX · live alert','اكتشفه QNX · تنبيه مباشر')}</small>${e.replayed?`<small>${t('Recovered event after reconnect','حدث مسترجع بعد إعادة الاتصال')}</small>`:''}</article>`).join(''):`<p class="empty">${t('Start the bark demo. Each detected onset gets its own alert here.','ابدئي تجربة النباح. لكل بداية مكتشفة تنبيه مستقل هنا.')}</p>`;
 $('bark-live').scrollTop=$('bark-live').scrollHeight;if(window.renderGlobalBarks)window.renderGlobalBarks();
}
async function calibrateBarkClock(){
 let best=null;
 for(let i=0;i<5;i++){
  try{const before=performance.now()*1000;const r=await fetch('/api/clock',{cache:'no-store'});if(!r.ok)continue;const c=await r.json(),after=performance.now()*1000;
   const x={low:c.host_us-after,high:c.host_us-before,at:performance.now(),session:c.session};
   if(!best||x.high-x.low<best.high-best.low)best=x;
  }catch{}
 }
 if(best)barkClock=best;
}
async function reportBarkRender(e,received,rendered,visible){
 if(!barkClock||performance.now()-barkClock.at>10000)await calibrateBarkClock();
 if(!barkClock||barkClock.session!==barkStreamSession)return;
 try{await fetch('/api/receipt',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({session:barkStreamSession,event_id:e.event_id,client_id:barkClient,
  browser_received_us:received,render_us:rendered,host_offset_low_us:barkClock.low,host_offset_high_us:barkClock.high,clock_age_ms:performance.now()-barkClock.at,visible,replayed:e.replayed===true})});}catch{}
}
const barkStream=new EventSource('/api/bark-stream');
barkStream.addEventListener('ready',event=>{
 const data=JSON.parse(event.data);
 if(barkStreamSession&&data.session!==barkStreamSession){liveBarks.clear();seenBarks.clear();barkRun=0;phoneRender();}
 barkStreamSession=data.session;barkStreamReady=true;barkStreamGap=data.history_gap;calibrateBarkClock();
});
barkStream.addEventListener('health',event=>{barkStreamReady=JSON.parse(event.data).connected;});
barkStream.onerror=()=>{barkStreamReady=false;if(snapshot)window.renderBark(snapshot);};
barkStream.addEventListener('bark',event=>{
 const received=performance.now()*1000,e=JSON.parse(event.data),key=barkStreamSession+':'+e.event_id;
 if(seenBarks.has(key))return;seenBarks.add(key);
 if(e.type==='bark_started'){
  liveBarks.set(e.episode_id,e);phoneRender();
  const visible=document.visibilityState==='visible';
  requestAnimationFrame(()=>requestAnimationFrame(()=>{
   const toast=document.querySelector(`[data-global-alert="${e.event_id}"]`);
   const node=toast??document.querySelector(`[data-bark-alert="${e.event_id}"]`);
   if(node){
    const rect=node.getBoundingClientRect(),clip=toast?{top:0,left:0,bottom:innerHeight,right:innerWidth}:$('bark-live').getBoundingClientRect();
    const inView=Math.min(rect.bottom,clip.bottom,innerHeight)>Math.max(rect.top,clip.top,0)&&Math.min(rect.right,clip.right,innerWidth)>Math.max(rect.left,clip.left,0);
    reportBarkRender(e,received,performance.now()*1000,visible&&document.visibilityState==='visible'&&(Boolean(toast)||!$('bark-panel').hidden)&&inView);
   }
  }));
 }else if(e.type==='bark_ended'&&liveBarks.has(e.episode_id)){
  liveBarks.set(e.episode_id,{...liveBarks.get(e.episode_id),ended:true});phoneRender();
 }
 if(snapshot)window.renderBark(snapshot);
});
window.renderBark=function(data){
 const b=data.state?.bark;
 translateBark();if(window.renderGlobalBarks)window.renderGlobalBarks();
 if(barkLanguage!==language){barkLanguage=language;phoneRender();}
 if(b&&b.run_id!==barkRun){barkRun=b.run_id;liveBarks=new Map([...liveBarks].filter(([,e])=>e.run_id===b.run_id));phoneRender();}
 const live=Boolean(data.connected&&barkStreamReady);
 $('bark-stream-status').textContent=live?t('LIVE','مباشر'):t('OFFLINE','غير متصل');
 $('bark-start').disabled=!live||!b||b.running||pending||!barkClock||barkClock.session!==data.session;
 $('bark-start').textContent=pending?t('Waiting for QNX…','بانتظار QNX…'):b?.running?(data.state?.outing?.active?t('Outing monitoring active','مراقبة الطلعة شغالة'):t('Bark demo running','تجربة النباح شغالة')):t('Standalone bark test','اختبار النباح المنفصل');
 $('bark-run').textContent=b?t(`Session ${b.run_id} · ${b.running?'running':b.done?'complete':'ready'}`,`جلسة ${b.run_id} · ${b.running?'شغالة':b.done?'مكتملة':'جاهزة'}`):t('Waiting for QNX','بانتظار QNX');
 $('bark-status').textContent=!live?t('Live alerts unavailable. Previous values are stale; do not infer silence.','التنبيهات المباشرة غير متاحة. القيم السابقة قديمة؛ لا تعني أن الكلاب ساكتة.'):barkStreamGap?t('Reconnected with a history gap. Check saved logs before drawing conclusions.','رجع الاتصال مع فجوة في السجل. راجعي الملفات المحفوظة قبل الاستنتاج.'):b?.running?t('Listening to virtual collars. Bella starts, Brave follows 40 ms later. Estella and Blessy share one timing window.','نتابع الأطواق الافتراضية. Bella تبدأ وBrave بعدها بـ40 مللي ثانية. Estella وBlessy بنفس نافذة التوقيت.'):t('Ready for live bark alerts. The original Free Play demo is available in its own tab.','جاهزين لتنبيهات النباح. ديمو اللعب الأصلي موجود في التبويب الثاني.');
 $('bark-dogs').innerHTML=(b?.dogs??[]).map(d=>{
  // A pushed QNX transition is newer than a pending polling response.
  const latest=[...liveBarks.values()].filter(e=>e.run_id===b.run_id&&e.dog_id===d.id).at(-1);
  const active=latest?!latest.ended:d.active;
  const observationEnded=data.state?.activity?.unified&&data.state?.outing?.done&&!b.running&&active;
  return `<div class="bark-dog ${live&&active?'active':''}"><strong>${esc(d.name)}</strong><span>${!live?t('Status unknown','الحالة غير مؤكدة'):observationEnded?t('Observation ended while barking','انتهت المراقبة وهو ينبح'):active?t('Bark episode active','حدث نباح مستمر'):t('No active episode','لا يوجد حدث مستمر')}</span></div>`;
 }).join('');
 const events=(data.events??[]).filter(e=>e.module==='bark'&&e.run_id===b?.run_id);
 const starts=events.filter(e=>e.type==='bark_started').sort((a,b)=>a.onset_us-b.onset_us||a.event_id-b.event_id);
 const ends=new Map(events.filter(e=>e.type==='bark_ended').map(e=>[e.episode_id,e]));
 $('bark-history-count').textContent=t(`${starts.length} episodes · ${events.length} transitions`,`${starts.length} أحداث · ${events.length} انتقالات`);
 $('bark-history').innerHTML=starts.map((e,i)=>{
  const end=ends.get(e.episode_id),ambiguous=starts.some(x=>x.episode_id!==e.episode_id&&Math.abs(x.onset_us-e.onset_us)<=Math.max(x.onset_uncertainty_us,e.onset_uncertainty_us));
  return `<tr><td><strong>${esc(e.dog_name)}</strong><small>${esc(e.dog_id)} · #${e.episode_id}</small></td><td>${barkSeconds(e.onset_us,e.session_start_us)}</td><td>${end?barkSeconds(end.end_us,e.session_start_us):'—'}</td><td>${end?barkSeconds(end.duration_us):'—'}${end?`<small>${t('Voiced samples','عينات نباح')} ${barkSeconds(end.voiced_us)}</small>`:''}</td><td class="${ambiguous?'ambiguous':'confirmed'}">${ambiguous?t('Order unresolved','الترتيب غير محسوم'):t('Onset','بداية')+' '+(i+1)}<small>${e.onset_uncertainty_us/1000} ms ${t('sample window','نافذة عينة')}</small></td><td>${end?t('Stopped','توقف'):data.state?.activity?.unified&&data.state?.outing?.done&&!b.running?t('Observation ended','انتهت المراقبة'):live?t('Active','مستمر'):t('Unknown','غير مؤكد')}</td></tr>`;
 }).join('');
 const receipts=(data.latencies??[]).filter(x=>x.client_id===barkClient&&x.run_id===b?.run_id&&x.visible&&!x.replayed);
 const last=receipts.at(-1),estimate=last?.estimated_detection_to_render_ms,uncertainty=last?.sync_uncertainty_ms;
 $('bark-latency').textContent=last&&estimate!==null?`${fmt(estimate)} ± ${fmt(uncertainty)} ms`:'—';
 $('bark-roundtrip').textContent=last?.qnx_detection_to_render_confirmation_ms!=null?fmt(last.qnx_detection_to_render_confirmation_ms)+' ms':'—';
 $('bark-measurement').textContent=last?t(`${receipts.length} visible live alerts measured · latest: ${last.dog_name}. QNX onset confirmation took ${fmt(last.detection_lag_ms)} ms. Round trip includes the return acknowledgment; it is not one-way latency.`,`${receipts.length} تنبيهات مباشرة مرئية قسناها · آخرها ${last.dog_name}. تأكيد البداية في QNX استغرق ${fmt(last.detection_lag_ms)} مللي ثانية. الرحلة تشمل رجوع التأكيد وليست تأخير اتجاه واحد.`):t('Waiting for a visible live alert. Replayed or background-tab events are excluded from these delivery metrics.','بانتظار تنبيه مباشر ظاهر. الأحداث المسترجعة أو التي تصل في الخلفية لا تدخل في قياس الوصول هذا.');
};
$('bark-start').addEventListener('click',()=>{document.querySelector('.phone').scrollIntoView({behavior:'smooth',block:'start'});send('bark_start');});
function showDemo(which){
 document.querySelector('.outing-controls').hidden=which==='home'||which==='lost';
 $('bark-panel').hidden=which!=='bark';$('play-panel').hidden=which!=='play';$('activity-panel').hidden=which!=='activity';$('home-panel').hidden=which!=='home';$('training-panel').hidden=which!=='training';$('lost-panel').hidden=which!=='lost';
 for(const kind of ['bark','play','activity','home','training','lost']){const n=$('tab-'+kind);n.classList.toggle('selected',which===kind);n.setAttribute('aria-pressed',String(which===kind));}
}
$('tab-bark').addEventListener('click',()=>showDemo('bark'));$('tab-play').addEventListener('click',()=>showDemo('play'));
translateBark();phoneRender();calibrateBarkClock();setInterval(calibrateBarkClock,4000);

$('tab-activity').addEventListener('click',()=>showDemo('activity'));
