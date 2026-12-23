"""Exercise the actual native executable against a pseudo-terminal.
Python is used for tests only; no external packages."""
import os
import pty
import select
import subprocess
import tempfile
from pathlib import Path

EXE = Path(__file__).resolve().parents[1] / ".build/host/jpicdude"

def rec(addr, kind, payload=b""):
    x=bytes([len(payload),addr>>8,addr&255,kind])+payload
    return ":"+(x+bytes([-sum(x)&255])).hex()

records=[rec(0,0,b"\xfe\xef\xff\xf0"),rec(0x2600,0,b"\x12\x34"),
         rec(0,4,b"\x00\x01"),rec(0xfffc,0,b"\x7b\xef\x13\xf0"),
         rec(0,4,b"\x00\x30"),rec(0,0,b"\x8c\xff"),rec(3,0,b"\xff\x9f"),
         rec(9,0,b"\xff"),rec(0,1)]

def run_mock(args, expected, success=True, part="pic18f27q43"):
    master, slave=pty.openpty()
    proc=subprocess.Popen([str(EXE),"-p",part,"-P",os.ttyname(slave),*args],
                          stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    pending=b""
    try:
        for command,reply in expected:
            while b"\n" not in pending:
                readable,_,_=select.select([master],[],[],3)
                assert readable, f"timeout waiting for {command[:32]}"
                pending+=os.read(master,4096)
            line,pending=pending.split(b"\n",1)
            assert line.decode()==command,(line,command)
            # Deliberately fragment messages and use CRLF like USB CDC.
            reply=reply.replace("\n","\r\n").encode()
            os.write(master,reply[:3])
            os.write(master,reply[3:])
        output,error=proc.communicate(timeout=3)
        assert (proc.returncode==0)==success,(output,error)
        assert not pending
        readable,_,_=select.select([master],[],[],0)
        assert not readable, "unexpected extra command after completion/error"
        return output
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.communicate()
        os.close(master)
        os.close(slave)

with tempfile.TemporaryDirectory() as tmp:
    file=Path(tmp)/"heartbeat.hex"
    file.write_text("\n".join(records)+"\n")
    work=[]
    for addr,off,data in [(0,0,b"\xfe\xef\xff\xf0"),(0x2600,0,b"\x12\x34"),
                          (0x1ff00,252,b"\x7b\xef\x13\xf0")]:
        page=bytearray(b"\xff"*256)
        page[off:off+len(data)]=data
        work.append((f"page {addr:06X} {page.hex()}","OK page\nEND\n"))
    staged=[("load-heartbeat","OK load\nEND\n")]+work
    run_mock([],[( "id","DEVICE_ID=0x7480\nOK PIC18F27Q43\nEND\n")])
    run_mock(["--inspect"],[("inspect","OK inspection\nEND\n")])
    run_mock(["--led"],[("led","LED GP27 blue\nLED all\nEND\n")])
    run_mock(["--selftest"],[("test-blank-page","OK flash selftest\nEND\n")])
    out=run_mock(["-w",str(file)],staged+[("commit-heartbeat","OK image\nEND\n")])
    assert b"Validated 3 flash pages" in out
    run_mock(["-w",str(file),"--erase"],staged+[("commit-erase-pages","OK image\nEND\n")])
    run_mock(["-w",str(file),"--erase","--full-verify"],staged+[("commit-erase-pfm","OK image\nEND\n")])
    r=subprocess.run([str(EXE),"-P","/definitely/no/port","-w",str(file),"--full-verify"],capture_output=True)
    assert r.returncode==2
    run_mock(["-w",str(file),"--erase"],staged[:1]+[(work[0][0],"ERROR invalid page\nEND\n")],False)
    run_mock(["-w",str(file)],staged+[("commit-heartbeat","END\n")],False)
    run_mock([], [("id","ERROR wrong target\nEND\n")],False)
    # Use a nonexistent port: invalid input must fail before opening it.
    def reject(content):
        file.write_bytes(content)
        r=subprocess.run([str(EXE),"-P","/definitely/no/port","-w",str(file),"--erase"],capture_output=True)
        assert r.returncode and str(file).encode() in r.stderr and b"/definitely/no/port" not in r.stderr,r.stderr
    def reject_lines(lines):
        reject(("\n".join(lines)+"\n").encode())
    reject_lines(records[:-1])
    reject_lines(records+[records[0]])
    reject_lines(records[:1]+records)
    reject_lines([records[0][:-2]+"00"]+records[1:])
    reject_lines(records[:6]+[rec(3,0,b"\xdf\x9f")]+records[7:])
    reject_lines(records[:6]+[rec(3,0,b"\xff\xff")]+records[7:])
    reject_lines(records[:-1]+[rec(0x10,0,b"\x00"),records[-1]])
    reject(("\n".join(records)+"\x00\n").encode())
    r=subprocess.run([str(EXE),"-P","/definitely/no/port","--erase"],capture_output=True)
    assert r.returncode==2
    r=subprocess.run([str(EXE),"-p","unknown","-P","/definitely/no/port"],capture_output=True)
    assert r.returncode==2
print("jpicdude: native serial framing, sparse HEX, explicit erase, failure and input guards passed")

run_mock([], [("id-pic24","DEVICE_ID=0x0447 REVISION=0x0042\nRECHECK=0x0447 REVISION=0x0042\nOK PIC24FJ64GA002\nEND\n")], part="pic24fj64ga002")
run_mock([], [("id-pic24","ERROR PIC24 device not confirmed\nEND\n")], False, part="pic24fj64ga002")
run_mock(["--inspect"], [("inspect-pic24","OK PIC24 inspection\nEND\n")], part="pic24fj64ga002")
run_mock(["--inspect"], [("inspect-pic24","ERROR PIC24 repeated inspection does not match\nEND\n")], False, part="pic24fj64ga002")
run_mock(["--selftest"], [("test-pic24-blank-page","OK PIC24 flash selftest\nEND\n")], part="pic24fj64ga002")
run_mock(["--selftest"], [("test-pic24-blank-page","ERROR page not blank\nEND\n")], False, part="pic24fj64ga002")
with tempfile.TemporaryDirectory() as tmp:
    f=Path(tmp)/"heartbeat24.hex"
    image24=[rec(0,0,bytes.fromhex("5634120043658700")),rec(0x200,0,bytes.fromhex("11223300")),
             rec(0,4,b"\x00\x01"),rec(0x57f8,0,bytes.fromhex("ff79ff007f3fff00")),rec(0,1)]
    f.write_text("\n".join(image24)+"\n")
    args=["-w",str(f)]
    expected=[("load-pic24","OK load-pic24\nEND\n"),
              ("row24 000000 123456876543"+"ffffff"*62,"OK row24\nEND\n"),
              ("row24 000100 332211"+"ffffff"*63,"OK row24\nEND\n"),
              ("commit24","OK PIC24 image\nEND\n")]
    run_mock(args,expected,part="pic24fj64ga002")
    run_mock(args+["--erase"],expected[:-1]+[("commit24-erase","OK PIC24 image\nEND\n")],part="pic24fj64ga002")
    run_mock(args,expected[:1]+[(expected[1][0],"ERROR row24\nEND\n")],False,part="pic24fj64ga002")
    def reject24(lines):
        f.write_text("\n".join(lines)+"\n")
        r=subprocess.run([str(EXE),"-p","pic24fj64ga002","-P","/definitely/no/port",*args],capture_output=True)
        assert r.returncode==1 and str(f).encode() in r.stderr and b"/definitely/no/port" not in r.stderr,r.stderr
    reject24(image24[:-1])
    reject24([rec(0,0,bytes.fromhex("5634120143658700"))]+image24[1:])
    reject24([rec(0,0,bytes.fromhex("56341200436587"))]+image24[1:])
    reject24(image24[:3]+[rec(0x57f8,0,bytes.fromhex("ff79ff007f7fff00"))]+image24[4:])
    reject24(image24[:3]+[rec(0x5700,0,b"\xff\xff\xff\x00")]+image24[3:])
    reject24([image24[0]]+image24)
    r=subprocess.run([str(EXE),"-p","pic24fj64ga002","-P","/definitely/no/port",*args,"--erase","--full-verify"],capture_output=True)
    assert r.returncode==2
print("jpicdude PIC24: strict HEX, row packing, configuration and explicit erase guards passed")

run_mock([], [("id-pic16","DEVICE_ID=0x30D4 REVISION=0x2001\nRECHECK=0x30D4 REVISION=0x2001\nOK PIC16F18446\nEND\n")], part="pic16f18446")
run_mock(["--id"], [("id-pic16","ERROR PIC16 device not confirmed\nEND\n")], False, part="pic16f18446")
run_mock(["--led"], [("led","LED all\nEND\n")], part="pic16f18446")
run_mock(["--inspect"], [("inspect-pic16","DEVICE_ID=0x30D4 REVISION=0x2002\nOK PIC16 inspection\nEND\n")], part="pic16f18446")
run_mock(["--inspect"], [("inspect-pic16","ERROR PIC16 device not confirmed\nEND\n")], False, part="pic16f18446")
run_mock(["--selftest"], [("test-pic16-blank-row","OK PIC16 flash selftest\nEND\n")], part="pic16f18446")
run_mock(["--selftest"], [("test-pic16-blank-row","ERROR PIC16 row not blank\nEND\n")], False, part="pic16f18446")
for args in (["--erase"],["-w","missing.hex","--erase","--full-verify"]):
    r=subprocess.run([str(EXE),"-p","pic16f18446","-P","/definitely/no/port",*args],capture_output=True)
    assert r.returncode==2 and b"/definitely/no/port" not in r.stderr, r.stderr
print("jpicdude PIC16: ID dispatch and unsupported-operation gates passed")

run_mock(["--pins"], [("pins","MCLR released (Pico 20 / PIC 4) expected=1 readback=1\nOK pin diagnostic\nEND\n")], part="pic16f18446")
run_mock(["--pins"], [("pins","ERROR pin readback mismatch\nEND\n")], False, part="pic16f18446")

for part in ("pic16f18446","pic18f27q43","pic24fj64ga002"):
    r=subprocess.run([str(EXE),"-p",part,"-P","/definitely/no/port","--trace"],capture_output=True)
    assert r.returncode==2 and b"/definitely/no/port" not in r.stderr
print("jpicdude: temporary trace option removed")

with tempfile.TemporaryDirectory() as tmp:
    f=Path(tmp)/"pic16.hex"
    recs=[rec(0,0,bytes.fromhex("01283412")),rec(0x40,0,bytes.fromhex("5515")),
          rec(0,4,b"\x00\x01"),rec(0x000e,0,bytes.fromhex("ec3fff3f9f3fff3fff3f")),rec(0,1)]
    f.write_text("\n".join(recs)+"\n")
    args=["-w",str(f)]
    staged=[("load-pic16 0002","OK load-pic16\nEND\n"),
            ("row16 0000 28011234"+"3fff"*30,"OK row16\nEND\n"),
            ("row16 0020 1555"+"3fff"*31,"OK row16\nEND\n")]
    for erase in (False,True):
        run_mock(args+(["--erase"] if erase else []),staged+[
            ("commit16-erase" if erase else "commit16","OK PIC16 image\nEND\n")],part="pic16f18446")
    run_mock(args,staged[:1]+[(staged[1][0],"ERROR row16\nEND\n")],False,part="pic16f18446")
    for bad in (recs[:-1],recs[:3]+[rec(0xe,0,bytes.fromhex("ec3fff3f9f3fff1fff3f"))]+recs[4:],
                [rec(0,0,b"\x01")]+recs[1:], [rec(0,0,b"\x01\xff")]+recs[1:],
                [recs[0]]+recs, recs[:1]+[rec(0x8000,0,b"\x00\x00")]+recs[2:]):
        f.write_text("\n".join(bad)+"\n")
        r=subprocess.run([str(EXE),"-p","pic16f18446","-P","/definitely/no/port",*args],capture_output=True)
        assert r.returncode==1 and str(f).encode() in r.stderr and b"/definitely/no/port" not in r.stderr,r.stderr
print("jpicdude PIC16: HEX word packing, configuration guards, row count and erase dispatch passed")
