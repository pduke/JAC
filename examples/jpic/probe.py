#!/usr/bin/env python3
"""jpic USB CDC client, inspection and explicit blank-page test."""
import argparse
import sys
import time
import serial

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--led", action="store_true", help="cycle blue, red, green, all")
    mode.add_argument("--inspect", action="store_true", help="read configuration, DCI and flash samples twice")
    mode.add_argument("--selftest", action="store_true", help="write and erase one verified-blank final flash page")
    args = ap.parse_args()
    try:
        with serial.Serial(args.port, 115200, timeout=0.3, write_timeout=2) as port:
            time.sleep(0.2)
            port.reset_input_buffer()
            port.write(b"led\n" if args.led else b"inspect\n" if args.inspect else b"test-blank-page\n" if args.selftest else b"id\n")
            deadline = time.monotonic() + (20 if args.selftest else 10)
            good = False
            pending = bytearray()
            while time.monotonic() < deadline:
                pending.extend(port.read(1))
                while b"\n" in pending:
                    line, _, rest = pending.partition(b"\n")
                    pending = bytearray(rest)
                    line = line.strip().decode("ascii", errors="replace")
                    if line == "END":
                        return 0 if args.led or good else 1
                    print(line, flush=True)
                    good |= line == ("OK inspection" if args.inspect else "OK flash selftest" if args.selftest else "OK PIC18F27Q43")
                if len(pending) > 4096:
                    raise RuntimeError("unexpected response length")
            print("No complete response from jpic", file=sys.stderr)
            return 1
    except (serial.SerialException, RuntimeError) as exc:
        print(exc, file=sys.stderr)
        return 1

if __name__ == "__main__":
    sys.exit(main())
