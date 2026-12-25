#pragma once
#include "Bus.hpp"
#include "BufferPresets.hpp"
#include <sys/stat.h>
#include <signal.h>
#include <fcntl.h>
#include <mutex>
#include <unistd.h>


static NSString *const cloudID=@"com.netease.163music";
static NSString *const checkID=@"io.github.lsxdeck.LSXMarker";
static NSString *const resolveID=@"com.blackmagic-design.DaVinciResolve";

static NSString *niceTitle(NSString *key){
    if(!key.length)return @"未分流";
    if([key isEqual:@"*"])return @"全部声音";
    if([key isEqual:cloudID])return @"网易云音乐";
    if([key isEqual:@"com.apple.Music"])return @"Apple Music";
    if([key isEqual:checkID])return @"校验音源";
    if([key isEqual:resolveID])return @"DaVinci Resolve";
    return [NSRunningApplication runningApplicationsWithBundleIdentifier:key].firstObject.localizedName?:key;
}
static NSString *reasonTitle(NSString *code){
    if([code isEqual:@"no-profile"])return @"请先运行 tools/configure.py";
    if([code isEqual:@"source-changed"])return @"音箱已切换输入或待机，分流已停止";
    if([code isEqual:@"unconfirmed-setup"])return @"音箱未确认连接，请检查后再开启";
    if([code isEqual:@"helper-error"])return @"无线组件未完成连接，请检查音箱和网络";
    if([code isEqual:@"helper-exit"])return @"无线发送进程已退出，请重新开启";
    if([code isEqual:@"speaker-busy"])return @"音箱正在使用中，请先停播或切回 Wi-Fi";
    if([code isEqual:@"wrong-device"])return @"找不到原来那对 LSX II";
    if([code isEqual:@"lossless-unavailable"])return @"KEF 未提供所需的无损格式";
    if([code isEqual:@"PermissionError"]||[code isEqual:@"gaierror"]||[code isEqual:@"URLError"]||[code isEqual:@"offline"])return @"检查「本地网络」权限和音箱连接";
    if([code isEqual:@"host-unresponsive"]||[code isEqual:@"scheduler-late"])return @"音频处理超时，已回到原输出";
    if([code isEqual:@"connection-lost"])return @"无线连接中断，已回到原输出";
    return [NSString stringWithFormat:@"无法连接 KEF，请检查网络 · %@",code?:@"离线"];
}
@interface LSXLink:NSObject {
@public
    Feed feed;
    Bank bank;
    Mixer mixer;
    Bridge bridge,forecast;
    std::atomic<int> targetMs,actualMs;
    NSArray<NSString*> *wanted,*excluded,*openedExclusions;
    NSDictionary<NSString*,NSNumber*> *levels;
    BOOL playing;
    NSTask *child;
    NSString *source,*exclude,*status,*error;
    NSInteger ms;
    BOOL ended,ready,closing,opening,recovering;
    NSString *fault;
    NSNumber *wokeAt;
    Recovery::Budget retries;
    double nextRebind;
    unsigned rapidRebinds;
    NSUInteger epoch;
    uint64_t lastCount;
    int frozen;
    id activity;
    std::atomic<bool> interrupt;
    std::atomic<uint64_t> pulls,signalled;
    std::atomic<int> peak;
    float volume;
    NSDictionary *stats,*lastEvent,*lastFeed;
    void (^changed)(void);
    void (^completed)(void);
}
-(instancetype)initWithSource:(NSString*)sel skip:(NSString*)other delay:(NSInteger)delay gain:(float)gain;
-(BOOL)launch;
-(BOOL)configure:(NSArray<NSString*>*)inputs skip:(NSArray<NSString*>*)omit levels:(NSDictionary*)gains force:(BOOL)force;
-(void)stop;
-(void)endSource;
-(void)finishAttempt;
-(void)watchSender;
-(void)refreshCapture;
-(void)beginSource;
-(void)applyVolume:(float)value;
-(void)event:(NSDictionary*)e;
-(BOOL)replace:(NSString*)newSource excluding:(NSString*)other;
@end

