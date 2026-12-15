"""Disposable, diskless QNX stress guest. Never uses the main simulation's disk."""
import datetime, hashlib, json, os, selectors, shutil, subprocess, threading, time
from pathlib import Path

class StressRun:
    def __init__(self,root,project):
        self.root=root
        self.project=project
        self.lock=threading.Lock()
        self.cancel=threading.Event()
        self.state=dict(status='idle',project=project,stages=[])
        self.worker=None
    def snapshot(self):
        with self.lock:
            return {**self.state,'stages':list(self.state['stages'])}
    def begin(self):
        with self.lock:
            if self.worker and self.worker.is_alive():return 409,dict(error='Test in progress')
            if self.cancel.is_set():return 503,dict(error='Server shutting down')
            run=datetime.datetime.now(datetime.timezone.utc).strftime('stress-%Y%m%dT%H%M%S-%fZ')
            self.state=dict(status='booting',project=self.project,run=run,stages=[])
            self.worker=threading.Thread(target=self.run,daemon=True)
            self.worker.start()
            return 202,dict(run=run)
    def stop(self):
        self.cancel.set()
        if self.worker:self.worker.join(timeout=5)
    def run(self):
        run=self.state['run']
        log=self.root/'logs'/run
        child=None
        verdict='error'
        try:
            log.mkdir(parents=True,exist_ok=False)
            image=self.root/'build/stress.ifs'
            args=[shutil.which('qemu-system-x86_64') or '/opt/homebrew/bin/qemu-system-x86_64',
                  '-machine','pc','-accel','tcg','-cpu','max','-smp','1','-m','256',
                  '-kernel',str(image),'-display','none','-serial','stdio','-monitor','none',
                  '-nic','none','-no-reboot']
            with self.lock:self.state['image_sha256']=hashlib.sha256(image.read_bytes()).hexdigest()
            with (log/'serial.log').open('xb') as raw, (log/'qemu.log').open('xb') as errors, selectors.DefaultSelector() as sel:
                child=subprocess.Popen(args,stdout=subprocess.PIPE,stderr=errors,stdin=subprocess.DEVNULL)
                sel.register(child.stdout,selectors.EVENT_READ)
                deadline=time.monotonic()+65
                pending=b''
                while verdict=='error':
                    if self.cancel.is_set():raise RuntimeError('Run stopped')
                    if time.monotonic()>deadline:raise TimeoutError('No final QNX response before timeout')
                    if not sel.select(.25):continue
                    block=os.read(child.stdout.fileno(),16384)
                    if not block:raise RuntimeError('QEMU stopped before final record')
                    raw.write(block);raw.flush();pending+=block
                    if len(pending)>131072:raise ValueError('Oversized serial frame')
                    while b'\n' in pending:
                        line,pending=pending.split(b'\n',1)
                        line=line.strip(b'\r\x11\x13 ')
                        if not line.startswith(b'{'):continue
                        event=json.loads(line)
                        kind=event['kind']
                        if kind=='failure':raise RuntimeError(str(event))
                        with self.lock:
                            if kind=='guest':
                                if event.get('os')!='QNX' or event.get('release')!='8.0.0' or event['project']!=self.project:
                                    raise ValueError('Unexpected guest identity')
                                self.state.update(status='running',guest=event)
                            elif self.state['status']!='running':raise ValueError('Missing guest evidence')
                            elif kind=='stage':self.state['stages'].append(event)
                            elif kind=='result':
                                if event['project']!=self.project or not self.state['stages']:raise ValueError('Incomplete run')
                                self.state['result']=event
                                verdict='passed' if event['pass'] is True else 'failed'
                                break
        except Exception as exc:
            with self.lock:self.state['error']=str(exc)
        finally:
            if child and child.poll() is None:
                child.terminate()
                try:child.wait(timeout=3)
                except subprocess.TimeoutExpired:child.kill();child.wait()
            with self.lock:
                self.state['status']=verdict
                try:(log/'summary.json').write_text(json.dumps(self.state,indent=2))
                except OSError as exc:self.state.update(status='error',error='Cannot retain evidence: '+str(exc))

if __name__=='__main__':
    root=Path(__file__).resolve().parent
    job=StressRun(root,json.loads((root/'project.json').read_text())['id'])
    job.begin()
    job.worker.join()
    d=job.snapshot()
    print(d['run'],d['status'],d.get('guest'),d.get('result'),d.get('error'))
    raise SystemExit(0 if d['status']=='passed' else 1)
