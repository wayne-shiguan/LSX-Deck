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
