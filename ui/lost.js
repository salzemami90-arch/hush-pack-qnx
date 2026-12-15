/* View only. QNX owns scenario progression, accepted positions and timestamps. */
let lostDownload=null;
const lostEventName=type=>({
 search_demo_started:t('Search simulation started','بدأت محاكاة البحث'),location_received:t('Location report received','وصل تقرير موقع'),cellular_link_lost:t('Cellular connection lost','انقطع اتصال الموبايل'),satellite_send_requested:t('Satellite send requested — waiting','طلب إرسال فضائي — بانتظار الوصول'),satellite_delivery_confirmed:t('Satellite delivery confirmed in simulation','تأكد وصول الرسالة بمحاكاة القمر'),satellite_timeout:t('Satellite attempt timed out — no new location','انتهت مهلة القمر — ما وصل موقع يديد'),satellite_still_waiting:t('Satellite delivery delayed','تأخر وصول رسالة القمر'),older_fix_rejected:t('Older report rejected — marker preserved','رفضنا موقع أقدم — حافظنا على الأحدث'),duplicate_fix_rejected:t('Duplicate report ignored','تجاهلنا التقرير المكرر'),cellular_link_restored:t('Cellular connection restored','رجع اتصال الموبايل'),observation_ended:t('Test ended — dog recovery is not confirmed','انتهى الاختبار — العثور على الكلب مو مؤكد')
}[type]??type);
window.renderLost=data=>{
 const l=data.state?.lost;if(!l)return;
 const busy=Boolean(data.state?.home?.active||data.state?.outing?.active||data.state?.running||data.state?.activity?.running||data.state?.bark?.running),live=data.connected;
 $('lost-start').disabled=!live||pending||l.active||busy;$('lost-stop').disabled=!live||pending||!l.active;
 $('lost-scenario').disabled=l.active||pending;$('lost-dog').disabled=l.active||pending;
 if(l.active){for(const id of ['home-start','unified-start','unified-mode','start','bark-start','activity-start'])$(id).disabled=true;$('unified-summary').textContent=t('Find My Pets simulation is running. End it before starting another mode.','محاكاة Find My Pets شغالة؛ أنهيها قبل وضع ثاني.');}
 if(l.active){$('lost-dog').value=String(['Goush','Bella','Estella','Brave','Blessy'].indexOf(l.dog_name));$('lost-scenario').value=l.scenario;}
 const f=l.fix,q=l.quality,historical=!live||!l.active;
 $('lost-title').textContent=l.id&&!l.active?t(`Last search · ${l.dog_name}`,`آخر بحث · ${l.dog_name}`):l.id?t(`Finding ${l.dog_name}`,`نبحث عن ${l.dog_name}`):t('Find My Pets','Find My Pets');
 let title=t('Ready to try','جاهزين للتجربة'),description=t('Choose a scenario. Watch what happens when cellular coverage disappears.','اختاري سيناريو وشوفي شنو يصير إذا انقطعت تغطية الموبايل.');
 if(busy&&!l.active)description=t('Finish the current Home or outdoor session before starting this separate test.','أنهي متابعة البيت أو الطلعة الحالية قبل هالاختبار المنفصل.');
 if(l.id){
  title=!live?t('QNX disconnected — historical data','QNX منقطع — بيانات سابقة'):!l.active?t('Test ended · recovery not confirmed','انتهى الاختبار · العثور مو مؤكد'):l.satellite==='failed'?t('No satellite delivery','رسالة القمر ما وصلت'):q==='last_known'?t('Last known location · current position unknown','آخر موقع معروف · المكان الحالي غير معروف'):t('Recent location report','تقرير موقع حديث');
  description=!live?t('No new location can be confirmed. The displayed age was measured at the last QNX update.','ما نقدر نأكد موقع يديد. عمر القراءة محسوب عند آخر تحديث من QNX.'):!l.active?t('Results are saved as a simulation. Restored connectivity does not mean the dog was found.','النتائج محفوظة كمحاكاة. رجوع الاتصال ما يعني لقينا الكلب.'):l.satellite==='awaiting_delivery'?t('A message is pending. Requesting a send does not confirm delivery.','الرسالة بالانتظار. طلب الإرسال مو تأكيد وصول.'):l.satellite==='failed'?t('Keep the last known position. Do not invent a new one.','نحتفظ بآخر موقع معروف، ما نخترع موقع يديد.'):t('The marker moves only when QNX accepts a newer location report.','العلامة تتحرك بس إذا QNX قبل تقرير موقع أحدث.');
 }
 $('lost-status-title').textContent=title;$('lost-status-detail').textContent=description;
 $('lost-banner').className='lost-banner '+(historical?'historical':q==='last_known'||l.satellite==='failed'?'warning':'recent');
 $('lost-elapsed').textContent=l.id?`${fmt(l.elapsed_s)} / 28 s`:t('28-second virtual test','اختبار افتراضي 28 ثانية');
 $('lost-cell').textContent=l.id?(l.cellular==='available'?t('Available','متاح'):t('Unavailable','غير متاح')):'—';
 $('lost-satellite').textContent=l.id?({idle:t('Not requested','ما طلبنا إرسال'),awaiting_delivery:t('Awaiting delivery','بانتظار الوصول'),delivered:t('Delivered','وصلت'),failed:t('Failed / timed out','فشل / انتهت المهلة')}[l.satellite]):'—';
 $('lost-cell-box').dataset.status=l.id&&l.cellular==='available'?'good':'unknown';$('lost-sat-box').dataset.status=l.satellite==='failed'?'bad':l.satellite==='delivered'?'good':'unknown';
 $('lost-age').textContent=f?`${fmt(f.age_s)} s`:'—';$('lost-source').textContent=f?(f.source==='satellite'?t('Satellite · simulated','قمر صناعي · افتراضي'):t('Cellular · simulated','شبكة موبايل · افتراضية')):'—';
 $('lost-timing').textContent=f?t(`Measured at ${fmt(f.sampled_s)} s · received at ${fmt(f.received_s)} s · delivery delay ${fmt(f.delivery_delay_s)} s`,`الموقع عند ${fmt(f.sampled_s)} ث · وصل عند ${fmt(f.received_s)} ث · تأخير ${fmt(f.delivery_delay_s)} ث`):t('No location received yet.','ما وصل موقع للحين.');
 $('lost-map-note').textContent=historical?t('Historical test position','موقع سابق من الاختبار'):q==='last_known'?t('Last reported point — not the current position','آخر نقطة وصلتنا — مو الموقع الحالي'):t('Recent reported point — not continuous tracking','نقطة حديثة وصلتنا — مو تتبع متواصل');
 $('lost-rejected').textContent=String(l.rejected);$('lost-accepted').textContent=String(l.accepted);
 const marker=$('lost-marker');marker.innerHTML=f?`<g transform="translate(${70+f.x*4},${265-f.y*4})"><circle r="${f.accuracy_m*4}" fill="${historical||q==='last_known'?'#dbad4d22':'#7261b522'}" stroke="${historical||q==='last_known'?'#a97b26':'#7261b5'}" stroke-dasharray="5 5"/><circle r="9" fill="${historical||q==='last_known'?'#a97b26':'#7261b5'}" stroke="white" stroke-width="3"/><text y="-42" text-anchor="middle" fill="#382e51">${esc(l.dog_name)}</text></g>`:'';
 $('lost-map-accuracy').textContent=f?t(`Illustrative uncertainty radius: ${fmt(f.accuracy_m)} m. Virtual coordinates only.`,`نطاق عدم يقين توضيحي: ${fmt(f.accuracy_m)} م. إحداثيات افتراضية فقط.`):t('No map service or real GPS is connected.','ماكو اتصال بخريطة فعلية أو GPS.');
 $('lost-events').innerHTML=l.events?.length?[...l.events].reverse().map(e=>`<li><time>${fmt(e.at_s)} s</time><span>${esc(lostEventName(e.type))}${e.type==='location_received'?`<small>${t('Location measured at','الموقع مقاس عند')} ${fmt(e.sampled_s)} s · #${e.packet}</small>`:''}</span></li>`).join(''):`<li>${t('Events will appear here from QNX.','أحداث QNX تظهر هنا.')}</li>`;
 lostDownload=(data.lost_reports??[]).findLast(r=>r.session===data.session&&r.report.lost.id===l.id)??null;
 $('lost-download').disabled=!lostDownload;
 $('lost-save-status').textContent=lostDownload?(lostDownload.saved?t('QNX report saved on this Mac.','تقرير QNX محفوظ على الماك.'):t('Disk save failed. Download the received report.','فشل الحفظ على القرص. نزلي التقرير المستلم.')):t('A report is saved when this test ends.','ينحفظ التقرير لما ينتهي الاختبار.');
};
$('tab-lost').addEventListener('click',()=>showDemo('lost'));
$('lost-start').addEventListener('click',()=>send('lost_start',{dog:Number($('lost-dog').value),scenario:$('lost-scenario').value}));
$('lost-stop').addEventListener('click',()=>send('lost_end'));
$('lost-download').addEventListener('click',()=>{if(!lostDownload)return;const r=lostDownload,u=URL.createObjectURL(new Blob([JSON.stringify(r,null,2)],{type:'application/json'})),a=document.createElement('a');a.href=u;a.download=`find-my-pets-${r.session}-${r.report.lost.id}.json`;a.click();setTimeout(()=>URL.revokeObjectURL(u),1000);});

// Open a requested view without sending a command to the guest.
function openPackView(){
 const view=location.hash.slice(1);
 if(!['training','activity','lost','home','play','bark'].includes(view))return;
 showDemo(view);
 if(view==='training'&&!snapshot?.state?.outing?.active)$('unified-mode').value='free_play';
}
openPackView();
window.addEventListener('hashchange',openPackView);
