"""Time-accelerated transport regression, with no sockets and no audio hardware."""
import sys, pathlib, asyncio, time, struct
from types import SimpleNamespace as Bag
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"src"))
import air,driver

class Time:
    t=100.
    def monotonic(self):return self.t
    async def sleep(self,seconds):self.t+=seconds
class Channel:
    def is_closing(self):return False
class Wire:
    def __init__(self):self.sent=0; self.next=65527;self.anchor=0;self.times=0
    async def send_audio_packet(self,live,header,payload):
        a,b,n,ts,ssrc=struct.unpack('!BBHII',header)
        assert a==128 and (b==224 if self.sent==0 else b==96)
        assert n==self.next and ts==(live.rtp0+self.sent*air.N)&0xffffffff
        self.sent+=1;self.next=(self.next+1)&65535
        return n,header+payload
    def sendto(self,packet,dest):
        b,tag,flag,early,ref,rtp=struct.unpack('!BBHIQI',packet)
        assert flag==7 and ((rtp-early)&0xffffffff)==round(air.FS*.52)-11025
        if self.times:
            assert abs((ref-self.anchor)/2**32-air.N*125/air.FS)<1e-8
        self.times+=1;self.anchor=ref
async def test(ms,seconds):
    original=air.time,air.asyncio
    try:
        clock=Time();wire=Wire();air.time=air.asyncio=clock
        s=air.Live('local-dummy',520)
        s.clock=Bag(count=0);s.ctrl=air.Control('test');s.ctrl.socket=wire
        s.audio=Channel();s.conn=Bag(transport=Channel())
        s.proto=wire;s.ctx=Bag(control_port=0,rtpseq=65527)
        s.ip='test';s.rtsp=Bag(session_id=436);s.rtp0=0xffffa000
        s.release=driver.Lead(ms)
        def pull(pos,t):
            if pos>6*air.FS:assert abs((100+pos/air.FS+.520-t)-ms/1000)<1e-8
            return air.ZERO
        await s.send(pull,seconds)
        assert wire.sent==s.count and s.blips==0 and wire.sent*air.N>=seconds*air.FS
        assert (wire.sent-1)*air.N<seconds*air.FS
        print('PASS',ms,'ms',seconds,'simulated seconds',wire.sent,'packets',wire.times,'timing updates')
    finally:
        air.time,air.asyncio=original
if "--soak" in sys.argv:
    # Two full days of RTP timestamps, faster than wall time.
    asyncio.run(test(380,48*3600))
else:
    for ms in (305,380,520):asyncio.run(test(ms,1800))
