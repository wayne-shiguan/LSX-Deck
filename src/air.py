"""AirPlay 2 sender for one verified LSX II on the local network.
All session setup, authentication and media packet protection are handled by pyatv.
The clock and live pull loop here keep queue length bounded. No media is logged.
"""
import asyncio, contextlib, ipaddress, json, os, pathlib, re, socket, struct, sys, time, urllib.parse, urllib.request
from pyatv.auth.hap_pairing import TRANSIENT_CREDENTIALS
from pyatv.support.http import http_connect,decode_bplist_from_body
from pyatv.support.rtsp import RtspSession
from pyatv.protocols.raop.protocols import StreamContext,TimingServer
from pyatv.protocols.raop.protocols.airplayv2 import AirPlayV2
from pyatv.protocols.raop.timing import ntp_now

FS=44100
N=352
ZERO=bytes(4*N)
from receiver import NAME
SOURCE="settings:/kef/play/physicalSource"

def emit(evt,**fields):
    print(json.dumps(dict(event=evt,**fields),ensure_ascii=False,separators=(',',':')),flush=True)
def resolve(host):
    if not re.fullmatch(r'lsxii-[a-f0-9]{12}\.local',host):raise ValueError("KEF host")
    ip=socket.gethostbyname(host)
    addr=ipaddress.ip_address(ip)
    if not addr.is_private or addr.is_loopback or addr.is_link_local:raise ValueError("LAN")
    return ip

class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self,*args):return None

def kef(ip,path,standby=False):
    opener=urllib.request.build_opener(urllib.request.ProxyHandler({}),NoRedirect())
    if standby:
        assert path==SOURCE
        req=urllib.request.Request("http://"+ip+"/api/setData",json.dumps({"path":SOURCE,"role":"value","value":{"type":"kefPhysicalSource","kefPhysicalSource":"standby"}}).encode(),{"Content-Type":"application/json"})
    else:
        req="http://"+ip+"/api/getData?"+urllib.parse.urlencode({"path":path,"roles":"value"})
    with opener.open(req,timeout=2.2) as resp:
        buf=resp.read(65536)
    if not standby:return json.loads(buf)[0]

def state(ip):
    return (kef(ip,SOURCE)["kefPhysicalSource"],kef(ip,"player:volume")['i32_'],kef(ip,'player:player/data').get('state','?'))

def lossless(pcm):
    # Apple Lossless CPE, explicit sample count, 16-bit stereo escape frame.
    # Input is signed 16-bit network-order interleaved LR. ID_END follows.
    assert len(pcm)==4*N
    header=((1<<20)|9)<<32 | N
    value=((header<<(len(pcm)*8))|int.from_bytes(pcm,'big'))<<9 | (7<<6)
    return value.to_bytes(len(pcm)+8,'big')

SILENCE=lossless(ZERO)

class Session(RtspSession):
    def __init__(self,conn,latency,debug):
        super().__init__(conn)
        self.latency=latency
        self.debug=debug
    async def setup(self,headers=None,body=None):
        if isinstance(body,dict):
            if 'streams' in body:
                for st in body['streams']:
                    st.update(latencyMin=min(self.latency,11025),latencyMax=88200,ct=2,audioFormat=1<<18,dataPort=self.data_port)
            else:
                body['name']='LSX Deck'
                body['osName']='macOS'
                body['model']='MacBookPro'
        if self.debug:emit("begin-setup",phase="stream" if "streams" in body else "session")
        r=await super().setup(headers,body)
        d=decode_bplist_from_body(r)
        if 'timingPort' in d:self.timing_port=int(d['timingPort'])
        if self.debug:
            emit('setup',keys=sorted(d.keys()),skeys=[sorted(x.keys()) for x in d.get('streams',[])],streams=[{k:v for k,v in x.items() if k in ('type','latencyMin','latencyMax','audioLatency','latency','sampleRate','audioBufferSize','redundantAudio','arrivalToRenderLatencyMs')} for x in d.get('streams',[])])
        return r

class Clock(TimingServer):
    def __init__(self,peer):
        super().__init__()
        self.peer=peer
        self.count=0
    def datagram_received(self,data,addr):
        if getattr(self,'debug',False):emit("timing",length=len(data),peer=addr[0]==self.peer,kind=data[1] if len(data)>1 else 0)
        if addr[0]==self.peer and len(data)>=32 and data[1]&127==82:
            self.count+=1
            super().datagram_received(data,addr)

