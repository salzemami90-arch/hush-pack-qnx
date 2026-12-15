/* Presentation only. All activity metrics and final reports originate in QNX. */
let selectedActivityDog='collar-01',activityRegistry='',activityReport=null;
const activityLabel=k=>({resting:t('Resting','راحة'),walking:t('Walking','مشي'),running:t('Running','ركض'),unknown:t('Unknown','غير معروف')}[k]??k);
const seconds=n=>Number(n).toFixed(1)+' '+t('s','ث');
function chooseActivityDog(id){selectedActivityDog=id;if(snapshot)renderActivity(snapshot);}
for(const id of ['activity-dog-cards','activity-markers']){
 $(id).addEventListener('click',e=>{const item=e.target.closest('[data-dog-id]');if(item)chooseActivityDog(item.dataset.dogId);});
 if(id==='activity-markers')$(id).addEventListener('keydown',e=>{if(e.key==='Enter'||e.key===' '){const item=e.target.closest('[data-dog-id]');if(item){e.preventDefault();chooseActivityDog(item.dataset.dogId);}}});
}
window.renderActivity=function(data){
 const a=data.state?.activity,live=Boolean(data.connected&&data.activity_tests?.failed===0);
 $('activity-start').disabled=!live||!a||a.running||pending;
 $('activity-start').hidden=Boolean(data.state?.outing?.active);
 $('outing-mode').disabled=!live||Boolean(a?.running)||pending;
 $('activity-start').textContent=pending?t('Waiting for QNX…','بانتظار QNX…'):a?.running?t('Outing running','الطلعة شغالة'):a?.done?t('Replay standalone activity test','أعيدي اختبار النشاط المنفصل'):t('Start standalone activity test','ابدئي اختبار النشاط المنفصل');
 $('activity-status').textContent=!live?t('Connection unavailable. Values shown are previous data, not current activity.','الاتصال غير متاح؛ القيم المعروضة سابقة وليست نشاطًا حاليًا.'):a?.running?t('Same outing time, different movement. Select any dog to see their activity.','نفس مدة الطلعة، وحركة مختلفة. اختاري أي كلب وشوفي نشاطه.'):a?.done?t('Outing complete. Compare movement and rest in the saved session report.','اكتملت الطلعة. قارني الحركة والراحة في تقرير الجلسة المحفوظ.'):t('Four virtual collars. A 24-second outing with different movement and rest patterns.','أربعة أطواق افتراضية. طلعة 24 ثانية بأنماط مختلفة من الحركة والراحة.');
 if(!a)return;
 if(a.running)$('outing-mode').value=a.mode;
 $('activity-markers').style.visibility=a.run_id?'visible':'hidden';
 $('activity-elapsed').textContent=`${seconds(a.elapsed_s)} / ${seconds(a.duration_s)}`;
 $('activity-progress-fill').style.width=`${100*a.elapsed_s/a.duration_s}%`;
 $('activity-run-id').textContent=t(`Session ${a.run_id}`,`جلسة ${a.run_id}`);
 $('activity-count').textContent=t(`${a.dogs.length} collars`,`${a.dogs.length} أطواق`);
 const leash=a.mode==='on_leash', scale=a.unified?4:leash?80:8;
 $('outing-mode-confirmed').textContent=(a.running?t('Current: ','الحالي: '):a.done?t('Report: ','التقرير: '):'')+(leash?t('On Leash','بالليش'):t('Free Play','لعب حر'));
 $('activity-owner').textContent=t('You','إنتِ');$('activity-map-note').textContent=leash?t('Moving with you · 2 m outer ring','يتحركون معاج · الدائرة الخارجية 2 م'):t('Virtual metres · 20 m outer ring','أمتار افتراضية · الدائرة الخارجية 20 م');
 if(a.running&&leash)$('activity-status').textContent=t('On Leash: you and the four collars walk together. Heart rate and activity continue together.','بالليش: إنتي والأطواق الأربعة تمشون مع بعض. النبض والنشاط مستمرين مع بعض.');
 if(a.unified){
 $('activity-elapsed').textContent=seconds(a.elapsed_s)+' / '+t('2 min demo limit','حد التجربة دقيقتين');
 $('activity-map-note').textContent=t('Owner-centred · 40 m outer ring · 20 m inner ring','حول صاحبتهم · دائرة خارجية 40 م · داخلية 20 م');
 if(a.running)$('activity-status').textContent=data.state.outing?.gathering?t('Gathering for On Leash. Positions move continuously; totals are retained.','يتجمعون للمشي بالليش. المواقع تتحرك تدريجيًا والحسابات مستمرة.'):t('One outing: activity, pulse and bark monitoring are running together. Switch mode above or end when ready.','طلعة واحدة: النشاط والنبض والنباح شغالين مع بعض. بدّلي الوضع فوق أو أنهي الطلعة.');
 }
 const registry=a.dogs.map(d=>d.id+':'+d.name).join('|');
 if(registry!==activityRegistry){
  activityRegistry=registry;
  $('activity-dog-cards').innerHTML=a.dogs.map((d,i)=>`<button class="activity-dog-row" data-dog-id="${esc(d.id)}" style="--dog:${colors[i%colors.length]}"></button>`).join('');
  $('activity-markers').innerHTML=a.dogs.map((d,i)=>`<g data-dog-id="${esc(d.id)}" role="button" tabindex="0" aria-label="${esc(d.name)}"><circle r="13" fill="white" stroke="${colors[i%colors.length]}" stroke-width="2"/><circle r="6" fill="${colors[i%colors.length]}"/><text y="-21" text-anchor="middle" fill="${colors[i%colors.length]}">${esc(d.name)}</text></g>`).join('');
 }
 for(const [i,d] of a.dogs.entries()){
  const row=$('activity-dog-cards').children[i],marker=$('activity-markers').children[i];
  const selected=d.id===selectedActivityDog;
  row.classList.toggle('selected',selected);row.setAttribute('aria-pressed',String(selected));
  const total=a.elapsed_s||1;
  row.innerHTML=`<span class="activity-dog-title"><strong>${esc(d.name)}</strong><span>${fmt(d.distance_m)} m · ${seconds(d.active_s)} ${t('active','نشاط')}</span></span><span class="activity-stacked" aria-hidden="true"><i class="rest" style="width:${100*d.rest_s/total}%"></i><i class="walk" style="width:${100*d.walk_s/total}%"></i><i class="run" style="width:${100*d.run_s/total}%"></i><i class="unknown" style="width:${100*d.unknown_s/total}%"></i></span><span class="activity-breakdown">${t('Rest','راحة')} ${seconds(d.rest_s)} · ${t('Walk','مشي')} ${seconds(d.walk_s)} · ${t('Run','ركض')} ${seconds(d.run_s)}${d.unknown_s?' · '+t('Unknown','غير معروف')+' '+seconds(d.unknown_s):''}</span>`;
  marker.setAttribute('transform',`translate(${240+(d.x-(a.owner?.x??0))*scale},${200-(d.y-(a.owner?.y??0))*scale})`);marker.setAttribute('aria-pressed',String(selected));marker.firstElementChild.setAttribute('stroke-width',selected?4:2);
 }
 const d=a.dogs.find(d=>d.id===selectedActivityDog)??a.dogs[0];if(!d)return;
 $('activity-selected-name').textContent=d.name;
 $('activity-selected-status').textContent=!live?t('Data unavailable','البيانات غير متاحة'):!a.run_id?t('Ready','جاهز'):a.done?t('Session ended','انتهت الجلسة'):activityLabel(d.status);
 $('activity-distance').textContent=a.run_id?fmt(d.distance_m):'—';$('activity-owner-distance').textContent=a.run_id?fmt(d.owner_distance_m)+' m':'—';
 $('activity-speed-label').textContent=a.done?t('Last measured speed','آخر سرعة مقاسة'):t('Current speed','السرعة الحالية');
 $('activity-speed').textContent=a.run_id&&live&&d.status!=='unknown'?fmt(d.speed_mps)+' m/s':'—';
 const h=d.pulse, valid=live&&a.run_id&&h?.quality==='valid';
 $('pulse-bpm').textContent=valid?Math.round(h.bpm):'—';
 $('pulse-average').textContent=h?.average_bpm!=null?Math.round(h.average_bpm)+' BPM':'—';
 $('pulse-peak').textContent=h?.peak_bpm!=null?Math.round(h.peak_bpm)+' BPM':'—';
 const quality={valid:t('Valid simulated signal','إشارة افتراضية صالحة'),stale:t('Stale reading · waiting for a new sample','قراءة قديمة · ننتظر عينة يديدة'),poor_signal:t('Poor signal · reading unavailable','إشارة ضعيفة · القراءة غير متاحة'),unavailable:t('No reading yet','للحين ماكو قراءة')}[h?.quality]??t('No reading yet','للحين ماكو قراءة');
 $('pulse-quality').textContent=!live?t('Disconnected · no live heart-rate reading','مفصول · ماكو قراءة نبض مباشرة'):a.done?t('Session ended · last sample: ','انتهت الجلسة · آخر عينة: ')+quality:quality;
 $('pulse-quality').dataset.quality=live?(h?.quality??'unavailable'):'unavailable';
 $('activity-active').textContent=seconds(d.active_s);$('activity-rest').textContent=seconds(d.rest_s);
 $('activity-insight').textContent=a.elapsed_s?t(`${d.name}: ${seconds(d.active_s)} moving and ${seconds(d.rest_s)} resting during ${seconds(a.elapsed_s)} of this outing.`,`${d.name}: ${seconds(d.active_s)} حركة و${seconds(d.rest_s)} راحة خلال ${seconds(a.elapsed_s)} من هالطلعة.`):t('Outing time and movement time are different measurements.','مدة الطلعة ووقت الحركة قياسان مختلفان.');
 activityReport=(data.activity_reports??[]).find(r=>r.session===data.session&&r.report.activity.run_id===a.run_id)??null;
 $('activity-download').disabled=!activityReport;
 $('activity-report-status').textContent=activityReport?(activityReport.saved?t('QNX report received and saved on this Mac. Download a copy below.','تقرير QNX وصل وانحفظ على الماك. تقدرين تنزلين نسخة.'):t('Report received, but saving on the Mac failed. Download a copy.','وصل التقرير لكن ما انحفظ على الماك؛ نزلي نسخة.')):a.done?t('Waiting for the final QNX report…','بانتظار تقرير QNX النهائي…'):t('A report is generated at the end. No notes are required.','يتجهز التقرير بالنهاية. ما تحتاجين تكتبين ملاحظات.');
 $('activity-evidence').textContent=t(`Source: ${data.meta?.os??'—'} ${data.meta?.release??''} · Activity checks: ${data.activity_tests?.passed??0} passed, ${data.activity_tests?.failed??0} failed · Log: ${data.session}`,`المصدر: ${data.meta?.os??'—'} ${data.meta?.release??''} · اختبارات النشاط: ${data.activity_tests?.passed??0} ناجحة و${data.activity_tests?.failed??0} فاشلة · السجل: ${data.session}`);
};
$('activity-start').addEventListener('click',()=>send($('outing-mode').value==='on_leash'?'leash_start':'activity_start'));
$('activity-download').addEventListener('click',()=>{
 if(!activityReport)return;
 const blob=new Blob([JSON.stringify(activityReport,null,2)],{type:'application/json'}),url=URL.createObjectURL(blob),link=document.createElement('a');link.href=url;link.download=`hush-pack-activity-${activityReport.session}-${activityReport.report.activity.run_id}.json`;link.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
});
