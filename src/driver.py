"""LSX Deck audio transport. stdin: 352-frame stereo blocks, stdout: pulls and status only."""
import asyncio, contextlib, os, sys, signal, time, select
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from air import Live, N, ZERO, FS, emit, state, resolve

PRESETS=(305,380,520)

def allowed(ms):
    return type(ms) is int and 305<=ms<=520 and ms%5==0

class Lead:
    """Adjust pull lead without renegotiating the fixed 520 ms receiver clock.
    Shortening waits before the next live pull. Lengthening fills the extra
    timeline with silent packets. Never play old track data a second time.
    """
    def __init__(self,initial,ceiling=520):
        self.initial=self.active=self.wanted=initial
        self.ceiling=ceiling
        self.held=False
        self.settled=True
    def __call__(self,t):
        if t<3:
            return max(0,min(1,(t-1.8)/1.2))*(self.ceiling-self.initial)/1000
        self.held=False
        if self.wanted>self.active:
            self.active=min(self.wanted,self.active+N*1000/FS)
            self.held=True
        else:
            self.active=self.wanted
        return (self.ceiling-self.active)/1000
    def change(self,ms):
        if not allowed(ms):raise ValueError("unexpected latency")
        if ms!=self.active:
            self.wanted=ms
            self.settled=False

class Pull:
    def __init__(self,session,warm,lead=None):
        self.lead=lead
        self.live=session
        self.warm=warm
        self.ready=False
        self.count=self.music=self.slow=0
        self.longest=0
        self.run=0
        self.parent_closed=False
    def __call__(self,pos,when):
        if self.live.stop:return None
        if not self.ready:
            if pos/FS<self.warm:return ZERO
            emit('ready')
            self.ready=True
        timing=self.lead
        if timing and timing.held:return ZERO
        if timing and not timing.settled:
            timing.settled=True
            emit('preset',ms=timing.active)
        # Tell the mixer how much previously queued audio is still due.
        behind=max(0,min(180,round((time.monotonic()-when)*1000)))
        suffix=f" {behind}" if behind>=8 else ""
        os.write(1,('?' + str(timing.active) + suffix + '\n').encode() if timing else b'?\n')
        length=len(ZERO)+(2 if timing else 0)
        out=bytearray()
        start=time.monotonic()
        while len(out)<length:
            if not select.select([0],[],[],.20)[0]:
                if self.live.stop:return None
                if time.monotonic()-start>.5:raise TimeoutError('host-unresponsive')
                continue
            buf=os.read(0,length-len(out))
            if not buf:
                self.parent_closed=True
                return None
            out.extend(buf)
        if time.monotonic()-start>.006:self.slow+=1
        if timing:
            timing.change(int.from_bytes(out[:2],"big"))
            del out[:2]
        self.count+=1
        if out!=ZERO:
            self.music+=1
            self.run+=1
            self.longest=max(self.longest,self.run)
        else:self.run=0
        if self.count%126==0:
            emit("traffic",audio=self.music,packets=self.count,retries=self.live.ctrl.retried,
                 late=self.live.blips,recovered=self.live.recovered,slow=self.slow,clock=self.live.clock.count)
        return bytes(out)
async def connect_checked(first,host,ms,stop,register):
    # A fresh lookup on every attempt. Once SETUP may have taken ownership,
    # do not issue an ambiguous second takeover or disturb another source.
    start=time.monotonic()
    a=first
    for attempt in (1,2,3):
        if stop.is_set():return a
        if attempt>1:
            a=Live(host,max(ms,520))
            register(a)
            emit("retry",attempt=attempt)
        try:
            await asyncio.wait_for(a.start(),min(13.,max(1.,26.-(time.monotonic()-start))))
            return a
        except Exception as exc:
            if stop.is_set():return a
            if (str(exc) in ('speaker-busy','wrong-device','lossless-unavailable')
                or getattr(a,'resuming',False) or a.owned or a.proto is not None or isinstance(exc,(PermissionError,ValueError))):
                raise
            if attempt==3 or time.monotonic()-start>23:raise RuntimeError('offline') from None
            with contextlib.suppress(Exception):await a.close(restore=False)
            try:
                await asyncio.wait_for(stop.wait(),.75*attempt)
                return a
            except asyncio.TimeoutError:pass
    return a
async def route(host,ms,steps=False,resume=False,woke_at=None):
    a=Live(host,max(ms,520))
    a.resuming=resume
    if resume and type(woke_at) is int and 0<=woke_at<=100:a.woke_at=woke_at
    loop=asyncio.get_running_loop()
    stop=asyncio.Event()
    def register(live):
        nonlocal a
        a=live
    interrupted=False
    def end(watchdog=False):
        nonlocal interrupted
        interrupted=watchdog
        stop.set()
        a.stop=True
    loop.add_signal_handler(signal.SIGINT,end,True)
    loop.add_signal_handler(signal.SIGTERM,end)
    handle=pull=None
    try:
        emit("connecting")
        await connect_checked(a,host,ms,stop,register)
        if a.stop or stop.is_set():return
        # Begin with a silent lead so a cold speaker can lock its playback clock.
        # Narrow the queue gradually while the source is still playing locally.
        ramp=Lead(ms,a.ms)
        a.release=ramp
        pull=Pull(a,5.2 if a.before[0]=='standby' else 3.6,ramp if steps else None)
        async def monitor():
            bad=0
            while not a.stop:
                await asyncio.sleep(3.1)
                if a.stop:break
                try:
                    src,vol,play=await asyncio.to_thread(state,a.ip)
                    emit("play-state",playing=(src=='wifi' and play=='playing'))
                    if src!='wifi' or play!='playing':bad+=1
                    else:bad=0
                    if src!='wifi' or play=='paused':
                        emit("lost",reason="source-changed");a.stop=True;break
                    if bad>=3:
                        emit("lost",reason="connection-lost");a.stop=True;break
                except Exception:pass
        handle=asyncio.create_task(monitor())
        await a.send(pull)
        emit("end",beats=pull.count,signal=pull.music,longest=pull.longest,slow=pull.slow,**a.stats)
    except (BrokenPipeError,ConnectionResetError):
        if not a.stop:
            with contextlib.suppress(OSError):emit("failure",reason="connection-lost")
    except Exception as ex:
        if not a.stop:
            key=str(ex)
            if a.proto is not None and a.beat is None:key='unconfirmed-setup'
            if key not in ('offline','speaker-busy','wrong-device','lossless-unavailable','source-changed','unconfirmed-setup','connection-lost','scheduler-late','host-unresponsive'):key=type(ex).__name__
            emit("failure",reason=key)
    finally:
        if handle:handle.cancel()
        with contextlib.suppress(Exception):
            # The parent may close its pipe just before SIGTERM is delivered.
            # A watchdog handoff must not send a previously sleeping speaker
            # back to standby while the replacement driver is connecting.
            closed=pull is not None and pull.parent_closed
            await a.close(restore=not interrupted and (stop.is_set() or closed))
if __name__=='__main__':
    from receiver import HOSTNAME as host
    if not host:emit('failure',reason='no-profile');sys.exit(64)
    delay=int(sys.argv[1])
    if not allowed(delay):sys.exit(64)
    woke_at=int(sys.argv[-1]) if len(sys.argv)>2 and sys.argv[-2]=='--woke-at' else None
    asyncio.run(route(host,delay,"--steps" in sys.argv,"--resume" in sys.argv,woke_at))
