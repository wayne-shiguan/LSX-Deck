import os,struct,pathlib,sys,subprocess,tempfile,wave
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'src'))
from air import lossless, N, ZERO
def chunk(key,data):
    return key+struct.pack('>q',len(data))+data
def caf(raw):
    alac=lossless(raw)
    cookie=struct.pack('>IBBBBBBHIII',4096,0,16,40,10,14,2,255,0,0,44100)
    desc=struct.pack('>d4sIIIII',44100,b'alac',1,0,4096,2,0)
    pakt=struct.pack('>qqii',1,N,0,0)+bytes([128|(len(alac)>>7),len(alac)&127])
    return b'caff\0\1\0\0'+chunk(b'desc',desc)+chunk(b'kuki',cookie)+chunk(b'chan',struct.pack('>III',0x650002,0,0))+chunk(b'data',bytes(4)+alac)+chunk(b'pakt',pakt)
for b in (ZERO,os.urandom(N*4),struct.pack(">hh",32767,-32768)*N):
    with tempfile.TemporaryDirectory() as root:
        src=root+'/test.caf';out=root+'/test.wav'
        pathlib.Path(src).write_bytes(caf(b))
        subprocess.run(['/usr/bin/afconvert','-f','WAVE','-d','LEI16',src,out],check=True)
        with wave.open(out) as w:
            assert w.getnchannels()==2 and w.getframerate()==44100
            raw=w.readframes(N)
            assert len(raw)==len(b),(len(raw),len(b))
            rev=bytearray(raw);rev[0::2]=raw[1::2];rev[1::2]=raw[0::2]
            assert bytes(rev)==b
print("ALAC decode OK • macOS afconvert • 3/3 • exact 352-frame 44.1k stereo payloads")
