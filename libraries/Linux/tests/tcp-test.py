# JAC - JSON Automation Console
# File: tcp-test.py | Description: Loopback TCP demonstration regression
# Copyright (c) 2026 Paul Duke | SPDX-License-Identifier: MIT
import json
import socket
import select
import subprocess
import sys
import time
import re
from pathlib import Path

compact = len(sys.argv) > 2 and sys.argv[2] == "Compact"
codes = dict(re.findall(r'^#define JAC_CODE_(\w+)\s+"([A-Z]{2})"',
                        (Path(__file__).resolve().parents[2] / "common/jac-client-keywords.h").read_text(),
                        re.M))
names = {v:k for k,v in codes.items()}

def encode(fields):
    if compact:
        fields = {codes[k]: codes[v] if k in ("REP", "STATE") else v
                  for k,v in fields.items()}
    return (json.dumps(fields, separators=(",", ":"))+"\n").encode()

def decode(line):
    fields = json.loads(line)
    if compact:
        fields = {names[k]: v for k,v in fields.items()}
        for k in ("REQ", "STATE"):
            if k in fields:
                fields[k] = names[fields[k]]
    return fields

with socket.socket() as probe:
    probe.bind(('127.0.0.1', 0))
    port = probe.getsockname()[1]
proc = subprocess.Popen([sys.argv[1], '--tcp', str(port)], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
sock = None
try:
    assert select.select([proc.stdout], [], [], 3)[0]
    assert proc.stdout.readline() == f'Waiting for TCP connection on port {port}\n'.encode()
    time.sleep(1.2)
    deadline = time.monotonic() + 3
    while True:
        try:
            sock = socket.create_connection(('127.0.0.1', port), timeout=3)
            break
        except ConnectionRefusedError:
            if time.monotonic() >= deadline:
                raise
            time.sleep(.01)
    sock.settimeout(5)
    stream = sock.makefile('rb')
    def receive(predicate):
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            line = stream.readline()
            assert line, 'Unexpected TCP EOF'
            item = decode(line)
            if predicate(item):
                return item
        raise AssertionError('Expected request not received')
    def send(**fields):
        sock.sendall(encode(fields))
    receive(lambda x: x['REQ']=='DATETIME')
    # Fragment a reply across two separate writes.
    reply = encode(dict(REP="DATETIME", YEAR="2026", MONTH="12", DAY="10",
                        HOUR="12", MINUTE="0", SECOND="0", WEEKDAY="4"))
    sock.sendall(reply[:8])
    time.sleep(.02)
    sock.sendall(reply[8:])
    receive(lambda x: x['REQ']=='BLANK')
    receive(lambda x: x['REQ']=='ADDSWITCH' and x['ID']=='3')
    receive(lambda x: x['REQ']=='SETTEXT' and int(x['TEXT'])>=1)
    send(REP='ACTION', ID='3', STATE='ON')
    assert select.select([proc.stdout], [], [], 3)[0]
    assert proc.stdout.readline()==b'Software LED: ON\n'
    send(REP='ACTION', ID='2')
    receive(lambda x: x['REQ']=='SETTEXT' and x['TEXT']=='0')
    # Lose the transport with a partial inbound JSON line.
    sock.sendall(encode(dict(REP='ACTION', ID='2'))[:8])
    sock.shutdown(socket.SHUT_RDWR)
    stream.close(); sock.close(); sock=None
    time.sleep(2.2)
    assert proc.poll() is None
    for attempt in range(2):
        sock = socket.create_connection(('127.0.0.1', port), timeout=3)
        sock.settimeout(5)
        stream = sock.makefile('rb')
        send(REP='CONNECT')
        receive(lambda x: x['REQ']=='DATETIME')
        send(REP='DATETIME', YEAR='2026', MONTH='12', DAY='10', HOUR='12', MINUTE='0', SECOND='0', WEEKDAY='4')
        receive(lambda x: x['REQ']=='BLANK')
        receive(lambda x: x['REQ']=='ADDSWITCH' and x['ID']=='3' and x['STATE']=='ON')
        receive(lambda x: x['REQ']=='SETTEXT' and int(x['TEXT'])>=2)
        sock.shutdown(socket.SHUT_RDWR)
        stream.close(); sock.close(); sock=None
        time.sleep(.1)
        assert proc.poll() is None
    proc.terminate()
    assert proc.wait(timeout=3)==0
    print('Linux demo TCP loopback regression passed ('+('Compact' if compact else 'Verbose')+')')
finally:
    if sock is not None:
        sock.close()
    if proc.poll() is None:
        proc.kill(); proc.wait()
