#!/usr/bin/env python3
"""Real QNX acceptance of synthetic satellite fallback; no external service."""
import json,time,urllib.request,urllib.error,datetime
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];BASE='http://127.0.0.1:8962';checks=[];snapshots={}
def get():
 with urllib.request.urlopen(BASE+'/api/state',timeout=6) as r:return json.load(r)
def post(action,**extra):
 r=urllib.request.Request(BASE+'/api/command',data=json.dumps(dict(action=action,**extra)).encode(),headers={'Content-Type':'application/json'})
 try:
  with urllib.request.urlopen(r,timeout=7) as q:return q.status,json.load(q)
 except urllib.error.HTTPError as e:return e.code,json.load(e)
def wait(pred,seconds=35):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  d=get()
  if pred(d):return d
  time.sleep(.1)
 raise AssertionError('Timed out waiting for QNX state')
def check(n,c):
 checks.append(dict(name=n,passed=bool(c)));print('PASS' if c else 'FAIL',n,flush=True);assert c,n

def main():
 d=wait(lambda d:d['connected'],180)
 check('real_qnx8',d['meta']['os']=='QNX' and d['meta']['release']=='8.0.0')
 suites=['tests','bark_tests','activity_tests','wellness_tests','outing_tests','home_tests','recall_tests']
 check('all_prior_151_guest_checks',sum(d[k]['passed'] for k in suites)==151 and all(d[k]['failed']==0 for k in suites))
 check('new_lost_guest_checks',d['lost_tests']['passed']>=30 and d['lost_tests']['failed']==0)
 check('idle_data_not_live',not d['state']['lost']['active'] and d['state']['lost']['quality'] in ('unknown','historical'))
 prior_reports=len([r for r in d['lost_reports'] if r['session']==d['session']])
 check('reject_invalid_dog',post('lost_start',dog=5,scenario='clear_sky')[0]==400)
 check('reject_invalid_scenario',post('lost_start',scenario='real_satellite')[0]==400)
 check('reject_invalid_type',post('lost_start',dog=True,scenario=[])[0]==400)
 check('clear_sky_start',post('lost_start',dog=0,scenario='clear_sky')[0]==200)
 d=wait(lambda d:d['state']['lost']['active']);run=d['state']['lost']['id'];session=d['session'];snapshots['start']=d
 check('goush_is_extra_fixture',d['state']['lost']['dog_name']=='Goush' and [x['name'] for x in d['state']['dogs']]==['Bella','Estella','Brave','Blessy'])
 check('other_modes_cannot_reset_search',all(post(a)[0]==409 for a in ['lost_start','home_start','outing_start','activity_start','bark_start','start']))
 d=wait(lambda d:d['state']['lost']['elapsed_s']>=4.3);l=d['state']['lost'];snapshots['cellular_loss']=d
 check('loss_preserves_last_position',l['cellular']=='unavailable' and l['fix']['packet']==2 and l['fix']['x']==24)
 d=wait(lambda d:d['state']['lost']['elapsed_s']>=8);l=d['state']['lost'];snapshots['waiting']=d
 check('request_is_not_delivery',l['satellite']=='awaiting_delivery' and l['fix']['source']=='cellular')
 check('age_not_reset_by_send',l['quality']=='last_known' and l['fix']['age_s']>=6)
 d=wait(lambda d:d['state']['lost']['elapsed_s']>=12.2);l=d['state']['lost'];snapshots['satellite_received']=d
 check('actual_qnx_satellite_fixture',l['satellite']=='delivered' and l['fix']['source']=='satellite' and l['fix']['sampled_s']==6)
 check('old_measurement_is_not_live',l['quality']=='last_known' and l['fix']['delivery_delay_s']>=6)
 d=wait(lambda d:d['state']['lost']['elapsed_s']>=18.2);l=d['state']['lost'];snapshots['fresh_satellite']=d
 check('newer_satellite_fix_is_recent',l['fix']['packet']==4 and l['quality']=='recent_report' and l['fix']['x']==66)
 d=wait(lambda d:d['state']['lost']['elapsed_s']>=20.2);l=d['state']['lost'];snapshots['older_rejected']=d
 check('late_packet_cannot_move_map_back',l['fix']['packet']==4 and l['fix']['x']==66 and l['rejected']==1 and any(e['type']=='older_fix_rejected' for e in l['events']))
 d=wait(lambda d:d['state']['lost']['elapsed_s']>=22.2);l=d['state']['lost']
 check('cellular_return_is_not_dog_recovery',l['cellular']=='available' and l['fix']['source']=='cellular' and not l['recovered_dog'])
 d=wait(lambda d:d['state']['lost']['done'] and any(r['report']['lost']['id']==run and r['session']==session for r in d['lost_reports']));snapshots['completed']=d
 r=next(r for r in d['lost_reports'] if r['report']['lost']['id']==run and r['session']==session);l=r['report']['lost']
 check('full_report_saved',r['saved'] and r['report']['source']=='QNX 8.0' and l['events_complete'] and l['end_reason']=='demo_completed')
 check('end_is_historical_not_found',l['quality']=='historical' and not l['recovered_dog'] and not l['active'])
 rows=[json.loads(x) for x in (ROOT/'logs/lost-reports.jsonl').read_text().splitlines()]
 check('persisted_report_exact',any(x['report']==r['report'] and x['session']==session for x in rows))
 check('second_stop_rejected',post('lost_end')[0]==409)
 check('blocked_case_start',post('lost_start',dog=1,scenario='blocked_sky')[0]==200)
 wait(lambda d:d['state']['lost']['active'] and d['state']['lost']['scenario']=='blocked_sky')
 d=wait(lambda d:d['state']['lost']['elapsed_s']>=12.2);l=d['state']['lost'];snapshots['blocked']=d
 check('blocked_does_not_invent_location',l['dog_name']=='Bella' and l['satellite']=='failed' and l['fix']['packet']==2 and l['accepted']==2 and l['quality']=='last_known')
 check('operator_end_blocked',post('lost_end')[0]==200)
 d=wait(lambda d:d['state']['lost']['done']);check('blocked_report_retained',any(r['report']['lost']['scenario']=='blocked_sky' and r['saved'] for r in d['lost_reports']))
 check('delayed_case_start',post('lost_start',dog=3,scenario='delayed_report')[0]==200)
 wait(lambda d:d['state']['lost']['active'] and d['state']['lost']['scenario']=='delayed_report')
 d=wait(lambda d:d['state']['lost']['elapsed_s']>=12.2);l=d['state']['lost'];check('delayed_still_waits',l['satellite']=='awaiting_delivery' and l['fix']['packet']==2)
 d=wait(lambda d:d['state']['lost']['elapsed_s']>=16.2);l=d['state']['lost'];snapshots['delayed']=d
 check('delayed_brave_timing_honest',l['dog_name']=='Brave' and l['fix']['sampled_s']==6 and l['fix']['delivery_delay_s']>=10 and l['quality']=='last_known')
 check('end_delayed',post('lost_end')[0]==200);d=wait(lambda d:d['state']['lost']['done']);old=d['state']['lost'];time.sleep(.5)
 check('stop_freezes_test',get()['state']['lost']==old)
 check('home_still_starts',post('home_start')[0]==200);d=wait(lambda d:d['state']['home']['active'])
 check('home_blocks_search',post('lost_start')[0]==409);check('home_stops',post('home_end')[0]==200)
 check('outing_still_starts',post('outing_start',mode='free_play')[0]==200);d=wait(lambda d:d['state']['outing']['active'])
 check('outing_blocks_search',post('lost_start')[0]==409)
 d=wait(lambda d:d['state']['outing']['elapsed_s']>=3)
 check('recall_still_works',post('recall',dog=0,respond=True)[0]==200)
 d=wait(lambda d:d['state']['outing']['training'] and d['state']['outing']['training'][0]['status']=='arrived');snapshots['recall_regression']=d
 check('outing_can_end',post('outing_end')[0]==200)
 d=wait(lambda d:not d['state']['outing']['active']);check('search_reports_survive_other_modes',len([r for r in d['lost_reports'] if r['session']==session])==prior_reports+3)
if __name__=='__main__':
 result='FAIL';error=None
 try:main();result='PASS'
 except Exception as e:error=repr(e);raise
 finally:
  f=ROOT/'logs'/('lost-integration-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'.json');f.write_text(json.dumps(dict(result=result,error=error,checks=checks,snapshots=snapshots),indent=2));print('Evidence:',f,flush=True)
