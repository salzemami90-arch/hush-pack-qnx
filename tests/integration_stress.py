"""End-to-end test against an idle local bridge. Runs a real, separate QNX guest."""
from pathlib import Path
from urllib import request,error
import hashlib,json,time
root=Path(__file__).resolve().parents[1]
cfg=json.loads((root/'project.json').read_text())
url='http://127.0.0.1:%d/api/stress'%cfg['port']
def call(post=False):
    req=request.Request(url,b'{}' if post else None,{'Content-Type':'application/json'})
    try:
        with request.urlopen(req,timeout=5) as res:return res.status,json.load(res)
    except error.HTTPError as exc:return exc.code,json.load(exc)
def verify(j):
    g=j['guest']
    if (g['os'],g['release'],g['project'],g['ipc'])!=('QNX','8.0.0',cfg['id'],'MsgSend/MsgReceive/MsgReply'):
        raise AssertionError('Wrong guest')
    if hashlib.sha256((root/'build/stress.ifs').read_bytes()).hexdigest()!=j['image_sha256']:
        raise AssertionError('Wrong guest image')
    if not (j['status']=='passed' and j['project']==cfg['id'] and j['result']['pass'] is True):
        raise AssertionError('Run failed')
    r=j['result']
    if r['slots']!=r['received']+r['missing'] or r['errors'] or r['project']!=cfg['id']:
        raise AssertionError('Unaccounted sample or functional error')
    if not 0<r['p50_us']<=r['p95_us']<=r['p99_us']<=r['max_us']:
        raise AssertionError('Invalid timing data')
    st=j['stages']
    if any(s['errors'] for s in st):raise AssertionError('Stage error')
    by={s['stage']:s for s in st}
    def check(cond,name):
        if not cond:raise AssertionError(name)
        print('PASS',name)
    def counts(**values):
        for k,v in values.items(): check(r[k]==v,k+' = '+str(v))
    counts(trials=200,frames=60000,slots=240000,received=235000,missing=5000,offline=120,rejoined=120,restored=10000,withheld=120,corrected=40,uncertain=40,incomplete=40,replays=200,starts=760,stops=760,offline_by_collar=[30]*4,first_by_collar=[30]*4)
    check([s['trials'] for s in st if s['stage']=='load']==[40,80,120,160,200],'All load checkpoints present')
    check(len(set(by['sync']['offsets']))==len(set(by['sync']['ppm']))==4,'Four independent clocks')
    check(by['offline']['offline']==1 and by['buffer']['cached']==125 and by['buffer']['decision']=='pending','No premature verdict')
    s=by['corrected']
    check(s['first_report']=='Brave' and s['decision']=='Bella' and s['gap_us']>s['limit_us']>0,'Recoverable order')
    s=by['uncertain']
    check(s['decision']=='uncertain' and 0<s['gap_us']<=s['limit_us'],'Unresolved order')
    check(by['lost']['decision']=='incomplete' and by['lost']['missing']==125 and by['lost']['offline']==0,'Online again does not mean complete')
    check(r['over_budget']==0 and r['max_us']<r['budget_us'],'Experimental timing target')
if __name__=='__main__':
    code,d=call(True)
    if code!=202:raise RuntimeError('Start failed: '+str(d))
    if call(True)[0]!=409:raise AssertionError('Concurrent launch accepted')
    deadline=time.monotonic()+75
    while time.monotonic()<deadline:
        code,j=call()
        if code!=200 or j['run']!=d['run']:raise RuntimeError('Run identity changed')
        if j['status'] not in ('booting','running'):break
        time.sleep(.12)
    else:raise TimeoutError('QNX test timed out')
    folder=root/'logs'/d['run']
    if j!=json.loads((folder/'summary.json').read_text()):raise AssertionError('Disk and bridge differ')
    records=[json.loads(line.strip(b'\r\x11\x13 ')) for line in (folder/'serial.log').read_bytes().splitlines() if line.strip(b'\r\x11\x13 ').startswith(b'{')]
    if records!=[j['guest'],*j['stages'],j['result']]:raise AssertionError('Serial and API differ')
    verify(j)
    (folder/'verified.json').write_text(json.dumps({'run':j['run'],'overlap_rejected':True,'serial_matches_api':True,'verified':True},indent=2))
    print('PASS',j['run'],j['result'])