class Control(asyncio.DatagramProtocol):
    def __init__(self,peer):
        self.peer=peer
        self.retried=0
        self.requested=0
        self.backlog=[None]*256
    def connection_made(self,transport):
        self.socket=transport
    def datagram_received(self,data,addr):
        if addr[0]!=self.peer or len(data)<8 or data[1]&127!=85:return
        seq,count=struct.unpack_from("!HH",data,4)
        self.requested+=count
        for j in range(min(128,count)):
            num=(seq+j)&65535
            p=self.backlog[num&255]
            if p and p[0]==num:
                self.socket.sendto(b"\x80\xd6"+p[1][2:4]+p[1],addr)
                self.retried+=1

class Live:
    def __init__(self,host,ms,debug=False):
        self.host=host
        self.flag=7
        self.release=None
        self.ms=float(ms)
        if not 10<=self.ms<=2100:raise ValueError("delay")
        self.latency=round(self.ms*FS/1000)
        self.debug=debug
        self.conn=self.proto=self.rtsp=self.beat=None
        self.sockets=[]
        self.owned=False
        self.stop=False
        self.before=None
        self.stats={}
        self.blips=0
        self.ping_error=False
        self.maxlate=0.
        self.recovered=0
        self.resuming=False
        self.woke_at=None
        self.count=0
    async def resume_state(self,checks=1):
        # An old SETUP can take a moment to leave the receiver. Observe only.
        # A source change, standby, pause or another active player wins.
        for i in range(checks):
            current=await asyncio.to_thread(state,self.ip)
            src,_,play=current
            if src!="wifi" or play=="paused":raise RuntimeError("source-changed")
            if play in ("idle","stopped"):return current
            if self.stop or play!="playing" or i+1==checks:break
            await asyncio.sleep(.45)
            if self.stop:break
        raise RuntimeError("speaker-busy")
    async def start(self,only_idle=True):
        self.ip=await asyncio.to_thread(resolve,self.host)
        self.before=(await self.resume_state(5) if self.resuming
                     else await asyncio.to_thread(state,self.ip))
        if self.debug:emit("before",status=self.before)
        src,vol,play=self.before
        if src=="standby":
            self.woke_at=vol
            emit("waking")
        elif self.woke_at!=vol:self.woke_at=None
        if self.stop:return
        if (only_idle and src not in ("wifi","standby")) or play not in ("stopped","paused","idle"):
            raise RuntimeError('speaker-busy')
        self.conn=await http_connect(self.ip,7000)
        if self.stop:return
        self.rtsp=Session(self.conn,self.latency,self.debug)
        d=await self.rtsp.info()
        if d.get("manufacturer")!="KEF" or d.get("model")!="LSX II" or d.get("name")!=NAME:
            raise RuntimeError("wrong-device")
        if self.debug:emit('format',stream=d.get('supportedAudioFormatsExtended',{}).get('audioStream',[]))
        if 18 not in d.get("supportedAudioFormatsExtended",{}).get("audioStream",[18]):raise RuntimeError("lossless-unavailable")
        if self.stop:return
        if self.resuming:
            await self.resume_state()
            if self.stop:return
        self.ctx=StreamContext()
        self.ctx.reset()
        self.ctx.latency=self.latency
        self.ctx.credentials=TRANSIENT_CREDENTIALS
        self.proto=AirPlayV2(self.ctx,self.rtsp)
        self.clock=Clock(self.ip)
        self.clock.debug=self.debug
        self.ctrl=Control(self.ip)
        for sock in (self.clock,self.ctrl):
            tr,_=await asyncio.get_running_loop().create_datagram_endpoint(lambda:sock,local_addr=(self.conn.local_ip,0))
            self.sockets.append(tr)
        cp=self.sockets[1].get_extra_info("sockname")[1]
        try:
            if self.stop:return
            await self.proto._setup_base(self.clock.port)
            if self.stop:return
            tp=getattr(self.rtsp,"timing_port",0)
            if 1024<=tp<=65535:
                self.sockets[0].sendto(struct.pack("!BBHIQQQ",128,210,7,0,0,0,ntp_now()),(self.ip,tp))
            r=await self.rtsp.record()
            if self.debug:emit("record-status",status=r.code)
            self.audio,_=await asyncio.get_running_loop().create_datagram_endpoint(asyncio.DatagramProtocol,local_addr=(self.conn.local_ip,0))
            self.sockets.append(self.audio)
            self.rtsp.data_port=self.audio.get_extra_info("sockname")[1]
            await self.proto.setup_audio_stream(cp)
        finally:
            self.owned=bool(self.proto.event_channel)
            if self.debug:emit("session",owned=self.owned,clock=self.clock.count)
        self.audio_dest=(self.ip,self.ctx.server_port)
        self.reported=r.headers.get("Audio-Latency")
        if self.debug: emit("record",status=r.code,reported=self.reported,clock=self.clock.count)
        self.rtp0=int.from_bytes(os.urandom(4),'big')&0x3fffffff
        # RECORD has started this new session. Do not discard the first media buffer.
        self.beat=asyncio.create_task(self.heartbeat())
        emit("connected",target=self.ms,vol=vol,reported=self.reported,woke_at=self.woke_at)
    async def heartbeat(self):
        misses=0
        while not self.stop:
            try:
                await asyncio.wait_for(self.rtsp.feedback(allow_error=True),1.6)
                misses=0
            except Exception:
                misses+=1
                if misses>=2:
                    self.ping_error=True
                    return
            await asyncio.sleep(2)
    def sendto(self,data):
        self.audio.sendto(data,self.audio_dest)
    async def send(self,read,seconds=None,observe=None):
        interval=N/FS
        first=time.monotonic()
        ntp=ntp_now()
        i=0
        while not self.stop and (seconds is None or i*interval<seconds):
            if self.ping_error or self.audio.is_closing() or not self.conn.transport or self.conn.transport.is_closing():
                raise ConnectionError("connection-lost")
            when=first+i*interval
            if self.release:when+=self.release(i*interval)
            now=time.monotonic()
            if when>now:
                await asyncio.sleep(when-now)
                now=time.monotonic()
            self.maxlate=max(self.maxlate,now-when)
            # A scheduling hiccup need not destroy an established route.
            # Keep both sequence and presentation clock continuous. Reserve
            # at least 125 ms in the receiver; never burst indefinitely.
            spare=first+i*interval+self.ms/1000-when
            bound=max(.010,min(.180,spare-.125))
            if now-when>bound:raise TimeoutError("scheduler-late")
            if now-when>.080:self.recovered+=1
            if now-when>interval:self.blips+=1
            pos=i*N
            ts=(self.rtp0+pos)&0xffffffff
            if not i%125:
                # The NTP 0x0007 mapping pairs an audio frame with its clock 250 ms earlier.
                # Like Zephon / Nyx-Refrain use the signed difference in the RTP clock.
                sync=struct.pack('!BBHIQI',0x80 if i else 0x90,0xd4,self.flag,(ts-self.latency+(11025 if self.flag==7 else 0))&0xffffffff,ntp+((pos<<32)//FS),ts)
                self.ctrl.socket.sendto(sync,(self.ip,self.ctx.control_port))
            data=read(pos,when)
            if data is None:break
            if time.monotonic()-when>bound:raise TimeoutError("scheduler-late")
            if len(data)!=len(ZERO):raise ValueError("frame size")
            hdr=struct.pack("!BBHII",0x80,0x60 if i else 0xe0,self.ctx.rtpseq,ts,self.rtsp.session_id)
            seq,p=await self.proto.send_audio_packet(self,hdr,SILENCE if data==ZERO else lossless(data))
            self.ctrl.backlog[seq&255]=(seq,p)
            self.ctx.rtpseq=(seq+1)&65535
            if observe:observe(pos,when)
            i+=1
            self.count=i
        self.stats=dict(packets=i,clock=self.clock.count,retransmit=self.ctrl.retried,requested=self.ctrl.requested,late=self.blips,maxlate=round(1000*self.maxlate,2))
        if self.debug:emit("sent",**self.stats)
    async def released_state(self,restore):
        # Give the receiver a moment to drop the old stream. Never send a
        # standby command to a busy, paused, changed or unverified device.
        for pause in (.65,.55,.65):
            await asyncio.sleep(pause)
            after=await asyncio.to_thread(state,self.ip)
            if not restore or self.woke_at is None or after[:2]!=("wifi",self.woke_at):return after
            if after[2]=="playing":continue
            if after[2] not in ("stopped","idle"):return after
            await asyncio.sleep(.55)
            name=await asyncio.to_thread(kef,self.ip,"settings:/deviceName")
            if not isinstance(name,dict) or name.get(name.get("type"))!=NAME:return after
            latest=await asyncio.to_thread(state,self.ip)
            if latest!=after:return latest
            await asyncio.to_thread(kef,self.ip,SOURCE,True)
            await asyncio.sleep(2.7)
            return await asyncio.to_thread(state,self.ip)
        return after
    async def close(self,restore=False):
        self.stop=True
        if self.beat:
            self.beat.cancel()
            with contextlib.suppress(asyncio.CancelledError,Exception):await self.beat
        if self.owned:
            with contextlib.suppress(Exception):await asyncio.wait_for(self.rtsp.teardown(self.ctx.rtsp_session),1.8)
        if self.proto:self.proto.teardown()
        for t in self.sockets:t.close()
        if self.conn:self.conn.close()
        if self.owned and (restore or self.debug):
            after=await self.released_state(restore)
            emit("after",status=after)
