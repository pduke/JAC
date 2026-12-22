#!/usr/bin/env python3
"""jpic first-image loader: strict Intel HEX validation, optional PFM-only erase."""
import argparse
from pathlib import Path
import sys
import time

CONFIG = {0x300000 + i: v for i, v in enumerate(
    (0x8c, 0xff, 0xff, 0xff, 0x9f, 0xff, 0xff, 0xff, 0xff, 0xff))}
FLASH_SIZE = 0x20000

def parse_hex(lines):
    data = {}
    upper = 0
    eof = False
    for n, line in enumerate(lines, 1):
        line = line.strip()
        if not line:
            continue
        if eof or not line.startswith(":"):
            raise ValueError(f"line {n}: unexpected record")
        try:
            raw = bytes.fromhex(line[1:])
        except ValueError as exc:
            raise ValueError(f"line {n}: invalid hex") from exc
        if len(raw) < 5 or len(raw) != raw[0] + 5 or sum(raw) & 255:
            raise ValueError(f"line {n}: length or checksum")
        size, addr, kind = raw[0], int.from_bytes(raw[1:3], "big"), raw[3]
        payload = raw[4:-1]
        if kind == 4 and size == 2 and addr == 0:
            upper = int.from_bytes(payload, "big") << 16
        elif kind == 1 and size == 0 and addr == 0:
            eof = True
        elif kind == 0 and size and addr + size <= 0x10000:
            for offset, value in enumerate(payload):
                absolute = upper + addr + offset
                if absolute in data:
                    raise ValueError(f"duplicate address {absolute:06X}")
                if absolute >= FLASH_SIZE and CONFIG.get(absolute) != value:
                    raise ValueError(f"unsupported address/config {absolute:06X}={value:02X}")
                data[absolute] = value
        else:
            raise ValueError(f"line {n}: unsupported record type or format")
    if not eof:
        raise ValueError("missing EOF")
    if any(data.get(a) != v for a, v in CONFIG.items() if v != 0xff):
        raise ValueError("required heartbeat configuration bytes missing")
    if any(a not in data for a in range(4)) or any(
        data[a] == data[a+1] == 0xff for a in (0, 2)):
        raise ValueError("reset vector missing")
    pages = {}
    for a, value in data.items():
        if a < FLASH_SIZE:
            pages.setdefault(a & ~255, bytearray(b"\xff" * 256))[a & 255] = value
    return dict(sorted(pages.items()))

def request(port, command, expected, timeout=10):
    port.write((command + "\n").encode("ascii"))
    deadline = time.monotonic() + timeout
    line = bytearray()
    good = False
    while time.monotonic() < deadline:
        b = port.read(1)
        if not b:
            continue
        if b != b"\n":
            line.extend(b)
            if len(line) > 1024:
                raise RuntimeError("oversize response")
            continue
        reply = line.decode("ascii", errors="replace").strip()
        line.clear()
        if reply == "END":
            if not good:
                raise RuntimeError("command failed; no automatic retry")
            return
        if reply != "OK page":
            print(reply, flush=True)
        good |= reply == expected
        if reply.startswith("ERROR"):
            raise RuntimeError(reply)
    raise RuntimeError("timeout; no automatic retry")

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("hexfile", type=Path)
    ap.add_argument("--erase", action="store_true", help="erase all program flash before upload, preserve EEPROM/config/ID")
    ap.add_argument("--full-verify", action="store_true", help="with --erase: diagnostic blank, word and full flash verification")
    args = ap.parse_args()
    if args.full_verify and not args.erase:
        ap.error("--full-verify requires --erase")
    try:
        pages = parse_hex(args.hexfile.read_text(encoding="ascii").splitlines())
        print(f"Validated {len(pages)} flash pages, fixed safe configuration", flush=True)
        import serial
        with serial.Serial(args.port,115200,timeout=0.2,write_timeout=5) as port:
            time.sleep(0.2)
            port.reset_input_buffer()
            request(port, "load-heartbeat", "OK load")
            for address, content in pages.items():
                request(port, f"page {address:06X} {content.hex()}", "OK page")
            if args.erase:
                print("Image staged; replacing all program flash (EEPROM/config/ID preserved)", flush=True)
                request(port, "commit-erase-pfm" if args.full_verify else "commit-erase-pages", "OK image",
                        timeout=(300 if args.full_verify else 60) + len(pages)*6)
            else:
                print("Image staged; programming and verifying (no erase)", flush=True)
                request(port, "commit-heartbeat", "OK image", timeout=max(60, len(pages)*6))
        return 0
    except (OSError, ValueError, RuntimeError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1

if __name__ == "__main__":
    sys.exit(main())
