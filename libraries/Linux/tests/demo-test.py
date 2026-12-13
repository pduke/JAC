# JAC - JSON Automation Console
# File: demo-test.py | Description: End-to-end demo over a Linux PTY
# Copyright (c) 2026 Paul Duke | SPDX-License-Identifier: MIT
import json
import os
import pty
import select
import subprocess
import sys
import time
import tempfile

master, slave = pty.openpty()
tmp = tempfile.TemporaryDirectory()
path = os.path.join(tmp.name, "serial")
proc = subprocess.Popen([sys.argv[1], path], stdout=subprocess.PIPE)
time.sleep(1.2)
os.symlink(os.ttyname(slave), path)
buffer = b''
def receive(predicate):
    global buffer
    end = time.monotonic() + 5
    while time.monotonic() < end:
        while b'\n' in buffer:
            line, buffer = buffer.split(b'\n', 1)
            item = json.loads(line)
            if predicate(item):
                return item
        if select.select([master], [], [], max(0, end-time.monotonic()))[0]:
            buffer += os.read(master, 4096)
    raise AssertionError('Expected request not received')
def send(**fields):
    os.write(master, (json.dumps(fields)+'\n').encode())
try:
    receive(lambda x: x['REQ']=='DATETIME')
    send(REP='DATETIME', YEAR='2026', MONTH='12', DAY='8', HOUR='19', MINUTE='0', SECOND='0', WEEKDAY='2')
    receive(lambda x: x['REQ']=='BLANK')
    receive(lambda x: x['REQ']=='ADDSWITCH' and x['ID']=='3' and x['STATE']=='OFF')
    receive(lambda x: x['REQ']=='SETTEXT' and int(x['TEXT'])>=1)
    send(REP='ACTION', ID='3', STATE='ON')
    assert select.select([proc.stdout], [], [], 3)[0]
    assert proc.stdout.readline()==b'Software LED: ON\n'
    send(REP='DISCONNECT')
    time.sleep(.2)
    # Drain any already queued traffic, then verify silence while disconnected.
    while select.select([master], [], [], 0)[0]:
        os.read(master,4096)
    buffer=b''
    assert not select.select([master], [], [], 1.2)[0]
    send(REP='CONNECT')
    receive(lambda x: x['REQ']=='DATETIME')
    send(REP='DATETIME', YEAR='2026', MONTH='12', DAY='8', HOUR='19', MINUTE='0', SECOND='0', WEEKDAY='2')
    receive(lambda x: x['REQ']=='BLANK')
    receive(lambda x: x['REQ']=='ADDSWITCH' and x['STATE']=='ON')
    receive(lambda x: x['REQ']=='SETTEXT' and int(x['TEXT'])>=3)
    send(REP='ACTION', ID='2')
    receive(lambda x: x['REQ']=='SETTEXT' and x['TEXT']=='0')
    # Host adapter disappears but target UART stays open. No DISCONNECT.
    # Simulate a truncated old reply and a lost first CONNECT notification.
    os.write(master, b'{"REP":"ACT')
    receive(lambda x: x['REQ']=='SETTEXT' and int(x['TEXT'])>=1)
    # The console's serial CONNECT prefix restores the line boundary.
    os.write(master, b'\n{"REP":"CONNECT"}\n')
    receive(lambda x: x['REQ']=='DATETIME')
    send(REP='DATETIME', YEAR='2026', MONTH='12', DAY='8', HOUR='19', MINUTE='0', SECOND='0', WEEKDAY='2')
    receive(lambda x: x['REQ']=='BLANK')
    receive(lambda x: x['REQ']=='ADDSWITCH' and x['STATE']=='ON')
    receive(lambda x: x['REQ']=='SETTEXT' and int(x['TEXT'])>=1)
    # Replace the PTY behind the configured device path, like RFCOMM recreation.
    os.unlink(path)
    os.close(master); os.close(slave)
    master, slave = pty.openpty()
    buffer=b''
    time.sleep(2.2)
    assert proc.poll() is None
    os.symlink(os.ttyname(slave), path)
    receive(lambda x: x['REQ']=='DATETIME')
    send(REP='DATETIME', YEAR='2026', MONTH='12', DAY='8', HOUR='19', MINUTE='0', SECOND='0', WEEKDAY='2')
    receive(lambda x: x['REQ']=='BLANK')
    receive(lambda x: x['REQ']=='ADDSWITCH' and x['STATE']=='ON')
    receive(lambda x: x['REQ']=='SETTEXT' and int(x['TEXT'])>=2)
    proc.terminate()
    assert proc.wait(timeout=3)==0
    print('Linux demo PTY regression passed')
finally:
    if proc.poll() is None:
        proc.kill(); proc.wait()
    os.close(master); os.close(slave)
    tmp.cleanup()
