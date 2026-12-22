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

def run_mock(args, expected, success=True):
    master, slave=pty.openpty()
    proc=subprocess.Popen([str(EXE),"-p","pic18f27q43","-P",os.ttyname(slave),*args],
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
    r=subprocess.run([str(EXE),"-p","pic16f18446","-P","/definitely/no/port"],capture_output=True)
    assert r.returncode==2
print("jpicdude: native serial framing, sparse HEX, explicit erase, failure and input guards passed")
