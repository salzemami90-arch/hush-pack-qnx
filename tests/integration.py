#!/usr/bin/env python3
"""Live end-to-end acceptance against the independent Hush Pack QNX guest."""
import json,time,urllib.request,urllib.error,datetime,math
from pathlib import Path
BASE='http://127.0.0.1:8962';checks=[]
def get():
    with urllib.request.urlopen(BASE+'/api/state',timeout=4) as r:return json.load(r)
def post():
    req=urllib.request.Request(BASE+'/api/command',data=b'{"action":"start"}',headers={'Content-Type':'application/json'},method='POST')
    with urllib.request.urlopen(req,timeout=6) as r:return r.status,json.load(r)
def wait(predicate,seconds=35):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        d=get()
        if predicate(d):return d
        time.sleep(.15)
    raise AssertionError('Timed out waiting for QNX state')
def check(name,condition):
    assert condition,name
    checks.append(name);print('PASS',name,flush=True)
def main():
    data=wait(lambda d:d['connected'])
    check('real_qnx_8_runtime',data['meta']['os']=='QNX' and data['meta']['release'].startswith('8.0'))
    check('13_monitor_tests_passed_inside_qnx',data['tests']=={'kind':'test_summary','passed':13,'failed':0})
    check('four_requested_names',[d['name'] for d in data['state']['dogs']]==['Bella','Estella','Brave','Blessy'])
    check('four_unique_collars',len(set(d['id'] for d in data['state']['dogs']))==4)
    check('all_start_in_range',all(not d['outside'] for d in data['state']['dogs']))
    check('start_confirmed_by_qnx',post()[0]==200)
    data=wait(lambda d:d['state']['running']);run=data['state']['run_id']
    left=wait(lambda d:any(c['outside'] for c in d['state']['dogs']))
    check('only_brave_leaves',[d['name'] for d in left['state']['dogs'] if d['outside']]==['Brave'])
    check('distance_computed_from_coordinates',all(abs(math.hypot(d['x'],d['y'])-d['distance'])<.03 for d in left['state']['dogs']))
    event=next(e for e in left['events'] if e['run_id']==run and e['type']=='dog_left_range')
    check('alert_identifies_collar_and_distance',event['dog_id']=='collar-03' and event['dog_name']=='Brave' and event['distance']>20)
    peak=wait(lambda d:d['state']['dogs'][2]['distance']>=31.99)
    check('peak_distance_recorded_by_qnx',abs(peak['state']['dogs'][2]['peak']-32)<.03)
    # The serial event can arrive just before the following full-state line.
    back=wait(lambda d:any(e['type']=='dog_returned' and e['run_id']==run for e in d['events']) and not d['state']['dogs'][2]['outside'])
    check('return_restores_in_range',not back['state']['dogs'][2]['outside'] and back['state']['dogs'][2]['distance']<=20)
    final=wait(lambda d:d['state']['done'])
    events=[e for e in final['events'] if not e.get('module') and e['run_id']==run]
    check('complete_event_history_preserved',[e['type'] for e in events]==['session_started','dog_left_range','dog_returned','session_completed'])
    check('return_keeps_peak_distance',events[2]['peak']==32)
    check('all_four_finish_in_range',all(not d['outside'] for d in final['state']['dogs']))
    path=Path(__file__).resolve().parents[1]/'logs'/('integration-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'.json')
    path.write_text(json.dumps(dict(result='PASS',checks=checks,qnx_snapshot=final),indent=2))
    print('Evidence:',path,flush=True)
if __name__=='__main__':main()
