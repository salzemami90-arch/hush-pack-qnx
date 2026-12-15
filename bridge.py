#!/usr/bin/env python3
"""Local transport only. All readings, scenario progression and alarm decisions come from QNX."""
import argparse, collections, datetime, json, os, signal, socket, subprocess, tempfile, threading, time, math
from urllib.parse import urlsplit
import shutil
from pathlib import Path
from stress_runner import StressRun
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ROOT=Path(__file__).resolve().parent
CONFIG=json.loads((ROOT/'project.json').read_text())

class Bridge:
    def __init__(self):
        self.lock=threading.Condition(threading.RLock())
        self.meta=None;self.latest=None;self.tests=None;self.bark_tests=None;self.activity_tests=None;self.wellness_tests=None;self.outing_tests=None;self.home_tests=None;self.recall_tests=None;self.lost_tests=None;self.lost_reports=collections.deque(maxlen=20);self.home_reports=collections.deque(maxlen=100);self.archive_errors=0;self.last_home_log=-10000;self.activity_reports=collections.deque(maxlen=20);self.clock=None;
        self.bark_events=collections.deque(maxlen=1000);self.latencies=collections.deque(maxlen=500);self.receipt_keys=set();self.received=0;self.connected=False
        self.events=collections.deque(maxlen=1000);self.samples=collections.deque(maxlen=240)
        self.results={};self.command_id=0;self.error=None;self.sock=None;self.child=None;self.stopping=False
        self.run_dir=ROOT/'logs'/datetime.datetime.now().strftime('session-%Y%m%d-%H%M%S-%f')
        self.run_dir.mkdir(parents=True)
        self.raw=(self.run_dir/'serial.raw.log').open('wb')
        self.records=(self.run_dir/'qnx-telemetry.jsonl').open('w')
        self.audit=(self.run_dir/'commands.jsonl').open('w')
        self.boot=(self.run_dir/'qemu.log').open('wb')
        self.delivery=(self.run_dir/'alert-delivery.jsonl').open('w')
        archive=ROOT/'logs/home-reports.jsonl'
        if archive.exists():
            with archive.open() as f:
                for line in f:
                    try:
                        row=json.loads(line)
                        if row.get('report',{}).get('kind')!='home_report':raise ValueError('Unexpected record')
                        row['saved']=True;self.home_reports.append(row)
                    except (ValueError,TypeError,AttributeError):self.archive_errors+=1
        archive=ROOT/'logs/lost-reports.jsonl'
        if archive.exists():
            with archive.open() as f:
                for line in f:
                    try:
                        row=json.loads(line)
                        if row.get('report',{}).get('kind')!='lost_report':raise ValueError('Unexpected record')
                        row['saved']=True;self.lost_reports.append(row)
                    except (ValueError,TypeError,AttributeError):self.archive_errors+=1
        self.temp=tempfile.mkdtemp(prefix=f'qnx-{CONFIG["id"]}-',dir='/private/tmp' if Path('/private/tmp').exists() else '/tmp')
    def snapshot(self):
        with self.lock:
            age=(time.monotonic()-self.received) if self.received else None
            healthy=bool(self.connected and self.meta and self.tests and self.tests.get('failed')==0 and self.bark_tests and self.bark_tests.get('failed')==0 and self.activity_tests and self.activity_tests.get('failed')==0 and self.wellness_tests and self.wellness_tests.get('failed')==0 and self.outing_tests and self.outing_tests.get('failed')==0 and self.home_tests and self.home_tests.get('failed')==0 and self.recall_tests and self.recall_tests.get('failed')==0 and self.lost_tests and self.lost_tests.get('failed')==0 and age is not None and age<2.5 and self.child.poll() is None)
            return dict(connected=healthy,age_seconds=round(age,3) if age is not None else None,
                        meta=self.meta,state=self.latest,tests=self.tests,bark_tests=self.bark_tests,activity_tests=self.activity_tests,wellness_tests=self.wellness_tests,outing_tests=self.outing_tests,home_tests=self.home_tests,recall_tests=self.recall_tests,lost_tests=self.lost_tests,lost_reports=list(self.lost_reports),home_report_count=len(self.home_reports),home_latest_report=self.home_reports[-1]['report']['qnx_us'] if self.home_reports else None,archive_errors=self.archive_errors,activity_reports=list(self.activity_reports),clock=self.clock,latencies=list(self.latencies),events=list(self.events),samples=list(self.samples),
                        error=self.error,session=self.run_dir.name,source='QNX serial JSON over a local UNIX socket')
    def start(self):
        address=f'{self.temp}/serial.sock'
        args=[shutil.which('qemu-system-x86_64') or '/opt/homebrew/bin/qemu-system-x86_64','-machine','pc','-accel','tcg','-cpu','max','-smp','1','-m','512',
              '-kernel',str(ROOT/'build/demo.ifs'),'-display','none','-monitor','none',
              '-chardev',f'socket,id=telemetry,path={address},server=on,wait=on',
              '-serial','chardev:telemetry','-nic','none','-no-reboot']
        self.child=subprocess.Popen(args,stdout=self.boot,stderr=subprocess.STDOUT)
        (self.run_dir/'runtime.json').write_text(json.dumps(dict(project=CONFIG['id'],bridge_pid=os.getpid(),qemu_pid=self.child.pid,port=CONFIG['port'],qemu_command=args),indent=2))
        threading.Thread(target=self.read_guest,args=(address,),daemon=True).start()
        threading.Thread(target=self.sync_clock,daemon=True).start()
    def read_guest(self,address):
        try:
            deadline=time.monotonic()+15
            while True:
                if self.child.poll() is not None:raise RuntimeError('QEMU exited before connecting')
                client=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM)
                try:client.connect(address);break
                except OSError:
                    client.close()
                    if time.monotonic()>deadline:raise RuntimeError('Serial connection timeout')
                    time.sleep(.1)
            with self.lock:self.sock=client;self.connected=True
            pending=b''
            while not self.stopping:
                chunk=client.recv(8192)
                if not chunk:raise RuntimeError('QNX serial connection closed')
                pending+=chunk
                if len(pending)>524288:raise RuntimeError('Oversized serial record')
                while b'\n' in pending:
                    line,pending=pending.split(b'\n',1);raw_line=line+b'\n';line=line.strip(b'\r\x11\x13 ')
                    if not line.startswith(b'{'):
                        self.raw.write(raw_line);self.raw.flush();continue
                    try:record=json.loads(line)
                    except (ValueError,UnicodeDecodeError):continue
                    if not isinstance(record,dict):continue
                    if record.get('module')=='bark' and record.get('kind')=='event':
                        record['host_received_us']=time.monotonic_ns()//1000
                        with self.lock:
                            c=self.clock
                            record['clock_estimate']=dict(c) if c and record['host_received_us']-c['host_sample_us']<2500000 else None
                    log_record=True
                    if record.get('kind')=='state' and record.get('home',{}).get('active'):
                        stamp=record.get('qnx_ms',0);log_record=stamp-self.last_home_log>=10000
                        if log_record:self.last_home_log=stamp
                    if log_record:
                        self.raw.write(raw_line);self.raw.flush()
                        self.records.write(json.dumps(record,separators=(',',':'))+'\n');self.records.flush()
                    with self.lock:
                        kind=record.get('kind')
                        if kind=='ready' and record.get('project')==CONFIG['id'] and record.get('os')=='QNX':self.meta=record
                        elif kind=='state' and record.get('project')==CONFIG['id']:
                            self.latest=record;self.received=time.monotonic();self.samples.append(record)
                        elif kind=='bark_frame' and record.get('project')==CONFIG['id']:
                            # Only the isolated bark fixture can send a delta. Drop out-of-context frames.
                            base=self.latest
                            if (base and record['seq']>base['seq'] and
                                record['bark']['run_id']==base['bark']['run_id'] and base['bark'].get('comparison')):
                                self.latest=dict(base,seq=record['seq'],qnx_ms=record['qnx_ms'],bark=record['bark'])
                                self.received=time.monotonic()
                                self.samples.append(self.latest)
                        elif kind=='event':
                            self.events.append(record)
                            if record.get('module')=='bark':self.bark_events.append(record);self.lock.notify_all()
                        elif kind=='test_summary':self.tests=record
                        elif kind=='bark_test_summary':self.bark_tests=record
                        elif kind=='activity_test_summary':self.activity_tests=record
                        elif kind=='wellness_test_summary':self.wellness_tests=record
                        elif kind=='outing_test_summary':self.outing_tests=record
                        elif kind=='home_test_summary':self.home_tests=record
                        elif kind=='recall_test_summary':self.recall_tests=record
                        elif kind=='lost_test_summary':self.lost_tests=record
                        elif kind=='lost_report':
                            row=dict(report=record,session=self.run_dir.name,saved=False,host_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
                            try:
                                with (ROOT/'logs/lost-reports.jsonl').open('a') as f:
                                    f.write(json.dumps({k:v for k,v in row.items() if k!='saved'})+'\n');f.flush();os.fsync(f.fileno())
                                row['saved']=True
                            except OSError:row['save_error']='Could not save search report';self.archive_errors+=1
                            self.lost_reports.append(row)
                        elif kind in ('home_bucket','home_report'):
                            row=dict(report=record,session=self.run_dir.name,saved=False,host_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
                            try:
                                name='home-reports.jsonl' if kind=='home_report' else 'home-buckets.jsonl'
                                with (ROOT/'logs'/name).open('a') as f:
                                    f.write(json.dumps({k:v for k,v in row.items() if k!='saved'})+'\n');f.flush();os.fsync(f.fileno())
                                row['saved']=True
                            except OSError:row['save_error']='Could not save home record on this Mac';self.archive_errors+=1
                            if kind=='home_report':self.home_reports.append(row)
                        elif kind=='activity_report':
                            report=dict(report=record,session=self.run_dir.name,saved=False)
                            try:
                                with (ROOT/'logs/activity-reports.jsonl').open('a') as f:
                                    f.write(json.dumps(dict(report=record,session=self.run_dir.name))+'\n');f.flush();os.fsync(f.fileno())
                                report['saved']=True
                            except OSError:report['save_error']='Report could not be saved on the Mac'
                            self.activity_reports.append(report)
                        elif kind=='command':self.results[record.get('command_id')]=record;self.lock.notify_all()
        except Exception as error:
            with self.lock:self.error=str(error);self.connected=False;self.lock.notify_all()
    def sync_clock(self):
        recent=collections.deque(maxlen=3)
        while not self.stopping:
            if self.snapshot()['connected']:
                before=time.monotonic_ns()//1000
                status,result=self.command({'action':'clock'},internal=True)
                after=time.monotonic_ns()//1000
                if status==200 and 'qnx_us' in result:
                    q=result['qnx_us'];recent.append(dict(offset_low_us=before-q,offset_high_us=after-q,host_sample_us=after,rtt_us=after-before))
                    with self.lock:self.clock=min(recent,key=lambda x:x['rtt_us'])
            time.sleep(.5)
    def record_receipt(self,data):
        try:
            if data.get('session')!=self.run_dir.name:return 409,{'error':'Session changed'}
            eid=data['event_id'];client=data['client_id']
            if type(eid) is not int or not isinstance(client,str) or not 1<=len(client)<=80:raise ValueError()
            fields=['render_us','browser_received_us','host_offset_low_us','host_offset_high_us','clock_age_ms']
            if any(type(data.get(k)) not in (int,float) or not math.isfinite(data[k]) for k in fields):raise ValueError()
            if data['render_us']<data['browser_received_us'] or not 0<=data['clock_age_ms']<15000:raise ValueError()
            lo,hi=data['host_offset_low_us'],data['host_offset_high_us']
            if not 0<=hi-lo<=2000000:raise ValueError()
            now=time.monotonic_ns()//1000;render_host=data['render_us']+(lo+hi)/2
            if abs(now-render_host)>10000000:raise ValueError()
            with self.lock:
                event=next((e for e in self.bark_events if e['event_id']==eid and e['type']=='bark_started'),None)
                if event is None:return 404,{'error':'Unknown bark alert'}
                key=(client,eid)
                if key in self.receipt_keys:return 200,{'duplicate':True}
                self.receipt_keys.add(key)
            qclock=event.get('clock_estimate')
            result=dict(session=self.run_dir.name,event_id=eid,episode_id=event['episode_id'],run_id=event['run_id'],dog_name=event['dog_name'],client_id=client,
                visible=data.get('visible') is True,replayed=data.get('replayed') is True,render_proxy='two_requestAnimationFrame_callbacks',
                browser_receive_to_render_ms=(data['render_us']-data['browser_received_us'])/1000,
                bridge_receive_to_receipt_ms=(now-event['host_received_us'])/1000,
                browser_sync_age_ms=data['clock_age_ms'],detection_lag_ms=(event['detected_us']-event['onset_us'])/1000,
                estimated_detection_to_render_ms=None,sync_uncertainty_ms=None)
            if qclock:
                estimated=(render_host-event['detected_us']-(qclock['offset_low_us']+qclock['offset_high_us'])/2)/1000
                uncertainty=(hi-lo+qclock['offset_high_us']-qclock['offset_low_us'])/2000
                result.update(estimated_detection_to_render_ms=estimated,sync_uncertainty_ms=uncertainty,
                    qnx_sync_age_ms=(event['host_received_us']-qclock['host_sample_us'])/1000)
            status,confirmation=self.command({'action':'render','event_id':eid},internal=True)
            result['qnx_detection_to_render_confirmation_ms']=confirmation.get('qnx_roundtrip_us',0)/1000 if status==200 else None
            with self.lock:
                self.latencies.append(result);self.delivery.write(json.dumps(result)+'\n');self.delivery.flush()
            return 200,result
        except (KeyError,ValueError,TypeError):return 400,{'error':'Invalid render receipt'}
    def command(self,data,internal=False):
        with self.lock:
            if not self.snapshot()['connected']:return 503,dict(error='QNX is not ready or data is stale')
            action=data.get('action')
            if action not in CONFIG['actions'] and not (internal and action in ('clock','render')):return 400,dict(error='Unsupported action')
            self.command_id+=1;cid=self.command_id
            if action=='clock':wire=f'CLOCK {cid}\n'
            elif action=='render':wire=f'RENDER {cid} {data["event_id"]}\n'
            elif action=='bark_start':
                case=data.get('fixture',0)
                if type(case) is not int or not 0<=case<=5:return 400,dict(error='Unknown bark fixture')
                wire=f'BARKSTART {cid} {case}\n'
            elif action=='activity_start':wire=f'ACTSTART {cid}\n'
            elif action=='leash_start':wire=f'LEASHSTART {cid}\n'
            elif action=='outing_start':
                mode=data.get('mode','free_play')
                if mode not in ('free_play','on_leash'):return 400,dict(error='Invalid outing mode')
                wire=f'{"OUTLEASH" if mode=="on_leash" else "OUTSTART"} {cid}\n'
            elif action=='outing_mode':
                mode=data.get('mode')
                if mode not in ('free_play','on_leash'):return 400,dict(error='Invalid outing mode')
                wire=f'{"OUTWALK" if mode=="on_leash" else "OUTFREE"} {cid}\n'
            elif action=='outing_end':wire=f'OUTEND {cid}\n'
            elif action in ('home_start','home_end','home_save'):
                wire=f'{dict(home_start="HOMESTART",home_end="HOMEEND",home_save="HOMESAVE")[action]} {cid}\n'
            elif action=='home_window':
                seconds=data.get('seconds')
                if type(seconds) is not int or not 10<=seconds<=86400:return 400,dict(error='Invalid home window')
                wire=f'HOMEWIN {cid} {seconds}\n'
            elif action=='home_range':
                start=data.get('from_s');end=data.get('to_s')
                if type(start) is not int or type(end) is not int or not 0<=start<end or start%10 or end%10 or end-start>86400:return 400,dict(error='Range uses ten-second boundaries, maximum 24 hours')
                wire=f'HOMERANGE {cid} {start} {end}\n'
            elif action=='lost_start':
                dog=data.get('dog',0);scenario=data.get('scenario','clear_sky')
                scenarios={'clear_sky':0,'blocked_sky':1,'delayed_report':2}
                if type(dog) is not int or not 0<=dog<5 or not isinstance(scenario,str) or scenario not in scenarios:return 400,dict(error='Invalid search scenario or collar')
                wire=f'LOSTSTART {cid} {dog} {scenarios[scenario]}\n'
            elif action=='lost_end':wire=f'LOSTEND {cid}\n'
            elif action=='recall':
                dog=data.get('dog');respond=data.get('respond')
                if type(dog) is not int or not 0<=dog<4 or type(respond) is not bool:return 400,dict(error='Invalid collar or simulation choice')
                wire=f'RECALL {cid} {dog} {int(respond)}\n'
            elif action=='ack':
                alert=data.get('alert_id')
                if type(alert) is not int or alert<1 or alert>1000000:return 400,dict(error='Invalid alert ID')
                wire=f'ACK {cid} {alert}\n'
            else:wire=f'START {cid}\n'
            self.audit.write(json.dumps(dict(command_id=cid,request=data,host_utc=datetime.datetime.now(datetime.timezone.utc).isoformat()))+'\n');self.audit.flush()
            try:self.sock.sendall(wire.encode('ascii'))
            except OSError:return 503,dict(error='QNX disconnected')
            deadline=time.monotonic()+4
            while cid not in self.results and self.connected:
                remaining=deadline-time.monotonic()
                if remaining<=0:break
                self.lock.wait(remaining)
            result=self.results.pop(cid,None)
            if result is None:return 504,dict(error='No QNX acknowledgment; outcome unknown, check live state')
            self.audit.write(json.dumps(dict(qnx_response=result))+'\n');self.audit.flush()
            return (200 if result.get('accepted') else 409),result
    def stop(self):
        self.stopping=True
        if self.child and self.child.poll() is None:
            self.child.terminate()
            try:self.child.wait(timeout=5)
            except subprocess.TimeoutExpired:self.child.kill();self.child.wait()
        if self.sock:self.sock.close()

class Handler(BaseHTTPRequestHandler):
    def log_message(self,*args):pass
    def valid_host(self):return self.headers.get('Host') in (f'127.0.0.1:{CONFIG["port"]}',f'localhost:{CONFIG["port"]}')
    def send(self,status,body,kind='application/json; charset=utf-8'):
        if not isinstance(body,bytes):body=json.dumps(body).encode()
        self.send_response(status);self.send_header('Content-Type',kind);self.send_header('Content-Length',str(len(body)))
        self.send_header('Cache-Control','no-store');self.send_header('X-Content-Type-Options','nosniff')
        self.send_header('Content-Security-Policy',"default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; connect-src 'self'; frame-ancestors 'none'")
        self.end_headers()
        try:self.wfile.write(body)
        except (BrokenPipeError,ConnectionResetError):pass
    def bark_stream(self):
        bridge=self.server.bridge
        self.send_response(200);self.send_header('Content-Type','text/event-stream');self.send_header('Cache-Control','no-store');self.end_headers()
        def push(kind,data,event_id=None):
            wire=('id: '+event_id+'\n' if event_id else '')+'event: '+kind+'\ndata: '+json.dumps(data,separators=(',',':'))+'\n\n'
            self.wfile.write(wire.encode());self.wfile.flush()
        with bridge.lock:
            latest=bridge.bark_events[-1]['event_id'] if bridge.bark_events else 0
            cursor=latest
            previous=self.headers.get('Last-Event-ID','').rsplit(':',1)
            if len(previous)==2 and previous[0]==bridge.run_dir.name and previous[1].isdigit():cursor=int(previous[1])
            first=bridge.bark_events[0]['event_id'] if bridge.bark_events else 0
        try:
            push('ready',dict(session=bridge.run_dir.name,recovered=bool(previous[0]),history_gap=bool(cursor and first and cursor<first-1)))
            while not bridge.stopping:
                with bridge.lock:
                    rows=[dict(e,replayed=e['event_id']<=latest) for e in bridge.bark_events if e['event_id']>cursor]
                    if not rows:bridge.lock.wait(timeout=1)
                for e in rows:
                    push('bark',e,bridge.run_dir.name+':'+str(e['event_id']));cursor=e['event_id']
                if not rows:push('health',dict(connected=bridge.snapshot()['connected']))
        except (BrokenPipeError,ConnectionResetError,TimeoutError):pass
    def do_GET(self):
        if not self.valid_host():return self.send(403,dict(error='Local access only'))
        route=self.path.split('?',1)[0]
        if route=='/api/bark-stream':return self.bark_stream()
        if route=='/api/clock':return self.send(200,dict(host_us=time.monotonic_ns()//1000,session=self.server.bridge.run_dir.name))
        if route=='/api/stress':return self.send(200,self.server.stress.snapshot())
        if route=='/api/focus':
            bridge=self.server.bridge
            with bridge.lock:
                d=bridge.snapshot()
                s=d['state'] or {}
                packet={k:d[k] for k in ('connected','session','meta','error','tests')}
                bark=s.get('bark',{})
                packet.update(bark=bark,events=[e for e in bridge.bark_events if e.get('run_id')==bark.get('run_id')][-40:],
                              active=any((s.get(k) or {}).get('active') for k in ('home','outing','lost')),
                              suites=[v for k,v in d.items() if k.endswith('_tests') and v]+[d['tests']])
            return self.send(200,packet)
        if route=='/api/state':return self.send(200,self.server.bridge.snapshot())
        if route=='/api/home-reports':
            with self.server.bridge.lock:rows=list(self.server.bridge.home_reports)
            return self.send(200,dict(reports=rows,archive_errors=self.server.bridge.archive_errors))
        files={'/stress':('stress.html','text/html; charset=utf-8'),'/stress.js':('stress.js','text/javascript; charset=utf-8'),'/stress.css':('stress.css','text/css; charset=utf-8'),'/':('focus.html','text/html; charset=utf-8'),'/focus.css':('focus.css','text/css; charset=utf-8'),'/focus.js':('focus.js','text/javascript; charset=utf-8'),'/lab':('index.html','text/html; charset=utf-8'),'/app.js':('app.js','text/javascript; charset=utf-8'),'/bark.js':('bark.js','text/javascript; charset=utf-8'),'/activity.js':('activity.js','text/javascript; charset=utf-8'),'/outing.js':('outing.js','text/javascript; charset=utf-8'),'/home-training.js':('home-training.js','text/javascript; charset=utf-8'),'/lost.js':('lost.js','text/javascript; charset=utf-8'),'/style.css':('style.css','text/css; charset=utf-8')}
        if route in files:
            name,mime=files[route];return self.send(200,(ROOT/'ui'/name).read_bytes(),mime)
        self.send(404,dict(error='Not found'))
    def do_POST(self):
        if not self.valid_host():return self.send(403,dict(error='Local access only'))
        if self.headers.get('Origin') not in (None,f'http://127.0.0.1:{CONFIG["port"]}',f'http://localhost:{CONFIG["port"]}'):
            return self.send(403,dict(error='Cross-origin commands are blocked'))
        if self.path not in ('/api/stress','/api/command','/api/receipt'):return self.send(404,dict(error='Not found'))
        if not self.headers.get('Content-Type','').startswith('application/json'):return self.send(415,dict(error='JSON required'))
        try:
            length=int(self.headers.get('Content-Length','0'))
            if length<1 or length>2048:raise ValueError()
            data=json.loads(self.rfile.read(length))
            if not isinstance(data,dict):raise ValueError()
        except (ValueError,UnicodeDecodeError):return self.send(400,dict(error='Invalid request'))
        if self.path=='/api/stress':return self.send(*self.server.stress.begin())
        status,result=self.server.bridge.record_receipt(data) if self.path=='/api/receipt' else self.server.bridge.command(data);self.send(status,result)

def main():
    server=ThreadingHTTPServer(('127.0.0.1',CONFIG['port']),Handler)
    bridge=Bridge();server.bridge=bridge
    server.stress=StressRun(ROOT,CONFIG["id"])
    try:
        bridge.start()
        print(f'{CONFIG["name"]}: http://127.0.0.1:{CONFIG["port"]}',flush=True)
        print(f'Evidence: {bridge.run_dir}',flush=True)
        def stop_signal(*unused):raise KeyboardInterrupt()
        signal.signal(signal.SIGTERM,stop_signal)
        server.serve_forever(poll_interval=.25)
    except KeyboardInterrupt:pass
    finally:server.stress.stop();bridge.stop();server.server_close()
if __name__=='__main__':main()