@implementation LSXLink
-(instancetype)initWithSource:(NSString*)sel skip:(NSString*)other delay:(NSInteger)delay gain:(float)gain {
    if((self=[super init])){
        source=sel;exclude=other;ms=delay;targetMs=(int)ms;actualMs=(int)ms;volume=gain;mixer.master=gain;
        wanted=@[sel];excluded=other?@[other]:@[];levels=@{};
        status=@"正在连接音箱…";
        interrupt=false;pulls=0;signalled=0;peak=0;
    }
    return self;
}
-(void)applyVolume:(float)value{
    volume=std::clamp(value,0.f,1.f);
    mixer.master=volume;
}
-(void)endSource{
    Bank gone=std::atomic_exchange(&bank,Bank{});
    Feed a=std::atomic_exchange(&feed,Feed{});
    if(a){
        lastFeed=@{@"hz":@(a->rate),@"callbacks":@(a->calls.load()),@"input":@(a->frames.load()),
          @"signal":@(a->signalFrames.load()),@"holes":@(a->q.holes.load()),@"backlog":@(a->q.backlog.load()),
          @"errors":@(a->bad.load()),@"trims":@(a->q.trims.load()),@"over":@(a->q.overruns.load()),@"bindings":@(a->linked.count)};
    }
    if(gone)for(auto &f:gone->tracks)f->stop();
    ready=NO;
}
// Starting a new Core Audio tap may wait for the system permission sheet.
// Leave the UI and the AirPlay pull loop responsive. Only publish a fully
// started set of taps if the user still wants this exact route.
-(void)beginSource{
    if(ready||closing||ended||opening||!wanted.count)return;
    NSArray *inputs=[wanted copy], *omit=[excluded copy];
    opening=YES;
    status=@"正在接入 Mac 音频…";
    if(changed)changed();
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,1500*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        if(self->opening&&!self->closing&&!self->ended){
            self->status=@"等待 Mac 音频 · 请查看系统提示";
            if(self->changed)self->changed();
        }
    });
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        @autoreleasepool{
            auto prepared=std::make_shared<MixInputs>();
            NSString *problem=nil;
            for(NSString *key in inputs){
                if(self->interrupt.load())break;
                auto f=std::make_shared<Audio::Capture>();
#ifdef LSX_STARTUP_TEST
                problem=simulateOpen(f,key);
#else
                problem=f->open(key,nil,omit.firstObject,false,omit);
#endif
                if(problem)break;
                prepared->tracks.push_back(f);
            }
            dispatch_async(dispatch_get_main_queue(),^{
                self->opening=NO;
                if(self->closing||self->ended||self->interrupt.load())return;
                if(![self->wanted isEqual:inputs]||![self->excluded isEqual:omit]){
                    for(auto &f:prepared->tracks)f->stop();
                    [self beginSource];
                    return;
                }
                if(problem||prepared->tracks.size()!=inputs.count){
                    self->error=problem?:@"系统音频启动未完成";
                    [self stop];return;
                }
                for(auto &f:prepared->tracks){
                    NSNumber *level=self->levels[f->bundle];
                    f->q.gain=level?std::clamp(level.floatValue,0.f,1.f):1.f;
                }
                self->openedExclusions=omit;
                std::atomic_store(&self->bank,prepared);
                std::atomic_store(&self->feed,prepared->tracks.front());
                self->ready=YES;
                self->retries.flowing(NSProcessInfo.processInfo.systemUptime);
                self->status=@"已连接";
                if(self->changed)self->changed();
            });
        }
    });
}
-(BOOL)replace:(NSString*)newSource excluding:(NSString*)other{
    return [self configure:@[newSource] skip:other?@[other]:@[] levels:levels force:YES];
}
-(BOOL)configure:(NSArray<NSString*>*)inputs skip:(NSArray<NSString*>*)omit levels:(NSDictionary*)gains force:(BOOL)force{
    if(closing||ended||!inputs.count)return NO;
    wanted=[inputs copy];excluded=[omit copy];levels=[gains copy];source=wanted.firstObject;exclude=excluded.firstObject;
    if(!ready&&!force)return YES;
    Bank prior=std::atomic_load(&bank);
    if(force||(prior&&prior->tracks.size()&&prior->tracks.front()->global!=[source isEqual:@"*"])
       ||([source isEqual:@"*"]&&![excluded isEqual:openedExclusions])){
        [self endSource];prior={};
    }
    auto newer=std::make_shared<MixInputs>();
    for(NSString *key in wanted){
        Feed a=prior?prior->find(key):Feed{};
        if(!a){
            a=std::make_shared<Audio::Capture>();
            NSString *problem=a->open(key,nil,exclude,false,excluded);
            if(problem){error=problem;[self stop];return NO;}
        }
        NSNumber *g=levels[key];
        a->q.gain=g?std::clamp(g.floatValue,0.f,1.f):1.f;
        newer->tracks.push_back(a);
    }
    openedExclusions=excluded;
    std::atomic_store(&bank,newer);
    std::atomic_store(&feed,newer->tracks.front());
    if(prior)for(auto &f:prior->tracks)if(!newer->find(f->bundle))f->stop();
    ready=YES;
    status=@"已连接";
    if(changed)changed();
    return YES;
}
-(void)event:(NSDictionary*)e {
    if(ended)return;
    NSString *kind=e[@"event"];
    if([kind isEqual:@"end"]){stats=e;return;}
    if([kind isEqual:@"after"]){lastEvent=e;return;}
    if(closing)return;
    if([kind isEqual:@"waking"])status=@"正在唤醒音箱…";
    else if([kind isEqual:@"retry"])status=[NSString stringWithFormat:@"正在重连 · 第 %@ 次",e[@"attempt"]];
    else if([kind isEqual:@"connected"]){
        playing=!recovering;status=@"正在同步…";
        id value=e[@"woke_at"];
        wokeAt=[value isKindOfClass:NSNumber.class]&&[value intValue]>=0&&[value intValue]<=100?value:nil;
    }
    else if([kind isEqual:@"ready"]){
        if(recovering){
            recovering=NO;playing=YES;status=@"已恢复连接";fault=nil;
            lastCount=pulls.load();frozen=0;
            retries.flowing(NSProcessInfo.processInfo.systemUptime);
            Recovery::note("restored",nil,retries.attempts,lastCount);
            if(changed)changed();
        }
        [self beginSource];return;
    }
    else if([kind isEqual:@"preset"]){return;}
    else if([kind isEqual:@"traffic"]){stats=e;return;}
    else if([kind isEqual:@"play-state"]){playing=!recovering&&[e[@"playing"] boolValue];return;}
    else if([kind isEqual:@"lost"]||[kind isEqual:@"failure"]){
        // Wait for the old process to relinquish its sockets before retrying.
        fault=Recovery::reason(e[@"reason"]);
        playing=NO;status=@"音箱连接中断";
        Recovery::note("interrupted",fault,retries.attempts,pulls.load());
    }
    if(changed)changed();
}
-(BOOL)launch {
    NSString *res=NSBundle.mainBundle.resourcePath;
#ifdef LSX_PIPE_TEST
    NSString *python=NSBundle.mainBundle.executablePath; // isolated child fixture
#else
    NSString *python=[res stringByAppendingPathComponent:@"Runtime/bin/python3.12"];
#endif
    NSString *sender=[res stringByAppendingPathComponent:@"driver.py"];
    if(![NSFileManager.defaultManager isExecutableFileAtPath:python]){error=@"无线组件缺失";return NO;}
    child=[NSTask new];child.executableURL=[NSURL fileURLWithPath:python];
    int startMs=targetMs.load();
    if(!BufferPresets::allowed(startMs)){error=@"无线缓冲档位无效";return NO;}
    BOOL isResume=recovering;
    child.arguments=isResume?@[@"-I",@"-B",@"-u",sender,@(startMs).stringValue,@"--steps",@"--resume"]:
                             @[@"-I",@"-B",@"-u",sender,@(startMs).stringValue,@"--steps"];
    if(isResume&&wokeAt)
        child.arguments=[child.arguments arrayByAddingObjectsFromArray:@[@"--woke-at",wokeAt.stringValue]];
    child.currentDirectoryURL=[NSURL fileURLWithPath:res];
    child.environment=@{@"HOME":NSHomeDirectory(),@"PATH":@"/usr/bin:/bin", @"LANG":@"en_US.UTF-8",@"TMPDIR":NSTemporaryDirectory()};
    NSPipe *up=[NSPipe pipe],*down=[NSPipe pipe];
    child.standardInput=up;child.standardOutput=down;child.standardError=NSFileHandle.fileHandleWithNullDevice;
    NSError *failure=nil;
    if(![child launchAndReturnError:&failure]){error=@"启动无线组件失败";return NO;}
    NSFileHandle *tx=up.fileHandleForWriting,*rx=down.fileHandleForReading;
    int inp=dup(rx.fileDescriptor),outp=dup(tx.fileDescriptor);
    [tx closeFile];[rx closeFile];
    if(inp<0||outp<0){
        if(inp>=0)close(inp);if(outp>=0)close(outp);
        [child terminate];error=@"系统音频管道不可用";return NO;
    }
    fcntl(inp,F_SETFD,FD_CLOEXEC);fcntl(outp,F_SETFD,FD_CLOEXEC);
    fcntl(outp,F_SETNOSIGPIPE,1);
    if(!activity)activity=[NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep reason:@"AirPlay audio"];
    const auto token=++epoch;
    NSTask *attempt=child;
    fault=nil;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE,0),^{
        @autoreleasepool {
            FILE *stream=fdopen(inp,"r");
            char line[4096];uint16_t wire[352*2+1];uint16_t *buffer=wire+1;
            int applied=startMs;
            bool clear=isResume;
            self->actualMs.store(applied);
            while(stream&&fgets(line,sizeof(line),stream)){
                if(line[0]=='?'){
                    if(self->interrupt.load()||outp<0){break;}
                    int current=atoi(line+1);
                    if(!BufferPresets::allowed(current))break;
                    const char *space=strchr(line,' ');
                    int debt=space?std::clamp(atoi(space+1),0,180):0;
                    int desired=self->targetMs.load();
                    if(!BufferPresets::allowed(desired))break;
                    wire[0]=htons((uint16_t)desired);
                    Bank positions=std::atomic_load(&self->bank);
                    if(clear&&positions){
                        for(auto &input:positions->tracks)input->q.discardBuffered();
                        self->mixer.previous=0.f;
                        clear=false;
                    }
                    if(applied!=current){
                        // A later pull has several extra packets in the input queues.
                        // Start at today's live edge. Reset only consumer-owned state.
                        if(positions)for(auto &input:positions->tracks){
                            input->q.started=false;input->q.errorAvg=0;
                        }
                        applied=current;self->actualMs.store(current);
                    }
                    StereoReadout lr;
                    if(positions){
                        lr=self->mixer.packet(positions,buffer,desired!=current,debt);
                        int level=(int)std::lround(std::max(lr.l,lr.r)*10000);
                        if(level>0)self->signalled++;
                        int before=self->peak.load();
                        if(level>before)self->peak=level;
                    }else memset(buffer,0,352*4);
                    size_t length=352*4+2;
                    char *start=(char*)wire;
                    size_t sent=0;
                    while(sent<length){
                        auto n=write(outp,start+sent,length-sent);
                        if(n<0&&errno==EINTR)continue;
                        if(n<=0)break;
                        sent+=n;
                    }
                    if(sent!=length)break;
                    uint32_t t=deckTime();self->bridge.push(lr,t);
                    self->forecast.push(lr,t+current+34);self->pulls++;
                    continue;
                }
                @autoreleasepool {
                    NSData *b=[NSData dataWithBytes:line length:strlen(line)];
                    NSDictionary *event=[NSJSONSerialization JSONObjectWithData:b options:0 error:nil];
                    if([event isKindOfClass:[NSDictionary class]])dispatch_async(dispatch_get_main_queue(),^{[self event:event];});
                }
            }
            if(outp>=0)close(outp);
            if(stream){
                while(fgets(line,sizeof(line),stream)){
                    @autoreleasepool {
                        NSData *b=[NSData dataWithBytes:line length:strlen(line)];
                        NSDictionary *event=[NSJSONSerialization JSONObjectWithData:b options:0 error:nil];
                        if([event isKindOfClass:[NSDictionary class]])dispatch_async(dispatch_get_main_queue(),^{[self event:event];});
                    }
                }
                fclose(stream);
            }else close(inp);
            [attempt waitUntilExit];
            dispatch_async(dispatch_get_main_queue(),^{
                if(token!=self->epoch||attempt!=self->child)return;
                self->child=nil;
                [self finishAttempt];
            });
        }
    });
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,38*NSEC_PER_SEC),dispatch_get_main_queue(),^{
        if(token==self->epoch&&(!self->ready||self->recovering)&&!self->opening&&!self->closing&&!self->ended){
            self->error=@"连接超时，请检查本地网络权限";[self stop];
        }
    });
    return YES;
}
-(void)finishAttempt{
    if(ended)return;
    ++epoch;
    if(!closing&&!error){
        NSString *reason=fault?:@"helper-exit";
        unsigned wait=ready&&Recovery::transient(reason)?retries.wait(NSProcessInfo.processInfo.systemUptime):0;
        if(wait){
            recovering=YES;playing=NO;
            status=[NSString stringWithFormat:@"正在重连音箱 · %u/3",retries.attempts];
            Recovery::note("retry",reason,retries.attempts,pulls.load());
            auto token=epoch;
            if(changed)changed();
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,wait*NSEC_PER_SEC),dispatch_get_main_queue(),^{
                if(token!=self->epoch||self->ended||self->closing||self->child)return;
                if(![self launch]){
                    self->child=nil;
                    [self finishAttempt];
                }
            });
            return;
        }
        error=reasonTitle(reason);
        Recovery::note("stopped",reason,retries.attempts,pulls.load());
    }
    [self endSource];ended=YES;recovering=NO;playing=NO;
    if(activity){[NSProcessInfo.processInfo endActivity:activity];activity=nil;}
    if(completed)completed();
}
-(void)watchSender{
    if(!ready||closing||ended||recovering||!child.running||fault.length)return;
    uint64_t count=pulls.load();
    frozen=count==lastCount?frozen+1:0;lastCount=count;
    if(frozen>=8){
        frozen=0;fault=@"host-unresponsive";playing=NO;
        Recovery::note("watchdog",fault,retries.attempts,count);
        [child interrupt];
    }
}
-(void)refreshCapture{
    if(!ready||opening||closing||ended||recovering)return;
    double now=NSProcessInfo.processInfo.systemUptime;
    if(now<nextRebind)return;
    if(now-nextRebind>90.)rapidRebinds=0;
    // Some processes leave an idle output open. Do not repeatedly take
    // down every tap when a stalled input cannot yet produce more frames.
    rapidRebinds=std::min(rapidRebinds+1,4u);
    nextRebind=now+(rapidRebinds==1?6.:rapidRebinds==2?15.:60.);
    Recovery::note("rebind",@"stalled-input",rapidRebinds,pulls.load());
    [self endSource];[self beginSource];
}
-(void)stop {
    if(closing||ended)return;
    closing=YES;
    interrupt=true;
    [self endSource];
    status=@"已恢复原输出，正在断开…";
    if(!child){
        dispatch_async(dispatch_get_main_queue(),^{[self finishAttempt];});
        return;
    }
    if(child.running)[child terminate];
    if(changed)changed();
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,10*NSEC_PER_SEC),dispatch_get_main_queue(),^{
        if(!self->ended&&self->child.running){[self->child interrupt];}
    });
}
@end
