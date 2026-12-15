"""Confirm a late collar cannot advance the UI clock or leak its future order."""
from integration_bark import post
from integration_order import state
import datetime, json, time
from pathlib import Path
report={'checks':[],'runs':[],'result':'FAIL'}
def check(name,value):
    report['checks'].append(dict(name=name,passed=bool(value)))
    if not value:raise AssertionError(name)
    print('PASS', name,flush=True)
def test():
    p=state()
    report.update(session=p['session'],target=p['meta'])
    check('Real QNX 8 guest',p['connected'] and p['meta']['os']=='QNX' and p['meta']['release']=='8.0.0')
    for mode in (4,5,4):
        previous=state()['bark']['run_id']
        check('Accepted delayed fixture',post(dict(action='bark_start',fixture=mode))[0]==200)
        proof={}
        report['runs'].append(proof)
        deadline=time.monotonic()+13
        while time.monotonic()<deadline:
            d=state()
            b=d['bark']
            if b['run_id']<=previous:
                time.sleep(.06)
                continue
            starts=[e for e in d['events'] if e['type']=='bark_started']
            if b['elapsed_ms']<900 and not starts:proof['initial']=d
            if 1400<b['elapsed_ms']<3100 and len(starts)==1:proof['provisional']=d
            if b['done']:break
            time.sleep(.08)
        proof['final']=d
        check('Run isolated from prior results','initial' in proof and not proof['initial']['bark']['first_report_id'] and not proof['initial']['bark']['corrected'])
        check('First alert available before second arrival','provisional' in proof)
        early=proof['provisional']
        check('No early Bella data',set(e['dog_name'] for e in early['events'])=={'Brave'} and not early['bark']['first_id'] and early['bark']['order']=='pending')
        check('Two reports and both stops retained',b['done'] and len(starts)==2 and len(d['events'])==4 and len({v['event_id'] for v in d['events']})==4)
        brave,bella=starts
        check('Arrival order Brave then Bella',[v['dog_name'] for v in starts]==['Brave','Bella'] and brave['arrival_us']<bella['arrival_us'] and brave['detected_us']<bella['detected_us'])
        check('First received ID stable',brave['dog_id']==early['bark']['first_report_id']==b['first_report_id'])
        check('Actual sample timing preserved',brave['onset_us']-bella['onset_us']==b['gap_us']==(40000 if mode==4 else 20000))
        check('Delay simulated in guest before detection',bella['arrival_us']-bella['onset_us']>=2500000 and bella['arrival_us']<=bella['detected_us'] and bella['transport_ms']==2500 and brave['transport_ms']==0)
        check('No stretching of delayed episode',all(z['duration_us']==600000 for z in d['events'] if z['type']=='bark_ended'))
        check('Order corrected or withheld', (b['order']=='ordered' and b['first_id']==bella['dog_id'] and b['corrected']) if mode==4 else
              (b['order']=='unresolved' and not b['first_id'] and not b['corrected']))
    report['result']='PASS'
if __name__=='__main__':
    try:test()
    finally:
        path=Path(__file__).resolve().parents[1]/'logs'/datetime.datetime.now().strftime('delayed-%Y%m%d-%H%M%S-%f.json')
        path.write_text(json.dumps(report,indent=2))
        print(path,len(report['checks']))
