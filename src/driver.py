"""LSX Deck audio transport. stdin: 352-frame stereo blocks, stdout: pulls and status only."""
import asyncio, contextlib, os, sys, signal, time, select
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from air import Live, N, ZERO, FS, emit, state, resolve

class Pull:
    def __init__(self,session,warm):
        self.live=session
        self.warm=warm
        self.ready=False
        self.count=self.music=self.slow=0
        self.longest=0
        self.run=0
        self.drop=False
    def __call__(self,pos,when):
        if self.live.stop:return None
        if not self.ready:
            if pos/FS<self.warm:return ZERO
            emit('ready')
            self.ready=True
        os.write(1,b'?\n')
        out=bytearray()
        start=time.monotonic()
        while len(out)<len(ZERO):
            if not select.select([0],[],[],.20)[0]:
                if self.live.stop:return None
                if time.monotonic()-start>.5:raise TimeoutError('host-unresponsive')
                continue
            buf=os.read(0,len(ZERO)-len(out))
            if not buf:return None
            out.extend(buf)
        if time.monotonic()-start>.006:self.slow+=1
        self.count+=1
        if out!=ZERO:
            self.music+=1
            self.run+=1
            self.longest=max(self.longest,self.run)
        else:self.run=0
        if self.count%126==0:
            emit("traffic",audio=self.music,packets=self.count,retries=self.live.ctrl.retried,
                 late=self.live.blips,slow=self.slow,clock=self.live.clock.count)
        return bytes(out)
async def route(host,ms):
    a=Live(host,max(ms,520))
    loop=asyncio.get_running_loop()
    def end():a.stop=True
    for sig in (signal.SIGINT,signal.SIGTERM):loop.add_signal_handler(sig,end)
    handle=None
    try:
        emit("connecting")
        await asyncio.wait_for(a.start(),14)
        if a.stop:return
        # Begin with a silent lead so a cold speaker can lock its playback clock.
        # Narrow the queue gradually while the source is still playing locally.
        a.release=lambda t:max(0,min(1,(t-1.8)/1.2))*(a.ms-ms)/1000
        pull=Pull(a,5.2 if a.before[0]=='standby' else 3.6)
        async def monitor():
            bad=0
            while not a.stop:
                await asyncio.sleep(3.1)
                if a.stop:break
                try:
                    src,vol,play=await asyncio.to_thread(state,a.ip)
                    if src!='wifi' or play!='playing':bad+=1
                    else:bad=0
                    if src not in ('wifi','standby') or bad>=2:
                        emit("lost");a.stop=True;break
                except Exception:pass
        handle=asyncio.create_task(monitor())
        await a.send(pull)
        emit("end",beats=pull.count,signal=pull.music,longest=pull.longest,slow=pull.slow,**a.stats)
    except (BrokenPipeError,ConnectionResetError):pass
    except Exception as ex:
        if not a.stop:
            key=str(ex)
            if key not in ('speaker-busy','wrong-device','lossless-unavailable','connection-lost','scheduler-late','host-unresponsive'):key=type(ex).__name__
            emit("failure",reason=key)
    finally:
        if handle:handle.cancel()
        with contextlib.suppress(Exception):
            await a.close(restore=True)
if __name__=='__main__':
    from receiver import HOSTNAME as host
    if not host:emit('failure',reason='no-profile');sys.exit(64)
    delay=int(sys.argv[1])
    if not 20<=delay<=1000:sys.exit(64)
    asyncio.run(route(host,delay))
