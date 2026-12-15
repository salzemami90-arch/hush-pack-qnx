#!/usr/bin/env python3
"""Live QNX acceptance of on-leash activity and pulse validity/recovery."""
import json,time,urllib.request,urllib.error,datetime
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];BASE='http://127.0.0.1:8962';checks=[];snapshots={}
def get():
 with urllib.request.urlopen(BASE+'/api/state',timeout=5) as r:return json.load(r)
def post(action):
 req=urllib.request.Request(BASE+'/api/command',data=json.dumps({'action':action}).encode(),headers={'Content-Type':'application/json'})
 try:
  with urllib.request.urlopen(req,timeout=6) as r:return r.status,json.load(r)
 except urllib.error.HTTPError as e:return e.code,json.load(e)
def wait(pred,seconds=35):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  d=get()
  if pred(d):return d
  time.sleep(.08)
 raise AssertionError('Timeout waiting for QNX state')
def check(n,c):
 checks.append({'name':n,'passed':bool(c)});print('PASS' if c else 'FAIL',n,flush=True);assert c,n

def main():
 d=wait(lambda d:d['connected']);check('actual_qnx_8',d['meta']['os']=='QNX' and d['meta']['release']=='8.0.0')
 check('all_four_guest_test_suites_pass',all(d[k]['failed']==0 for k in ['tests','bark_tests','activity_tests','wellness_tests']) and d['wellness_tests']['passed']==21)
 previous_run=d['state']['activity']['run_id']
 check('on_leash_start',post('leash_start')[0]==200)
 d=wait(lambda d:d['state']['activity']['run_id']>previous_run and d['state']['activity']['elapsed_s']>=1);a=d['state']['activity'];run=a['run_id'];snapshots['walking']=d
 check('qnx_reports_on_leash_mode',a['mode']=='on_leash' and a['owner']['y']>=1)
 check('mid_session_mode_change_rejected',post('activity_start')[0]==409)
 check('duplicate_leash_start_rejected',post('leash_start')[0]==409)
 check('all_four_have_independent_pulse',len({x['pulse']['bpm'] for x in a['dogs']})==4 and all(x['pulse']['quality']=='valid' for x in a['dogs']))
 check('all_four_walk_near_moving_owner',all(x['owner_distance_m']<1.5 and x['distance_m']>0 and x['status']=='walking' for x in a['dogs']))
 check('bark_still_operates_alongside_leash',post('bark_start')[0]==200)
 d=wait(lambda d:d['state']['activity']['elapsed_s']>=11);snapshots['stale']=d;a=d['state']['activity']
 check('missing_pulse_hidden_as_stale',a['dogs'][0]['pulse']['quality']=='stale' and a['dogs'][0]['pulse']['bpm'] is None)
 check('other_collars_still_live',all(x['pulse']['quality']=='valid' and x['pulse']['bpm'] is not None for x in a['dogs'][1:]))
 check('activity_continues_during_pulse_gap',a['dogs'][0]['distance_m']>=11 and a['dogs'][0]['unknown_s']==0)
 d=wait(lambda d:d['state']['activity']['elapsed_s']>=14);snapshots['recovered']=d
 check('pulse_recovers',d['state']['activity']['dogs'][0]['pulse']['quality']=='valid')
 d=wait(lambda d:d['state']['activity']['elapsed_s']>=17);snapshots['poor_signal']=d;h=d['state']['activity']['dogs'][3]['pulse']
 check('poor_signal_hides_number',h['quality']=='poor_signal' and h['bpm'] is None and h['rejected_samples']==2)
 d=wait(lambda d:d['state']['activity']['done'] and any(r['report']['activity']['run_id']==run for r in d['activity_reports']));snapshots['completed']=d;a=d['state']['activity']
 check('all_four_walk_24_metres',all(abs(x['distance_m']-24)<.001 and x['walk_s']==24 and x['rest_s']==0 for x in a['dogs']))
 check('separation_not_travelled_distance',all(x['owner_distance_m']<1.5 and x['distance_m']==24 for x in a['dogs']))
 check('pulse_missing_samples_excluded',a['dogs'][0]['pulse']['valid_samples']==20)
 check('poor_quality_samples_excluded',a['dogs'][3]['pulse']['valid_samples']==22 and a['dogs'][3]['pulse']['rejected_samples']==3)
 check('valid_signal_recovers_for_all',all(x['pulse']['quality']=='valid' for x in a['dogs']))
 report=next(r for r in d['activity_reports'] if r['report']['activity']['run_id']==run)
 check('versioned_qnx_report_matches_state',report['saved'] and report['report']['schema_version']==2 and report['report']['activity']==a)
 stored=[json.loads(l) for l in (ROOT/'logs/activity-reports.jsonl').read_text().splitlines()]
 check('persisted_mode_and_pulse',any(r['session']==d['session'] and r['report']==report['report'] for r in stored))
 check('no_fear_or_health_diagnosis',all(not any(k in x for k in ['fear','stress','diagnosis','calories']) for x in a['dogs']))
 check('bark_completed_while_on_leash',d['state']['bark']['done'])
 check('free_play_next_session_allowed',post('activity_start')[0]==200)
 d=wait(lambda d:d['state']['activity']['run_id']==run+1 and d['state']['activity']['elapsed_s']>=1);a=d['state']['activity']
 check('new_mode_resets_owner_and_metrics',a['mode']=='free_play' and a['owner']=={'x':0,'y':0} and a['dogs'][2]['distance_m']<3)
 check('pulse_counters_reset',a['dogs'][0]['pulse']['valid_samples']<4)
 wait(lambda d:d['state']['activity']['done'])
if __name__=='__main__':
 result='FAIL';error=None
 try:main();result='PASS'
 except Exception as e:error=repr(e);raise
 finally:
  path=ROOT/'logs'/('wellness-integration-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'.json');path.write_text(json.dumps(dict(result=result,error=error,checks=checks,snapshots=snapshots),indent=2));print('Evidence:',path,flush=True)
