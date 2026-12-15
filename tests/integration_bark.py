#!/usr/bin/env python3
"""Real QNX + serial + SSE acceptance. Does not pretend to measure browser rendering."""
import json,time,threading,urllib.request,urllib.error,datetime
from pathlib import Path
BASE='http://127.0.0.1:8962';checks=[];arrivals=[];ready=threading.Event();stop=threading.Event();errors=[]
def get():
 with urllib.request.urlopen(BASE+'/api/state',timeout=5) as r:return json.load(r)
def post(data,path='/api/command'):
 req=urllib.request.Request(BASE+path,data=json.dumps(data).encode(),headers={'Content-Type':'application/json'},method='POST')
 try:
  with urllib.request.urlopen(req,timeout=6) as r:return r.status,json.load(r)
 except urllib.error.HTTPError as e:return e.code,json.load(e)
def check(name,value):
 assert value,name
 checks.append(name);print('PASS',name,flush=True)
def wait(predicate,seconds=20):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  d=get()
  if predicate(d):return d
  time.sleep(.05)
 raise AssertionError('Timed out waiting for QNX')
def stream():
 try:
  with urllib.request.urlopen(BASE+'/api/bark-stream',timeout=15) as r:
   kind=''
   for raw in r:
    if stop.is_set():break
    line=raw.decode().strip()
    if line.startswith('event:'):kind=line[6:].strip()
    elif line.startswith('data:'):
     obj=json.loads(line[5:])
     if kind=='ready':ready.set()
     elif kind=='bark':arrivals.append(dict(record=obj,sse_received_host_us=time.monotonic_ns()//1000))
 except Exception as e:errors.append(str(e));ready.set()
def main():
 d=wait(lambda x:x['connected'] and x['clock'])
 check('qnx_8_real_guest',d['meta']['os']=='QNX' and d['meta']['release']=='8.0.0')
 check('22_bark_tests_inside_qnx',d['bark_tests']['passed']==22 and d['bark_tests']['failed']==0)
 thread=threading.Thread(target=stream,daemon=True);thread.start();check('live_stream_connected',ready.wait(5) and not errors)
 check('bark_start_confirmed_by_qnx',post({'action':'bark_start'})[0]==200)
 run=wait(lambda x:x['state']['bark']['running'])['state']['bark']['run_id']
 check('duplicate_start_rejected',post({'action':'bark_start'})[0]==409)
 check('external_clock_command_rejected',post({'action':'clock'})[0]==400)
 check('wrong_session_receipt_rejected',post({'session':'wrong'},'/api/receipt')[0]==409)
 first=wait(lambda x:any(e.get('module')=='bark' and e['run_id']==run for e in x['events']))
 check('alert_before_session_finished',first['state']['bark']['running'])
 final=wait(lambda x:x['state']['bark']['done'])
 time.sleep(.2);stop.set();thread.join(2)
 events=[e for e in final['events'] if e.get('module')=='bark' and e['run_id']==run]
 starts=[e for e in events if e['type']=='bark_started'];ends=[e for e in events if e['type']=='bark_ended']
 check('five_independent_onset_alerts',len(starts)==5 and [e['dog_name'] for e in starts]==['Bella','Brave','Estella','Blessy','Bella'])
 check('five_stop_events',len(ends)==5)
 check('bella_then_brave_40ms',starts[1]['onset_us']-starts[0]['onset_us']==40000)
 check('same_sample_order_is_unresolved',starts[2]['onset_us']==starts[3]['onset_us'])
 check('explicit_20ms_onset_uncertainty',all(e['onset_uncertainty_us']==20000 for e in starts))
 check('detection_timestamp_not_before_confirmation',all(e['detected_us']-e['onset_us']>=20000 for e in starts))
 bella_end=next(e for e in ends if e['episode_id']==starts[0]['episode_id'])
 check('short_pause_merges_same_episode',bella_end['duration_us']==1200000 and bella_end['voiced_us']==1120000)
 check('later_bella_bark_is_new_episode',starts[-1]['episode_id']!=starts[0]['episode_id'] and starts[-1]['onset_us']-starts[0]['onset_us']==3000000)
 check('stop_confirmation_separate_from_stop_time',all(e['detected_us']-e['end_us']>=300000 for e in ends))
 check('start_stop_pair_ids_match',set(e['episode_id'] for e in starts)==set(e['episode_id'] for e in ends))
 check('all_collars_quiet_at_end',all(not x['active'] for x in final['state']['bark']['dogs']))
 actual=[x for x in arrivals if x['record']['run_id']==run]
 check('all_events_delivered_over_sse',len(actual)==10 and not errors)
 check('sse_has_no_duplicate_event_ids',len({x['record']['event_id'] for x in actual})==10)
 check('all_initial_deliveries_live',all(not x['record']['replayed'] for x in actual))
 check('every_event_has_clock_estimate',all(x['record']['clock_estimate'] is not None for x in actual))
 # Explicit resume of the stream: old records must be marked recovered, never new.
 cursor=events[-3]['event_id']; recovered=[]
 req=urllib.request.Request(BASE+'/api/bark-stream',headers={'Last-Event-ID':final['session']+':'+str(cursor)})
 with urllib.request.urlopen(req,timeout=5) as response:
  kind=''
  for raw in response:
   line=raw.decode().strip()
   if line.startswith('event:'):kind=line[6:].strip()
   elif line.startswith('data:') and kind=='bark':
    recovered.append(json.loads(line[5:]))
    if len(recovered)==2:break
 check('reconnection_recovers_only_unseen_events',[x['event_id'] for x in recovered]==[e['event_id'] for e in events[-2:]])
 check('recovered_alerts_labeled_replayed',all(x['replayed'] for x in recovered))
 evidence=dict(result='PASS',checks=checks,qnx_snapshot=final,sse_arrivals=actual,recovered=recovered,
  scope='Serial/SSE transport only. Browser render measurements come from a separate real UI session.',
  sse_host_transport_ms=[(x['sse_received_host_us']-x['record']['host_received_us'])/1000 for x in actual])
 path=Path(__file__).resolve().parents[1]/'logs'/('bark-integration-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'.json')
 path.write_text(json.dumps(evidence,indent=2));print('Evidence:',path,flush=True)
if __name__=='__main__':main()
