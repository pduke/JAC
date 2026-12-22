import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from program import parse_hex

def rec(addr,kind,payload=b""):
    x=bytes([len(payload),addr>>8,addr&255,kind])+payload
    return ":"+(x+bytes([-sum(x)&255])).hex()

records=[rec(0,0,b"\xfe\xef\xff\xf0"),rec(0x2600,0,b"\x00\x00"),rec(0,4,b"\x00\x01"),rec(0xfffc,0,b"\x7b\xef\x13\xf0"),
         rec(0,4,b"\x00\x30"),rec(0,0,b"\x8c\xff"),rec(3,0,b"\xff\x9f"),rec(9,0,b"\xff"),rec(0,1)]
p=parse_hex(records)
assert list(p)==[0,0x2600,0x1ff00]
assert p[0][:4]==b"\xfe\xef\xff\xf0" and p[0][4:]==b"\xff"*252
assert p[0x1ff00][-4:]==b"\x7b\xef\x13\xf0"
def reject(r):
    try: parse_hex(r)
    except ValueError: return
    raise AssertionError("accepted invalid HEX")
reject(records[:-1])
reject(records+[records[0]])
reject(records[:1]+records)
reject([records[0][:-2]+"00"]+records[1:])
reject(records[:6]+[rec(3,0,b"\xdf\x9f")]+records[7:])
reject(records[:6]+[rec(3,0,b"\xff\xff")]+records[7:])
reject(records[:-1]+[rec(0x10,0,b"\x00"),records[-1]])
print("jpic: HEX sparse pages, checksums, EOF, duplicate and configuration guards passed")
