"""Exercise the exact transport timing and packet parser. No sockets or device I/O."""
import pathlib,sys,asyncio,struct
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"src"))
import air, driver
from types import SimpleNamespace as Bag
assert driver.PRESETS==(305,380,520)
CHANGES=[305,520,380,520,305,380,305,520,380,340,420]+list(range(305,521,5))+list(range(515,304,-5))+[380]
assert [n for n in range(0,1000) if driver.allowed(n)]==list(range(305,521,5))
for bad in (0,80,220,275,300,306,999):
    try:driver.Lead(305).change(bad)
    except ValueError:pass
    else:raise AssertionError('unsafe preset accepted')
class Clock:
    instant=101.
    def monotonic(self):return self.instant
    async def sleep(self,duration):self.instant+=duration
class Loopback:
    def __init__(self,clock,lead):
        self.clock=clock;self.lead=lead;self.ordinal=0;self.ctrl=0
        self.retried=0
        self.sent=0;self.requested=-1;self.previous=-1
        self.ack=[];self.fills=[];self.seen=[]
        self.incoming=b""
    def write(self,fd,value):
        assert not self.incoming
        got=int(value[1:])
        assert driver.allowed(got)
        if not self.seen or self.seen[-1]!=got:self.seen.append(got)
        assert abs((101+self.sent*air.N/air.FS+.520-self.clock.instant)*1000-got)<1e-5
        self.ordinal+=1
        if self.ordinal%127==0 and self.ordinal<=127*len(CHANGES):
            self.requested=CHANGES[self.ordinal//127-1]
        if self.requested<0:self.requested=got
        self.incoming=self.requested.to_bytes(2,'big')+air.ZERO
        return len(value)
    def read(self,fd,n):
        block=self.incoming[:min(221,n)]
        self.incoming=self.incoming[len(block):]
        return block
    def sendto(self,p,addr):
        self.ctrl+=1
    def is_closing(self):return False
    async def send_audio_packet(self,live,header,payload):
        a,b,n,ts,ssrc=struct.unpack('!BBHII',header)
        assert n==(65521+self.sent)&65535 and ts==(live.rtp0+self.sent*air.N)&0xffffffff
        now=self.clock.instant
        if self.lead.held:self.fills.append(self.sent)
        assert now>=self.previous-1.e-6
        self.sent+=1;self.previous=now
        return n,header+payload
async def simulate():
    clock=Clock();lead=driver.Lead(380);wire=Loopback(clock,lead)
    air.time=air.asyncio=driver.time=wire.clock
    driver.os=wire;driver.select=Bag(select=lambda *x:(True,False,False))
    driver.emit=lambda evt,**kw:wire.ack.append(kw["ms"]) if evt=="preset" else None
    live=air.Live('test',520)
    live.clock=Bag(count=0);live.ctrl=air.Control('test');live.ctrl.socket=wire
    live.audio=wire;live.conn=Bag(transport=wire);live.proto=wire;live.ctx=Bag(control_port=0,rtpseq=65521)
    live.ip='test';live.rtsp=Bag(session_id=436);live.rtp0=0xffffa000
    live.release=lead
    pull=driver.Pull(live,3.6,lead)
    await live.send(pull,125)
    assert pull.slow==0 and live.blips==0
    assert wire.seen==[380]+CHANGES and wire.ack==CHANGES
    print('PASS',len(wire.ack),'in-session changes across the 44 supported leads','|',wire.sent,'packets, continuous sequence, exact lead at each pull,',len(wire.fills),'fill blocks')
asyncio.run(simulate())
