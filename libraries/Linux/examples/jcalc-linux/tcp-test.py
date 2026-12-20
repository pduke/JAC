# JAC - JSON Automation Console
# File: tcp-test.py | Description: Linux calculator TCP protocol regression.
# Author: Paul Duke | SPDX-License-Identifier: MIT
import json
import socket
import subprocess
import sys
import time
import re
from pathlib import Path

# Read the installed package's mode and permanent dictionary, not a local
# build. Older development packages lack mode metadata and were Verbose.
mode = sys.argv[2] if len(sys.argv) > 2 and sys.argv[2] else "Verbose"
assert mode in ("Compact", "Verbose"), mode
compact = mode == "Compact"
if compact:
    codes = dict(re.findall(r'^#define JAC_CODE_(\w+)\s+"([A-Z]{2})"',
                            Path(sys.argv[3]).read_text(), re.M))
    names = {v:k for k,v in codes.items()}

def encode(fields):
    if compact:
        fields = {codes[k]: codes[v] if k == "REP" else v
                  for k,v in fields.items()}
    return (json.dumps(fields)+"\n").encode()

def decode(line):
    fields = json.loads(line)
    if compact:
        fields = {names[k]:v for k,v in fields.items()}
        for k in ("REQ", "GRAVITY", "VALIGN", "SIZE"):
            if k in fields:
                fields[k] = names[fields[k]]
    return fields

with socket.socket() as listener:
    listener.bind(("127.0.0.1", 0))
    port = listener.getsockname()[1]
proc = subprocess.Popen([sys.argv[1], "--tcp", str(port)], stdout=subprocess.PIPE)
sock = None
stream = None
try:
    assert proc.stdout.readline().startswith(b"JAC Calculator")
    keys = {}
    messages = []

    def receive(predicate):
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            line = stream.readline()
            assert line, "Unexpected TCP EOF"
            msg = decode(line)
            messages.append(msg)
            if msg["REQ"] == "ADDBUTTON":
                keys[msg["TEXT"]] = msg["ID"]
            if predicate(msg):
                return msg
        raise AssertionError("Expected request not received")

    def send(**fields):
        sock.sendall(encode(fields))

    def press(label):
        send(REP="ACTION", ID=keys[label])

    def value(id, text=None):
        return receive(lambda x: x["REQ"] == "SETTEXT" and x["ID"] == str(id)
                       and (text is None or x["TEXT"] == text))["TEXT"]

    def connect():
        global sock, stream
        sock = socket.create_connection(("127.0.0.1", port), timeout=5)
        sock.settimeout(5)
        stream = sock.makefile("rb")
        send(REP="CONNECT")
        receive(lambda x: x["REQ"] == "DATETIME")
        send(REP="DATETIME", YEAR="2026", MONTH="12", DAY="15",
             HOUR="12", MINUTE="0", SECOND="0", WEEKDAY="2")
        receive(lambda x: x["REQ"] == "SETTITLE")
        receive(lambda x: x["REQ"] == "BLANK")

    def disconnect():
        global sock, stream
        sock.shutdown(socket.SHUT_RDWR)
        stream.close()
        sock.close()
        sock = stream = None

    connect()
    messages.clear()
    value(1, "0")
    # The original micro calculator has eleven rows of four buttons.
    expected_rows = [
        ["DEG", "π", "AC", "DEL"],
        ["sin", "cos", "tan", "√x"],
        ["asin", "acos", "atan", "∛x"],
        ["ln", "log", "eˣ", "10ˣ"],
        ["x²", "xʸ", "1/x", "|x|"],
        ["MC", "MR", "M+", "M−"],
        ["7", "8", "9", "÷"],
        ["4", "5", "6", "×"],
        ["1", "2", "3", "−"],
        ["±", "0", ".", "+"],
        ["EE", "=", "Info", "Easy as π"],
    ]
    rows, row = [], []
    for msg in messages:
        if msg["REQ"] == "ADDBUTTON":
            row.append(msg["TEXT"])
        elif msg["REQ"] == "NEWLINE" and row:
            rows.append(row)
            row = []
    assert rows == expected_rows, rows
    for key, expected in [("2", "2"), ("+", "2"), ("3", "3"), ("=", "5")]:
        press(key)
        value(1, expected)
    assert float(value(2)) >= 0
    press("Info")
    receive(lambda x: x["REQ"] == "BLANK")
    receive(lambda x: x["REQ"] == "ADDBUTTON" and x["TEXT"] == "Back to calculator")
    press("Back to calculator")
    value(1, "5")
    press("Easy as π")
    receive(lambda x: x["REQ"] == "BLANK")
    messages.clear()
    value(3, "")
    # Exact benchmark control order: one result, one time, three choices.
    controls = [(x["REQ"], x["TEXT"]) for x in messages
                if x["REQ"] in ("ADDTEXT", "ADDBUTTON")]
    assert controls == [
        ("ADDTEXT", "Easy as π"),
        ("ADDTEXT", "Integer spigot | Decimal places"),
        ("ADDBUTTON", "10"), ("ADDBUTTON", "25"), ("ADDBUTTON", "50"),
        ("ADDTEXT", ""),
        ("ADDTEXT", "Calculation time (µs)"),
        ("ADDTEXT", "—"),
        ("ADDTEXT", "Workspace: up to 382 bytes"),
        ("ADDBUTTON", "Back to calculator"),
    ], controls
    layout = [x["REQ"] for x in messages if x["REQ"] in ("ADDTEXT","ADDBUTTON","NEWLINE")]
    assert layout == [
        "ADDTEXT","NEWLINE","ADDTEXT","NEWLINE",
        "ADDBUTTON","ADDBUTTON","ADDBUTTON","NEWLINE",
        "ADDTEXT","NEWLINE","ADDTEXT","NEWLINE",
        "ADDTEXT","NEWLINE","ADDTEXT","NEWLINE","ADDBUTTON","NEWLINE",
    ], layout
    result_field = next(x for x in messages if x["REQ"] == "ADDTEXT" and x.get("ID") == "3")
    assert result_field["FGCOLOR"] == "A6F5B2" and result_field["BGCOLOR"] == "101B13"
    expected_pi = "3.14159265358979323846264338327950288419716939937510"
    for digits in (10,25,50):
        press(str(digits))
        value(3, expected_pi[:digits+2])
        assert float(value(4)) >= 0
        styles = [x for x in messages if x["REQ"] == "SETSTYLE"][-3:]
        for style, choice in zip(styles, (10,25,50)):
            assert style["ID"] == keys[str(choice)]
            assert style["BGCOLOR"] == ("28764A" if choice == digits else "254F70")
    disconnect()
    time.sleep(.1)
    connect()
    value(3, expected_pi)
    assert float(value(4)) >= 0
    press("Back to calculator")
    value(1, "5")
    disconnect()
    proc.terminate()
    assert proc.wait(timeout=3) == 0
    print(f"Linux calculator TCP, micro screen compatibility, timing and reconnect regression passed ({mode})")
finally:
    if stream is not None:
        stream.close()
    if sock is not None:
        sock.close()
    if proc.poll() is None:
        proc.kill()
        proc.wait()
