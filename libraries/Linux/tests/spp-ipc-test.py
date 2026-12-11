# JAC - JSON Automation Console | Paul Duke | SPDX-License-Identifier: MIT
# Test native descriptor handoff/reconnection without Bluetooth hardware.
import os, sys, subprocess, tempfile, textwrap, select, json
from pathlib import Path
helper = '''
import array, socket, sys
assert len(sys.argv) == 2
control = socket.socket(fileno=int(sys.argv[1]))
control.send(b'R')
for i in range(2):
    a,b=socket.socketpair()
    control.sendmsg([b'C'],[(socket.SOL_SOCKET,socket.SCM_RIGHTS,array.array('i',[a.fileno()]))])
    a.close()
    b.settimeout(5)
    stream=b.makefile('rb')
    while True:
        line=stream.readline()
        assert line
        if b'"DATETIME"' in line: break
    b.sendall(b'{"REP":"DATETIME","YEAR":"2026","MONTH":"12","DAY":"10","HOUR":"12","MINUTE":"0","SECOND":"0","WEEKDAY":"4"}\\n')
    while True:
        line=stream.readline()
        assert line
        if b'"BLANK"' in line: break
    stream.close(); b.close()
    assert control.recv(1)==b'X'
print('SPP fake helper passed',flush=True)
control.recv(1)
'''
with tempfile.TemporaryDirectory() as d:
    path=Path(d)/'helper.py';path.write_text(textwrap.dedent(helper))
    proc=subprocess.Popen([sys.argv[1],'--bluetooth'],env={**os.environ,'JAC_SPP_HELPER':str(path)},stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    try:
        assert select.select([proc.stdout],[],[],5)[0]
        assert proc.stdout.readline()==b'Waiting for Bluetooth SPP connection\n'
        assert select.select([proc.stdout],[],[],12)[0]
        assert proc.stdout.readline()==b'SPP fake helper passed\n'
        proc.terminate();assert proc.wait(timeout=5)==0
        print('SPP descriptor handoff and reconnect regression passed')
    finally:
        if proc.poll() is None:proc.kill();proc.wait()
