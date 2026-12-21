#!/usr/bin/env python3
"""Manual Linux/Android application log acceptance test (no device required).

Connect a console in matching mode to this TCP server on port 50000.
The exact expected text after one connection is:
JAC Application Log test
2026-12-21 03:14
2026-12-21 05:42
UTF-8: café
The final line has a trailing LF. Reconnecting appends the same text again.
"""
import argparse
import json
import socket

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--verbose", action="store_true", help="Use Verbose JSON instead of Compact")
parser.add_argument("--port", type=int, default=50000)
args = parser.parse_args()
codes = {"REQ": "RQ", "REP": "RP", "CONNECT": "CN", "DATETIME": "DT",
         "LOGWRITE": "LW", "TEXT": "TX", "BLANK": "AO"}
def code(token):
    return token if args.verbose else codes[token]
def send(stream, command, **fields):
    obj = {code("REQ"): code(command)}
    obj.update({code(key): value for key, value in fields.items()})
    stream.write((json.dumps(obj, ensure_ascii=False) + "\n").encode("utf-8"))
    stream.flush()
with socket.socket() as server:
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("0.0.0.0", args.port))
    server.listen()
    print(f"Listening on TCP {args.port} ({'Verbose' if args.verbose else 'Compact'}). Ctrl+C to stop.", flush=True)
    try:
        while True:
            connection, address = server.accept()
            print("Connected:", address, flush=True)
            try:
                with connection, connection.makefile("rwb") as stream:
                    for line in stream:
                        reply = json.loads(line)
                        if reply.get(code("REP")) == code("CONNECT"):
                            send(stream, "DATETIME")
                        elif reply.get(code("REP")) == code("DATETIME"):
                            send(stream, "LOGWRITE", TEXT="JAC Application Log test\n2026-12-21 ")
                            send(stream, "BLANK")
                            send(stream, "LOGWRITE", TEXT="03:14\n2026-12-21 05:42\nUTF-8: café\n")
                            print("Test data sent; open Application Log.", flush=True)
            except (OSError, ValueError) as error:
                print("Connection ended:", error, flush=True)
    except KeyboardInterrupt:
        print("\nStopped.")
