#!/usr/bin/env python3
"""Actual-QNX acceptance of coordinated start/mode/end/report and bounded automatic end."""
import json,time,urllib.request,urllib.error,datetime
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];BASE='http://127.0.0.1:8962';checks=[];snapshots={}
def get():
 with urllib.request.urlopen(BASE+'/api/state',timeout=5) as r:return json.load(r)
def post(action,**extra):
 req=urllib.request.Request(BASE+'/api/command',data=json.dumps(dict(action=action,**extra)).encode(),headers={'Content-Type':'application/json'})
 try:
  with urllib.request.urlopen(req,timeout=6) as r:return r.status,json.load(r)
 except urllib.error.HTTPError as e:return e.code,json.load(e)
def wait(pred,seconds=35):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  d=get()
  if pred(d):return d
  time.sleep(.08)
 raise AssertionError('QNX state timeout')
def check(n,c):
 checks.append(dict(name=n,passed=bool(c)));print('PASS' if c else 'FAIL',n,flush=True);assert c,n

def main():
 d=wait(lambda d:d['connected']);check('real_qnx_and_107_guest_assertions',d['meta']['os']=='QNX' and d['meta']['release']=='8.0.0' and sum(d[k]['passed'] for k in ['tests','bark_tests','activity_tests','wellness_tests','outing_tests'])==107 and all(d[k]['failed']==0 for k in ['tests','bark_tests','activity_tests','wellness_tests','outing_tests']))
 check('end_before_start_rejected',post('outing_end')[0]==409)
 check('invalid_mode_rejected',post('outing_start',mode='invalid')[0]==400)
 check('unified_start_confirmed',post('outing_start',mode='on_leash')[0]==200)
 d=wait(lambda d:d['state']['outing']['active']);o=d['state']['outing'];run=o['id'];a=d['state']['activity'];barkrun=d['state']['bark']['run_id']
 check('one_start_activates_all_modules',a['running'] and a['unified'] and d['state']['bark']['running'] and a['run_id']==run and a['dogs'][0]['pulse']['quality']=='valid')
 check('duplicate_start_rejected',post('outing_start')[0]==409)
 check('legacy_controls_cannot_reset_outing',all(post(action)[0]==409 for action in ['start','activity_start','leash_start','bark_start']))
 d=wait(lambda d:d['state']['outing']['elapsed_s']>=3);snapshots['early']=d
 starts=[e for e in d['events'] if e.get('outing_id')==run and e['type']=='bark_started']
 check('automatic_bella_and_brave_alerts',len(starts)==2 and [e['dog_name'] for e in starts]==['Bella','Brave'])
 check('close_barks_retain_40ms_order',starts[1]['onset_us']-starts[0]['onset_us']==40000)
 before=d['state']['activity'];check('switch_to_free_play',post('outing_mode',mode='free_play')[0]==200)
 d=wait(lambda d:d['state']['outing']['mode']=='free_play' and d['state']['outing']['elapsed_s']>=3.5);after=d['state']['activity']
 check('switch_preserves_id_totals_and_pulse',after['run_id']==run and all(n['distance_m']>=old['distance_m'] and n['pulse']['valid_samples']>=old['pulse']['valid_samples'] for n,old in zip(after['dogs'],before['dogs'])))
 check('switch_has_no_teleport_or_unknown_time',all(x['unknown_s']==0 and x['peak_mps']<=3.001 for x in after['dogs']))
 check('duplicate_mode_no_extra_segment',post('outing_mode',mode='free_play')[0]==200 and get()['state']['outing']['modes'].__len__()==2)
 d=wait(lambda d:d['state']['outing']['elapsed_s']>=11);snapshots['signal_gap']=d
 check('pulse_gap_independent_of_activity',d['state']['activity']['dogs'][0]['pulse']['quality']=='stale' and d['state']['activity']['running'])
 check('bark_monitoring_continues_beyond_old_7s_limit',d['state']['bark']['running'] and len([e for e in d['events'] if e.get('outing_id')==run and e['type']=='bark_started'])>5)
 check('switch_back_to_leash',post('outing_mode',mode='on_leash')[0]==200)
 d=wait(lambda d:d['state']['outing']['mode']=='on_leash');snapshots['gathering']=d
 check('return_transition_explicit',d['state']['outing']['gathering'] and all(x['unknown_s']==0 for x in d['state']['activity']['dogs']))
 d=wait(lambda d:d['state']['outing']['elapsed_s']>=13.1 and d['state']['bark']['dogs'][0]['active']);snapshots['before_end']=d
 check('operator_end_confirmed',post('outing_end')[0]==200)
 d=wait(lambda d:d['state']['outing']['done'] and any(r['report'].get('outing',{}).get('id')==run for r in d['activity_reports']));snapshots['manual_report']=d
 report=next(r for r in d['activity_reports'] if r['report'].get('outing',{}).get('id')==run);q=report['report'];o=q['outing'];a=q['activity']
 check('all_modules_stop_together',not d['state']['outing']['active'] and not d['state']['bark']['running'] and not d['state']['activity']['running'])
 check('one_complete_qnx_report',report['saved'] and q['source']=='QNX 8.0' and q['schema_version']==3 and o['events_complete'] and len([r for r in d['activity_reports'] if r['report'].get('outing',{}).get('id')==run])==1)
 check('report_matches_current_activity',a==d['state']['activity'])
 check('all_modes_retained_in_order',[m['mode'] for m in o['modes']]==['on_leash','free_play','on_leash'])
 check('mode_durations_cover_outing',abs(sum(m['to_s']-m['from_s'] for m in o['modes'])-o['elapsed_s'])<.00001)
 check('activity_time_covers_manual_end',all(abs(x['rest_s']+x['walk_s']+x['run_s']+x['unknown_s']-a['elapsed_s'])<.002 for x in a['dogs']))
 check('active_bark_not_falsely_stopped','collar-01' in o['active_barks_at_end'] and len([e for e in o['events'] if e['type']=='bark_started' and e['dog_id']=='collar-01'])>len([e for e in o['events'] if e['type']=='bark_ended' and e['dog_id']=='collar-01']))
 check('all_canonical_events_in_report',[e['event_id'] for e in o['events']]==[e['event_id'] for e in d['events'] if e.get('outing_id')==run])
 stored=[json.loads(l) for l in (ROOT/'logs/activity-reports.jsonl').read_text().splitlines()]
 check('report_persisted_unchanged',any(r['session']==d['session'] and r['report']==q for r in stored))
 check('second_end_rejected',post('outing_end')[0]==409)
 oldd=a['dogs'];time.sleep(.4);check('no_motion_after_end',get()['state']['activity']['dogs']==oldd)
 check('restart_new_outing',post('outing_start',mode='free_play')[0]==200)
 d=wait(lambda d:d['state']['outing']['id']!=run);second=d['state']['outing']['id'];a=d['state']['activity']
 check('fresh_counters_previous_report_retained',a['elapsed_s']<1 and all(x['pulse']['valid_samples']<=1 for x in a['dogs']) and any(r['report'].get('outing',{}).get('id')==run for r in d['activity_reports']))
 print('Checking the full 120-second automatic limit; monitoring remains active...',flush=True)
 d=wait(lambda d:d['state']['outing']['done'],seconds=130);snapshots['auto_end']=d
 q=next(r['report'] for r in d['activity_reports'] if r['report'].get('outing',{}).get('id')==second)
 check('automatic_limit_finishes_and_reports',q['outing']['end_reason']=='demo_time_limit' and q['outing']['elapsed_s']==120 and not d['state']['bark']['running'])
 check('long_outing_complete_no_overflow',q['outing']['events_complete'] and q['outing']['event_count']==len(q['outing']['events']))
 check('long_outing_distance_never_teleports',all(x['unknown_s']==0 and x['peak_mps']<=3.001 for x in q['activity']['dogs']))
 check('unified_range_departure_logged',any(e['type']=='dog_left_range' and e['dog_name']=='Brave' for e in q['outing']['events']))
 check('unified_range_return_logged',any(e['type']=='dog_returned' and e['dog_name']=='Brave' for e in q['outing']['events']))
 check('long_outing_barks_preserved',len([e for e in q['outing']['events'] if e['type']=='bark_started'])==75)
if __name__=='__main__':
 result='FAIL';error=None
 try:main();result='PASS'
 except Exception as e:error=repr(e);raise
 finally:
  f=ROOT/'logs'/('outing-integration-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'.json');f.write_text(json.dumps(dict(result=result,error=error,checks=checks,snapshots=snapshots),indent=2));print('Evidence:',f,flush=True)
