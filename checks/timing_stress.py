"""Exercise production lead scheduling under deterministic local timer jitter.
This is a loopback simulation. It cannot test audibility or the receiver's jitter buffer.
No network, speaker, microphone, local files or audio inputs are used.
"""
import asyncio, pathlib, sys, struct
from types import SimpleNamespace as Bag
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"src"))
import air, driver

class Timer:
    def __init__(self,stall=0):
        self.t=100.
        self.n=0
        self.stall=stall
    def monotonic(self):return self.t
    async def sleep(self,dt):
        self.n+=1
        extra=(.037 if self.n%331==0 else .012 if self.n%173==0 else .0002)
        if self.n==730 and self.stall:extra=self.stall
        self.t+=dt+extra

class Sink:
    def __init__(self,clock,lead):
        self.timer=clock
        self.lead=lead
        self.count=self.changes=self.block=self.zeros=0
        self.prev=99.
        self.data=b''
        self.requested=lead.active
        self.nonsilent=struct.pack('>hh',-1100,1110)*air.N
        self.probe=air.lossless(self.nonsilent)
    def sendto(self,*args):pass
    def is_closing(self):return False
    def write(self,fd,data):
        assert not self.data
        fields=data[1:].split()
        current=int(fields[0])
        debt=int(fields[1]) if len(fields)>1 else 0
        assert 0<=debt<=180
        assert current in driver.PRESETS
        remaining=(100+self.count*air.N/air.FS+.520-self.timer.t)*1000
        assert current-max(8,debt+.51)<=remaining<=current+.01
        self.block+=1
        if self.block%46==0 and self.changes<300:
            self.requested=(520,380,305)[self.changes%3]
            self.changes+=1
        self.data=self.requested.to_bytes(2,'big')+self.nonsilent
        return len(data)
    def read(self,fd,n):
        data=self.data[:min(n,401)]
        self.data=self.data[len(data):]
        return data
    async def send_audio_packet(self,session,head,data):
        _,_,seq,ts,_=struct.unpack('!BBHII',head)
        assert seq==(65510+self.count)&65535
        assert ts==(session.rtp0+self.count*air.N)&0xffffffff
        assert self.timer.t>=self.prev
        self.prev=self.timer.t
        if self.lead.held or self.count*air.N/air.FS<3.6:
            assert data==air.SILENCE
            self.zeros+=1
        else:assert data==self.probe
        self.count+=1
        return seq,head+data

async def test(stall=0):
    lead=driver.Lead(305)
    timer=Timer(stall)
    wire=Sink(timer,lead)
    air.time=driver.time=air.asyncio=timer
    driver.os=wire
    driver.select=Bag(select=lambda *args:(True,False,False))
    driver.emit=lambda *a,**kw:None
    s=air.Live('loopback',520)
    s.clock=Bag(count=0);s.ctrl=air.Control('loopback');s.ctrl.socket=wire
    s.audio=wire;s.conn=Bag(transport=wire);s.proto=wire;s.ctx=Bag(control_port=0,rtpseq=65510)
    s.ip='loopback';s.rtsp=Bag(session_id=1);s.rtp0=0xffffffe0;s.release=lead
    pull=driver.Pull(s,3.6,lead)
    try:await s.send(pull,180)
    except TimeoutError as e:
        assert stall>.18 and str(e)=='scheduler-late'
        print('PASS excessive stall hands off to bounded reconnection')
        return
    assert stall<=.18 and wire.changes==300 and lead.active==305
    if stall>.08:assert s.recovered>0
    assert wire.count==wire.zeros+wire.block and s.blips>0
    print('PASS stall',round(1000*stall),'ms; repeated changes:',wire.changes,'| packets:',wire.count,'| no missing or duplicated sequence numbers; nonzero blocks:',wire.block)
asyncio.run(test())
asyncio.run(test(.09))
asyncio.run(test(.155))
asyncio.run(test(.390))
