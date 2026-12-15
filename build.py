#!/usr/bin/env python3
"""Compile and package this project using the existing local QNX SDK."""
from pathlib import Path
import datetime, subprocess, sys
root=Path(__file__).resolve().parent
import os, shutil
sdk=Path(os.environ.get('QNX_SDP_ROOT',Path.home()/'QNX-Lab-2026/qnx800')).expanduser().resolve()
if not (sdk/'qnxsdp-env.sh').exists():raise SystemExit("Set QNX_SDP_ROOT to the installed Linux QNX SDP 8.0 directory.")
build=root/'build';build.mkdir(exist_ok=True)
logs=root/'logs';logs.mkdir(exist_ok=True)
stamp=datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
buildfile='''[image=0x1400000]
[virtual=x86_64,multiboot +compress] boot = {
    startup-x86 -D8250..115200 -zz
    PATH=/proc/boot:/bin
    LD_LIBRARY_PATH=/proc/boot
    procnto-smp-instr
}
[+script] startup-script = {
    SYSNAME=nto
    TERM=qansi
    devc-ser8250 -e -b115200 &
    reopen /dev/ser1
    /proc/boot/lost-test
    /proc/boot/home-test
    /proc/boot/recall-test
    /proc/boot/outing-test
    /proc/boot/wellness-test
    /proc/boot/activity-test
    /proc/boot/bark-test
    /proc/boot/monitor-test
    /proc/boot/monitor
}
libc.so
libgcc_s.so.1
/usr/lib/ldqnx-64.so.2=ldqnx-64.so.2
libm.so
libz.so
libtracelog.so.1
libsecpol.so.1
devc-ser8250
lost-test=/project/build/lost-test
home-test=/project/build/home-test
recall-test=/project/build/recall-test
outing-test=/project/build/outing-test
wellness-test=/project/build/wellness-test
activity-test=/project/build/activity-test
bark-test=/project/build/bark-test
monitor-test=/project/build/monitor-test
monitor=/project/build/monitor
'''
(build/'qnx.build').write_text(buildfile)
# Independent diskless guest for the repeatable load test.
stressfile=buildfile.split('    reopen /dev/ser1')[0]+'''    reopen /dev/ser1
    /proc/boot/stress
}
libc.so
libgcc_s.so.1
/usr/lib/ldqnx-64.so.2=ldqnx-64.so.2
libm.so
libz.so
libtracelog.so.1
libsecpol.so.1
devc-ser8250
stress=/project/build/stress
'''
(build/'stress.build').write_text(stressfile)
args=[shutil.which('docker') or '/Applications/Docker.app/Contents/Resources/bin/docker','run','--name',f'{root.name}-build-{stamp}',
      '--platform','linux/amd64','--network','none',
      '--mount',f'type=bind,source={sdk},target=/opt/qnx800,readonly',
      '--mount',f'type=bind,source={root},target=/project',
      '--env','QNX_LICENSE_QUEUE_TIMEOUT=0']
lic=Path.home()/'.qnx/license'
for f in sorted(lic.rglob('*')):
    if f.is_file():args+=['--mount',f'type=bind,source={f},target=/tmp/qnx-license/license/{f.relative_to(lic)},readonly']
command='''set -eu
source /opt/qnx800/qnxsdp-env.sh
export QNX_CONFIGURATION_EXCLUSIVE=/tmp/qnx-license QNX_CONFIGURATION=/tmp/qnx-license
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -I/project/src /project/src/monitor.c /project/tests/test_monitor.c -lm -o /project/build/monitor-test
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -I/project/src /project/src/lost.c /project/src/home.c /project/src/recall.c /project/src/bark.c /project/src/outing.c /project/src/pulse.c /project/src/activity.c /project/src/activity_demo.c /project/src/monitor.c /project/src/main.c -lm -o /project/build/monitor
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -I/project/src /project/src/bark.c /project/tests/test_bark.c -lm -o /project/build/bark-test
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -I/project/src /project/src/activity.c /project/src/activity_demo.c /project/tests/test_activity.c -lm -o /project/build/activity-test
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -I/project/src /project/src/outing.c /project/src/pulse.c /project/src/activity.c /project/src/activity_demo.c /project/tests/test_wellness.c -lm -o /project/build/wellness-test
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -I/project/src /project/src/outing.c /project/tests/test_outing.c -lm -o /project/build/outing-test
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -I/project/src /project/src/home.c /project/src/activity.c /project/src/pulse.c /project/src/bark.c /project/tests/test_home.c -lm -o /project/build/home-test
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -I/project/src /project/src/recall.c /project/tests/test_recall.c -lm -o /project/build/recall-test
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -I/project/src /project/src/lost.c /project/tests/test_lost.c -lm -o /project/build/lost-test
file /project/build/lost-test /project/build/home-test /project/build/recall-test /project/build/outing-test /project/build/wellness-test /project/build/activity-test /project/build/monitor /project/build/monitor-test /project/build/bark-test
cd /project
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -I/project/src src/bark.c src/collar_clock.c src/stress.c -lm -o build/stress
mkifs -v /project/build/stress.build /project/build/stress.ifs
mkifs -v /project/build/qnx.build /project/build/demo.ifs
'''
args+=['qnx-lab-build:ubuntu22','bash','-lc',command]
with (logs/f'build-{stamp}.log').open('x') as log:
    child=subprocess.Popen(args,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    for line in child.stdout:print(line,end='',flush=True);log.write(line)
    code=child.wait();log.write(f'Exit status: {code}\n')
sys.exit(code)
