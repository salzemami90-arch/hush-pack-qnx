#!/usr/bin/env python3
import json,time,urllib.request,urllib.error,datetime
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];BASE='http://127.0.0.1:8962';checks=[];snapshots={}
def get(path='/api/state'):
 with urllib.request.urlopen(BASE+path,timeout=8) as r:return json.load(r)
def post(action,**extra):
 request=urllib.request.Request(BASE+'/api/command',data=json.dumps(dict(action=action,**extra)).encode(),headers={'Content-Type':'application/json'})
 try:
  with urllib.request.urlopen(request,timeout=8) as r:return r.status,json.load(r)
 except urllib.error.HTTPError as e:return e.code,json.load(e)
def wait(pred,seconds=40):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  d=get()
  if pred(d):return d
  time.sleep(.1)
 raise AssertionError('State timeout')
def check(n,c):
 checks.append(dict(name=n,passed=bool(c)));print('PASS' if c else 'FAIL',n,flush=True);assert c,n

def main():
 d=wait(lambda d:d['connected'],180);suites=['tests','bark_tests','activity_tests','wellness_tests','outing_tests','home_tests','recall_tests']
 check('actual_qnx_151_checks',d['meta']['os']=='QNX' and d['meta']['release']=='8.0.0' and sum(d[k]['passed'] for k in suites)==151 and all(d[k]['failed']==0 for k in suites))
 check('accelerated_eight_hours_explicit',d['home_tests']['accelerated_simulated_hours']==8)
 check('home_start',post('home_start')[0]==200);d=wait(lambda d:d['state']['home']['active']);hid=d['state']['home']['id'];session=d['session'];snapshots['start']=d
 check('home_blocks_conflicting_sessions',all(post(a)[0]==409 for a in ['home_start','outing_start','activity_start','bark_start','start']))
 check('recall_not_available_at_home',post('recall',dog=0,respond=True)[0]==409)
 d=wait(lambda d:d['state']['home']['elapsed_s']>=12);snapshots['pulse_gap']=d
 check('home_stale_pulse_independent',d['state']['home']['dogs'][0]['pulse_quality']=='stale' and d['state']['home']['dogs'][1]['pulse_quality']=='valid')
 d=wait(lambda d:d['state']['home']['elapsed_s']>=27);snapshots['active']=d;h=d['state']['home']
 check('four_distinct_dogs',len({x['id'] for x in h['dogs']})==4)
 check('selected_period_has_bark_timing',h['summary']['bark_events'][0]['dog_name']=='Bella' and h['summary']['bark_events'][1]['dog_name']=='Brave' and not h['summary']['bark_events_truncated'])
 check('group_activity_not_inferred_play',h['summary']['group_active_s']>10)
 starts=[e for e in d['events'] if e.get('home_id')==hid and e['type']=='bark_started'];check('home_bella_then_brave_40ms',len(starts)==4 and starts[0]['dog_name']=='Bella' and starts[1]['dog_name']=='Brave' and starts[1]['onset_us']-starts[0]['onset_us']==40000)
 check('query_period_does_not_stop_home',post('home_range',from_s=0,to_s=10)[0]==200)
 d=wait(lambda d:d['state']['home']['summary']['to_s']==10);s=d['state']['home']['summary'];check('quiet_period_has_no_sleep_claim',all(x['quiet_s']==10 and x['bark_starts']==0 and 'sleep_s' not in x for x in s['dogs']))
 check('pulse_boundary_not_duplicated',s['dogs'][0]['pulse_valid']==9 and s['dogs'][0]['pulse_missing']==1)
 check('invalid_period_rejected',post('home_range',from_s=11,to_s=20)[0]==400)
 before=get('/api/home-reports')['reports'];check('save_period_while_monitoring',post('home_save')[0]==200)
 d=wait(lambda d:d['home_report_count']>len(before));reports=get('/api/home-reports')['reports'];report=reports[-1];check('saved_qnx_period_is_exact',report['saved'] and report['report']['source']=='QNX 8.0' and report['report']['monitoring_continues'] and report['report']['summary']==s)
 check('monitoring_continues_after_save',d['state']['home']['active'])
 check('last_minute_selection',post('home_window',seconds=60)[0]==200)
 print('Checking continuous Home beyond the outdoor 120-second limit...',flush=True)
 d=wait(lambda d:d['state']['home']['elapsed_s']>=125,110);snapshots['long_home']=d
 check('home_continues_past_two_minutes',d['state']['home']['active'] and d['connected'])
 check('rolling_period_is_bounded',d['state']['home']['summary']['from_s']>=60 and d['state']['home']['summary']['to_s']-d['state']['home']['summary']['from_s']<70)
 check('whole_retained_period',post('home_window',seconds=86400)[0]==200);d=wait(lambda d:d['state']['home']['summary']['from_s']==0);h=d['state']['home'];check('full_observation_time_covered',all(abs(x['observed_s']-int(h['elapsed_s']*10)/10)<.101 for x in h['summary']['dogs']))
 stored=[json.loads(l) for l in (ROOT/'logs/home-buckets.jsonl').read_text().splitlines()];buckets=[r['report']['summary'] for r in stored if r['session']==session and r['report']['home_id']==hid];check('completed_buckets_preserved',len(buckets)>=12 and sum(x['dogs'][0]['observed_s'] for x in buckets)==120)
 check('archived_pulse_samples_not_double_counted',sum(x['dogs'][0]['pulse_valid'] for x in buckets)==110)
 check('home_stop',post('home_end')[0]==200);d=wait(lambda d:not d['state']['home']['active']);snapshots['home_stopped']=d
 check('home_report_saved_on_stop',get('/api/home-reports')['reports'][-1]['saved'] and not get('/api/home-reports')['reports'][-1]['report']['monitoring_continues'])
 check('stop_again_rejected',post('home_end')[0]==409)
 frozen=d['state']['home']['summary'];time.sleep(.3);check('stopped_home_is_frozen',get()['state']['home']['summary']==frozen)
 check('outing_after_home',post('outing_start',mode='free_play')[0]==200)
 check('near_dog_recall_rejected',post('recall',dog=0,respond=True)[0]==409)
 d=wait(lambda d:d['state']['outing']['elapsed_s']>=3);oid=d['state']['outing']['id']
 check('invalid_dog_rejected',post('recall',dog=7,respond=True)[0]==400)
 check('bella_cue',post('recall',dog=0,respond=True)[0]==200)
 check('duplicate_cue_rejected',post('recall',dog=0,respond=True)[0]==409)
 check('brave_no_response_fixture',post('recall',dog=2,respond=False)[0]==200)
 d=wait(lambda d:len(d['state']['outing']['training'])>=2 and d['state']['outing']['training'][0]['status']=='arrived');snapshots['arrived']=d;a=d['state']['outing']['training'][0]
 check('return_start_and_arrival_separate',0<a['response_delay_s']<a['arrival_delay_s'] and a['initial_m']>2)
 d=wait(lambda d:d['state']['outing']['training'][1]['status']=='no_response');snapshots['timeout']=d;a=d['state']['outing']['training'][1]
 check('no_response_has_no_invented_times',a['response_delay_s'] is None and a['arrival_delay_s'] is None)
 check('estella_cue',post('recall',dog=1,respond=True)[0]==200)
 check('switch_leash_cancels_attempt',post('outing_mode',mode='on_leash')[0]==200)
 d=wait(lambda d:d['state']['outing']['training'][-1]['status']=='cancelled');check('cancellation_is_not_arrival',d['state']['outing']['training'][-1]['arrival_delay_s'] is None)
 check('recall_requires_free_play',post('recall',dog=3,respond=True)[0]==409)
 check('end_training_outing',post('outing_end')[0]==200)
 d=wait(lambda d:any(r['report'].get('outing',{}).get('id')==oid for r in d['activity_reports']));snapshots['report']=d;r=next(r for r in d['activity_reports'] if r['report'].get('outing',{}).get('id')==oid)
 check('attempts_persist_in_qnx_outing_report',r['saved'] and [a['status'] for a in r['report']['outing']['training']]==['arrived','no_response','cancelled'])
 check('training_does_not_break_activity',all(x['unknown_s']==0 for x in r['report']['activity']['dogs']))
 check('home_reports_still_available',len(get('/api/home-reports')['reports'])>=2)
if __name__=='__main__':
 result='FAIL';error=None
 try:main();result='PASS'
 except Exception as e:error=repr(e);raise
 finally:
  f=ROOT/'logs'/('home-training-integration-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'.json');f.write_text(json.dumps(dict(result=result,error=error,checks=checks,snapshots=snapshots),indent=2));print('Evidence:',f,flush=True)
