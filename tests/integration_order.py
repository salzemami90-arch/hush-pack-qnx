"""Independent QNX order and ambiguity checks. Launch this project's bridge first."""
import datetime, json, time, urllib.request
from pathlib import Path
from integration_bark import BASE, post

result = {'checks': [], 'runs': [], 'result':'FAIL'}
def check(label, condition):
    result['checks'].append(dict(name=label, passed=bool(condition)))
    if not condition:
        raise AssertionError(label)
    print('PASS',label,flush=True)

def state():
    with urllib.request.urlopen(BASE+'/api/focus',timeout=4) as reply:
        return json.load(reply)

def run():
    d=state()
    result.update(session=d['session'], meta=d['meta'], suites=d['suites'])
    check('Connected QNX 8.0.0',d['connected'] and d['meta']['os']=='QNX' and d['meta']['release']=='8.0.0')
    for bad in (6,-1,True,'2'):
        check('Invalid input rejected '+repr(bad),post(dict(action='bark_start',fixture=bad))[0]==400)
    for i,gap,first in [(0,40000,'Bella'),(1,0,''),(3,20000,''),(2,40000,'Brave')]:
        tag='Fixture '+str(i)+' / '
        old=state()['bark']['run_id']
        check(tag+'Start',post(dict(action='bark_start',fixture=i))[0]==200)
        deadline=time.monotonic()+13
        pending=False
        while time.monotonic()<deadline:
            d=state()
            b=d['bark']
            if b['run_id']!=old and d['connected']:
                if b['elapsed_ms']<1500:
                    pending=b['order']=='pending' and not b['first_id'] and not d['events']
                if b['done']:break
            time.sleep(.1)
        result['runs'].append(d)
        check(tag+'Fresh comparison',pending and b['comparison'] and b['done'] and b['fixture']==i)
        starts=[e for e in d['events'] if e['type']=='bark_started']
        check(tag+'Four identities and one later episode',len(starts)==5 and len(set(x['dog_id'] for x in starts))==4)
        check(tag+'Offset agrees with QNX events',starts[1]['onset_us']-starts[0]['onset_us']==gap==b['gap_us'])
        check(tag+'No false winner',b['order']==('ordered' if first else 'unresolved') and
              b['first_id']==(starts[0]['dog_id'] if first else '') and (not first or starts[0]['dog_name']==first))
        check(tag+'All stops retained',len(d['events'])==10 and not any(dog['active'] for dog in b['dogs']))
    result['result']='PASS'

if __name__=='__main__':
    try:run()
    finally:
        name=datetime.datetime.now().strftime('order-%Y%m%d-%H%M%S-%f.json')
        (Path(__file__).resolve().parents[1]/'logs'/name).write_text(json.dumps(result,indent=2))
        print(name)
