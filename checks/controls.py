"""Functional tests. In-memory fakes, no network, no device access, no audio."""
import asyncio, pathlib, sys, time
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"src"))
import driver, speaker
speaker.NAME="Test Speaker"
s=speaker.Speaker("lsxii-"+"0"*12+".local")
s.resolve=lambda:"192.0.2.2"
state={"settings:/deviceName":speaker.NAME,speaker.HOST+"modelName":speaker.MODEL,
    speaker.HOST+"volumeLimit":False,speaker.HOST+"maximumVolume":38,speaker.SOURCE:"wifi",speaker.VOLUME:34,speaker.MUTE:False}
writes=[]
s.read=state.__getitem__
def set_level(v):
    writes.append(v);state[speaker.VOLUME]=v
s.write=set_level
def request(**patch):
    return s.request(dict({"level":33,"base":34,"src":"wifi","at":time.time()},**patch))
assert s.request({})['volume']==34 and not writes
assert request(base=32)['issue']=="external"
assert request(src="aux")['issue']=="changed"
assert request(at=time.time()-3)['issue']=="expired"
state[speaker.SOURCE]="standby"
assert request(src="standby")['issue']=="changed"
state[speaker.SOURCE]="wifi";state[speaker.HOST+"volumeLimit"]=True
assert request(level=39)["issue"]=="limited"
for invalid in [-1,True,None,101,"50"]:
    try:request(level=invalid)
    except speaker.Unsafe:pass
    else:raise AssertionError("invalid target accepted")
state["settings:/deviceName"]="other"
try:request()
except speaker.Unsafe:pass
else:raise AssertionError("wrong speaker accepted")
state["settings:/deviceName"]=speaker.NAME
assert not writes
assert request()['volume']==33
def late(n):
    set_level(n);raise TimeoutError()
s.write=late
assert request(level=34,base=33)['issue']=='' and writes==[33,34]
print('PASS identity, standby, source change, stale, external, limits, readback, no duplicate write on timeout')

async def exercise(scenario):
    seen=[];lc=[];stop=asyncio.Event()
    class Session:
        owned=False
        proto=None
        def __init__(self,*args):pass
        async def start(self):
            index=len(seen);seen.append(index)
            if scenario=='success' and index==2:return
            if scenario=='busy':raise RuntimeError('speaker-busy')
            if scenario=='owned':self.owned=True
            if scenario=='setup':self.proto=object()
            if scenario=='stopped':stop.set()
            raise OSError()
        async def close(self,restore=False):lc.append(self)
    driver.Live=Session;driver.emit=lambda *_a,**_kw:None
    try:
        reply=await driver.connect_checked(Session(),"test",305,stop,lambda _:None)
        assert scenario in ('stopped','success') and reply is not None
    except RuntimeError as e:assert scenario=='busy' and str(e)=='speaker-busy' or scenario=='offline' and str(e)=='offline'
    except OSError:assert scenario in ('owned','setup')
    assert len(seen)==(3 if scenario in ('success','offline') else 1)
    print("PASS connection",scenario,len(seen),"attempt(s)")
for scenario in ['success','busy','owned','setup','stopped','offline']:asyncio.run(exercise(scenario))

# On reconnect, wait briefly for an old Wi-Fi session to release. Verify a
# second time after discovery. No SETUP may be sent to an active receiver.
import air
async def resume_guard():
    events=[]
    class Info:
        def __init__(self,*args):pass
        async def info(self):
            events.append('info')
            return dict(manufacturer="KEF",model="LSX II",name=air.NAME)
    async def connect(*args):
        events.append("connect")
        return object()
    air.Session=Info
    air.http_connect=connect
    air.resolve=lambda h:"fake"
    def verify():
        events.append("allowed")
        raise RuntimeError("verified")
    air.StreamContext=verify
    for states,reason in [
        (['standby'],'source-changed'),(['aux'],'source-changed'),
        (['paused'],'source-changed'),(['busy'],'speaker-busy'),
        (['playing']*5,'speaker-busy'),(['playing','aux'],'source-changed'),
        (['playing','stopped','idle'],'verified'),
        (['idle','playing'],'speaker-busy'),(['idle','paused'],'source-changed'),
        (['stopped','standby'],'source-changed')]:
        events.clear()
        replies=iter(states)
        def read(_):
            current=next(replies,None)
            assert current
            events.append(current)
            if current in ('aux','standby'):return (current,34,'stopped')
            return ('wifi',34,current)
        air.state=read
        live=air.Live('example',520)
        live.resuming=True
        try:await live.start()
        except RuntimeError as e:assert str(e)==reason,(states,e)
        else:raise AssertionError('No live session expected')
        assert ('allowed' in events)==(reason=='verified') and not live.owned and live.proto is None
        assert ('connect' in events)==any(x in ('idle','stopped') for x in states)
    print('PASS delayed release, resume before SETUP, busy, paused, input change and standby guards')
asyncio.run(resume_guard())

async def standby_guard():
    class Clock:
        @staticmethod
        async def sleep(_):pass
        @staticmethod
        async def to_thread(f,*a):return f(*a)
    real=air.asyncio
    air.asyncio=Clock
    idle=('wifi',34,'stopped')
    occupied=('wifi',34,'playing')
    standby=('standby',34,'stopped')
    switched=('aux',34,'stopped')
    edited=('wifi',35,'stopped')
    paused=('wifi',34,'paused')
    for queries,old,identity,restore,commands in [
        ([occupied,idle,idle,standby],34,True,True,1),
        ([idle,idle,standby],34,True,True,1),
        ([occupied]*3,34,True,True,0),
        ([idle,occupied],34,True,True,0),
        ([idle,edited],34,True,True,0),
        ([idle,switched],34,True,True,0),
        ([paused],34,True,True,0),
        ([idle],None,True,True,0),([idle],34,False,True,0),([idle],34,True,False,0)]:
        stream=iter(queries)
        sent=[]
        air.state=lambda host:next(stream)
        def device(ip,path,send=False):
            if not send:
                assert path=='settings:/deviceName'
                return {'type':'string_','string_':air.NAME if identity else 'unexpected'}
            assert path==air.SOURCE
            sent.append(True)
        air.kef=device
        live=air.Live('fixture',520)
        live.ip='fixture'
        live.woke_at=old
        assert await live.released_state(restore)==queries[-1]
        assert len(sent)==commands
    air.asyncio=real
    print('PASS standby on explicit close, settle lag, changed volume, source switch, ownership, handoff and playback guards')
asyncio.run(standby_guard())
