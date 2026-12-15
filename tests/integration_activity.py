#!/usr/bin/env python3
"""Live QNX acceptance: activity alongside bark and Free Play, report persistence and replay."""
import json,time,urllib.request,urllib.error,datetime,math
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];BASE='http://127.0.0.1:8962';checks=[];snapshots={}
def get():
 with urllib.request.urlopen(BASE+'/api/state',timeout=5) as r:return json.load(r)
def post(action):
 req=urllib.request.Request(BASE+'/api/command',data=json.dumps(dict(action=action)).encode(),headers={'Content-Type':'application/json'})
 try:
  with urllib.request.urlopen(req,timeout=6) as r:return r.status,json.load(r)
 except urllib.error.HTTPError as e:return e.code,json.load(e)
def wait(predicate,seconds=35):
 deadline=time.monotonic()+seconds
 while time.monotonic()<deadline:
  d=get()
  if predicate(d):return d
  time.sleep(.1)
 raise AssertionError('QNX state timeout')
def check(name,value):
 checks.append(dict(name=name,passed=bool(value)));print('PASS' if value else 'FAIL',name,flush=True);assert value,name

def main():
 d=wait(lambda x:x['connected']);check('qnx8_and_all_62_unit_checks',d['meta']['os']=='QNX' and d['meta']['release']=='8.0.0' and sum(d[k]['passed'] for k in ['tests','bark_tests','activity_tests'])==62 and all(d[k]['failed']==0 for k in ['tests','bark_tests','activity_tests']))
 check('start_activity_confirmed',post('activity_start')[0]==200)
 d=wait(lambda x:x['state']['activity']['running']);run=d['state']['activity']['run_id'];check('duplicate_activity_start_rejected',post('activity_start')[0]==409)
 check('free_play_can_run_alongside_activity',post('start')[0]==200)
 check('bark_can_run_alongside_activity',post('bark_start')[0]==200)
 d=wait(lambda x:x['state']['activity']['elapsed_s']>=2);snapshots['early']=d;a=d['state']['activity']
 check('activity_id_not_reset_by_other_modules',a['run_id']==run)
 check('four_independent_named_collars',[x['name'] for x in a['dogs']]==['Bella','Estella','Brave','Blessy'] and len({x['id'] for x in a['dogs']})==4)
 check('live_before_completion',not a['done'] and any(x['distance_m']>0 for x in a['dogs']))
 check('early_rest_and_movement_are_distinct',a['dogs'][1]['rest_s']>0 and a['dogs'][1]['distance_m']==0 and a['dogs'][0]['walk_s']>0)
 d=wait(lambda x:x['state']['activity']['elapsed_s']>=10);snapshots['middle']=d;a=d['state']['activity']
 check('bella_resting_while_brave_running',a['dogs'][0]['status']=='resting' and a['dogs'][2]['status']=='running')
 check('every_interval_accounted_for',all(abs(x['rest_s']+x['walk_s']+x['run_s']+x['unknown_s']-a['elapsed_s'])<.001 for x in a['dogs']))
 d=wait(lambda x:x['state']['activity']['done'] and any(r['report']['activity']['run_id']==run for r in x['activity_reports']));snapshots['final']=d;a=d['state']['activity']
 check('exact_24_second_outing',a['elapsed_s']==24 and not a['running'])
 expected=[(12,6,6,24),(12,12,0,12),(4,4,16,52),(12,6,6,24)]
 for dog,exp in zip(a['dogs'],expected):
  rest,walk,running,distance=exp
  check(dog['name']+'_time_partition',dog['rest_s']==rest and dog['walk_s']==walk and dog['run_s']==running and dog['active_s']==walk+running and dog['unknown_s']==0)
  check(dog['name']+'_measured_path',abs(dog['distance_m']-distance)<.02)
 check('same_outing_different_active_times',a['dogs'][2]['active_s']==20 and a['dogs'][1]['active_s']==12)
 check('owner_distance_not_travelled_distance',abs(a['dogs'][2]['owner_distance_m']-8)<.001 and a['dogs'][2]['distance_m']>51)
 check('no_steps_calories_or_health_fabricated',all(not any(k in x for k in ['steps','calories','fear','heart_rate']) for x in a['dogs']))
 reports=[r for r in d['activity_reports'] if r['report']['activity']['run_id']==run]
 check('one_qnx_report_per_run',len(reports)==1 and reports[0]['report']['source']=='QNX 8.0' and reports[0]['report']['simulation'])
 check('saved_report_matches_live_qnx_totals',reports[0]['saved'] and reports[0]['report']['activity']==a)
 stored=[json.loads(l) for l in (ROOT/'logs/activity-reports.jsonl').read_text().splitlines()]
 check('report_recoverable_from_mac_file',any(r['session']==d['session'] and r['report']==reports[0]['report'] for r in stored))
 b=d['state']['bark'];events=[e for e in d['events'] if e.get('module')=='bark' and e['run_id']==b['run_id']]
 check('bark_completed_during_activity',b['done'] and len([e for e in events if e['type']=='bark_started'])==5)
 check('free_play_completed_during_activity',d['state']['done'] and all(not x['outside'] for x in d['state']['dogs']))
 first_report=reports[0]
 check('replay_start_confirmed',post('activity_start')[0]==200)
 d=wait(lambda x:x['state']['activity']['run_id']==run+1 and x['state']['activity']['elapsed_s']>=.5);a=d['state']['activity']
 check('replay_counters_reset',a['elapsed_s']<3 and all(x['distance_m']<3 for x in a['dogs']))
 check('previous_report_retained',first_report in d['activity_reports'])
 d=wait(lambda x:x['state']['activity']['done'] and len(x['activity_reports'])>=2);snapshots['replay_final']=d
 second=next(r for r in d['activity_reports'] if r['report']['activity']['run_id']==run+1)
 check('repeat_run_is_deterministic',second['report']['activity']['dogs']==first_report['report']['activity']['dogs'])
 check('separate_saved_report_for_each_session',second['saved'] and second['report']['activity']['run_id']!=run)
if __name__=='__main__':
 result='FAIL';error=None
 try:main();result='PASS'
 except Exception as e:error=repr(e);raise
 finally:
  path=ROOT/'logs'/('activity-integration-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'.json');path.write_text(json.dumps(dict(result=result,error=error,checks=checks,snapshots=snapshots),indent=2));print('Evidence:',path,flush=True)
