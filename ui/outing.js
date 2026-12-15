/* Unified outing controls and report presentation. QNX owns all calculations. */
let unifiedReport=null,toastTimes=new Map(),unifiedSeenSession='';
const outingModeName=m=>m==='on_leash'?t('On Leash','بالليش'):t('Free Play','لعب حر');
window.renderGlobalBarks=function(){
 const root=$('global-bark-alerts');if(snapshot?.state?.home?.active&&$('home-alerts')?.value==='record'){root.innerHTML='';return;}if(!snapshot){root.innerHTML='';return;}
 const current=snapshot.state?.bark?.run_id,now=performance.now();
 const rows=[...liveBarks.values()].filter(e=>e.run_id===current).filter(e=>{
  if(!toastTimes.has(e.event_id))toastTimes.set(e.event_id,now);
  return now-toastTimes.get(e.event_id)<8000;
 }).slice(-3);
 root.innerHTML=rows.map(e=>`<article class="global-bark-alert ${e.ended?'ended':''}" data-global-alert="${e.event_id}"><strong>${esc(e.dog_name)} · ${e.ended?t('bark stopped','توقف النباح'):t('bark detected','اكتشفنا نباح')}</strong><small>${e.replayed?t('Recovered event','حدث مسترجع'):t('QNX alert','تنبيه QNX')} · ${barkSeconds(e.onset_us,e.session_start_us)}</small>${!snapshot.connected?`<small>${t('Connection lost · historical event','الاتصال منقطع · حدث سابق')}</small>`:''}</article>`).join('');
};
window.renderOuting=function(data){
 if(unifiedSeenSession!==data.session){unifiedSeenSession=data.session;toastTimes.clear();}
 const o=data.state?.outing,a=data.state?.activity,active=Boolean(o?.active),live=data.connected;
 const other=Boolean(data.state?.running||a?.running||data.state?.bark?.running);
 $('start').hidden=Boolean(a?.unified&&!data.state?.running);
 $('bark-start').hidden=active;
 $('unified-start').disabled=!live||other||pending;
 $('unified-end').disabled=!live||!active||pending;
 $('unified-mode').disabled=!live||pending||(other&&!active);
 if(active)$('unified-mode').value=o.mode;
 $('unified-status').textContent=!live?t('Disconnected','غير متصل'):active?t('Outing live','الطلعة شغالة'):o?.done?t('Outing ended','انتهت الطلعة'):t('Ready','جاهز');
 $('unified-summary').textContent=!live?t('Live monitoring unavailable. Shown values are historical.','المراقبة المباشرة غير متاحة؛ القيم المعروضة سابقة.'):active?t(`${seconds(o.elapsed_s)} · Activity, pulse and bark monitoring running · ${outingModeName(o.mode)}`,`${seconds(o.elapsed_s)} · النشاط والنبض والنباح شغالين · ${outingModeName(o.mode)}`):other?t('A standalone test is running. Wait for it to finish before starting one outing.','اختبار منفصل شغال؛ انتظري يخلص قبل بداية الطلعة.'):o?.done?t(`Outing ended at ${seconds(o.elapsed_s)}. Review the report; no monitoring continues until you start again.`,`انتهت الطلعة بعد ${seconds(o.elapsed_s)}. راجعي التقرير؛ المراقبة ترجع لما تبدين طلعة يديدة.`):t('One button starts activity, simulated pulse and bark monitoring together.','زر واحد يبدأ النشاط والنبض الافتراضي والنباح مع بعض.');
 $('unified-modes').innerHTML=(o?.modes??[]).map(m=>`<span>${outingModeName(m.mode)} · ${seconds(m.from_s)}–${seconds(m.to_s)}</span>`).join('');
 const events=(data.events??[]).filter(e=>e.outing_id===o?.id&&o?.id);
 const label=e=>e.type.startsWith('recall_')?`${e.dog_name} · ${t('Recall','نداء')} · ${e.type.slice(7).replaceAll('_',' ')}`:e.type==='bark_started'?`${e.dog_name} · ${t('bark started','بدأ النباح')}`:e.type==='bark_ended'?`${e.dog_name} · ${t('bark stopped','توقف النباح')}`:e.type==='mode_changed'?outingModeName(e.mode):e.type==='dog_left_range'?`${e.dog_name} · ${t('out of range','خارج النطاق')}`:e.type==='dog_returned'?`${e.dog_name} · ${t('returned','رجع')}`:e.type==='outing_started'?t('Outing started','بدأت الطلعة'):t('Outing ended','انتهت الطلعة');
 $('unified-events').innerHTML=events.slice(-12).map(e=>`<li>${esc(label(e))} <small>${seconds(e.elapsed_s??((e.type==='bark_ended'?e.end_us:e.onset_us)-e.session_start_us)/1e6)}</small></li>`).join('');
 unifiedReport=(data.activity_reports??[]).find(r=>r.session===data.session&&r.report.outing?.id===o?.id)??null;
 $('unified-download').disabled=!unifiedReport;
 $('unified-report-status').textContent=unifiedReport?(unifiedReport.saved?t('One QNX report saved: mode timeline, activity, pulse and all outing events.','تقرير QNX واحد انحفظ: أوضاع الطلعة والنشاط والنبض وكل الأحداث.'):t('Report received; saving failed. Download a copy now.','وصل التقرير لكن الحفظ فشل؛ نزلي نسخة الحين.')):t('The complete report is generated when the outing ends. Recent events appear above.','يتجهز التقرير الكامل لما تنتهي الطلعة. أحدث الأحداث تظهر فوق.');
 if(unifiedReport?.report.outing.active_barks_at_end.length)$('unified-report-status').textContent+=' '+t('Some bark episodes were still active when observation ended; no stop was inferred.','بعض أحداث النباح كانت مستمرة عند نهاية المراقبة؛ ما افترضنا إنها توقفت.');
 if(unifiedReport&&!unifiedReport.report.outing.events_complete)$('unified-report-status').textContent+=' '+t('Event history is incomplete: capacity reached.','سجل الأحداث غير مكتمل: امتلأت سعته.');
 if(active){$('start').disabled=true;$('bark-start').disabled=true;$('outing-mode').disabled=true;$('activity-start').disabled=true;}
 renderGlobalBarks();
};
$('unified-start').addEventListener('click',()=>{
 const training=!$('training-panel').hidden && $('unified-mode').value==='free_play';
 if(!training)showDemo('activity');
 send('outing_start',{mode:$('unified-mode').value});});
$('unified-end').addEventListener('click',()=>send('outing_end'));
$('unified-mode').addEventListener('change',()=>{if(snapshot?.state?.outing?.active)send('outing_mode',{mode:$('unified-mode').value});});
$('unified-download').addEventListener('click',()=>{if(!unifiedReport)return;const url=URL.createObjectURL(new Blob([JSON.stringify(unifiedReport,null,2)],{type:'application/json'}));const a=document.createElement('a');a.href=url;a.download=`hush-pack-outing-${unifiedReport.session}-${unifiedReport.report.outing.id}.json`;a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);});
setInterval(()=>{if(snapshot)renderGlobalBarks();},1000);
