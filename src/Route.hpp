#pragma once
#include "Capture.hpp"
#include <sys/stat.h>
#include <signal.h>
#include <fcntl.h>
#include <mutex>
#include <unistd.h>

using Feed=std::shared_ptr<Audio::Capture>;
static NSString *const cloudID=@"com.netease.163music";
static NSString *const checkID=@"io.github.lsxdeck.LSXMarker";
static NSString *const resolveID=@"com.blackmagic-design.DaVinciResolve";

static NSString *niceTitle(NSString *key){
    if(!key.length)return @"未分流";
    if([key isEqual:@"*"])return @"全部声音";
    if([key isEqual:cloudID])return @"网易云音乐";
    if([key isEqual:checkID])return @"校验音源";
    if([key isEqual:resolveID])return @"DaVinci Resolve";
    return [NSRunningApplication runningApplicationsWithBundleIdentifier:key].firstObject.localizedName?:key;
}
static NSString *reasonTitle(NSString *code){
    if([code isEqual:@"no-profile"])return @"请先运行 tools/configure.py";
    if([code isEqual:@"speaker-busy"])return @"音箱正在使用中，请先停播或切回 Wi-Fi";
    if([code isEqual:@"wrong-device"])return @"找不到原来那对 LSX II";
    if([code isEqual:@"lossless-unavailable"])return @"KEF 未提供所需的无损格式";
    if([code isEqual:@"PermissionError"]||[code isEqual:@"gaierror"])return @"检查「本地网络」权限和音箱连接";
    if([code isEqual:@"host-unresponsive"]||[code isEqual:@"scheduler-late"])return @"音频处理超时，已回到原输出";
    if([code isEqual:@"connection-lost"])return @"无线连接中断，已回到原输出";
    return [NSString stringWithFormat:@"无法连接 KEF，请检查网络 · %@",code?:@"离线"];
}
@interface LSXLink:NSObject {
@public
    Feed feed;
    NSTask *child;
    NSString *source,*exclude,*status,*error;
    NSInteger ms;
    BOOL ended,ready,closing;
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
-(void)stop;
-(void)endSource;
-(void)applyVolume:(float)value;
-(void)event:(NSDictionary*)e;
-(BOOL)replace:(NSString*)newSource excluding:(NSString*)other;
@end

@implementation LSXLink
-(instancetype)initWithSource:(NSString*)sel skip:(NSString*)other delay:(NSInteger)delay gain:(float)gain {
    if((self=[super init])){
        source=sel;exclude=other;ms=delay;volume=gain;status=@"正在连接音箱…";
        interrupt=false;pulls=0;signalled=0;peak=0;
    }
    return self;
}
-(void)applyVolume:(float)value{
    volume=std::clamp(value,0.f,1.f);
    Feed a=std::atomic_load(&feed);
    if(a)a->q.gain=volume;
}
-(void)endSource{
    Feed a=std::atomic_exchange(&feed,Feed{});
    if(a){
        lastFeed=@{@"hz":@(a->rate),@"callbacks":@(a->calls.load()),@"input":@(a->frames.load()),
          @"signal":@(a->signalFrames.load()),@"holes":@(a->q.holes.load()),@"backlog":@(a->q.backlog.load()),
          @"errors":@(a->bad.load()),@"trims":@(a->q.trims.load()),@"over":@(a->q.overruns.load()),@"bindings":@(a->linked.count)};
        a->stop();
    }
    ready=NO;
}
-(BOOL)replace:(NSString*)newSource excluding:(NSString*)other{
    if(closing||ended)return NO;
    [self endSource];
    source=newSource;exclude=other;
    auto a=std::make_shared<Audio::Capture>();
    NSString *problem=a->open(source,nil,exclude);
    if(problem){error=problem;[self stop];return NO;}
    a->q.gain=volume;
    std::atomic_store(&feed,a);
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
    if([kind isEqual:@"connected"])status=@"正在同步，声音暂留原处…";
    else if([kind isEqual:@"ready"]){[self replace:source excluding:exclude];return;}
    else if([kind isEqual:@"traffic"]){stats=e;return;}
    else if([kind isEqual:@"lost"]||[kind isEqual:@"failure"]){error=reasonTitle(e[@"reason"]?:@"connection-lost");[self stop];return;}
    if(changed)changed();
}
-(BOOL)launch {
    NSString *res=NSBundle.mainBundle.resourcePath;
    NSString *python=[res stringByAppendingPathComponent:@"Runtime/bin/python3.12"];
    NSString *sender=[res stringByAppendingPathComponent:@"driver.py"];
    if(![NSFileManager.defaultManager isExecutableFileAtPath:python]){error=@"无线组件缺失";return NO;}
    child=[NSTask new];child.executableURL=[NSURL fileURLWithPath:python];
    child.arguments=@[@"-I",@"-B",@"-u",sender,[@(ms) stringValue]];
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
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE,0),^{
        @autoreleasepool {
            FILE *stream=fdopen(inp,"r");
            char line[4096];uint16_t buffer[352*2];
            while(stream&&fgets(line,sizeof(line),stream)){
                if(line[0]=='?'){
                    if(self->interrupt.load()||outp<0){break;}
                    Feed cap=std::atomic_load(&self->feed);
                    if(cap){
                        cap->q.packet(buffer);
                        int level=cap->q.meter.load();
                        if(level>0)self->signalled++;
                        int before=self->peak.load();
                        if(level>before)self->peak=level;
                    }else memset(buffer,0,sizeof(buffer));
                    ssize_t sent=0;
                    while(sent<sizeof(buffer)){
                        auto n=write(outp,((char*)buffer)+sent,sizeof(buffer)-sent);
                        if(n<0&&errno==EINTR)continue;
                        if(n<=0)break;
                        sent+=n;
                    }
                    if(sent!=sizeof(buffer))break;
                    self->pulls++;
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
            [self->child waitUntilExit];
            dispatch_async(dispatch_get_main_queue(),^{
                if(!self->closing&&!self->error)self->error=@"连接已结束，请检查音箱或本地网络";
                [self endSource];
                self->ended=YES;
                if(self->completed)self->completed();
            });
        }
    });
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,26*NSEC_PER_SEC),dispatch_get_main_queue(),^{
        if(!self->ready&&!self->closing&&!self->ended){self->error=@"连接超时，请检查本地网络权限";[self stop];}
    });
    return YES;
}
-(void)stop {
    if(closing||ended)return;
    closing=YES;
    interrupt=true;
    [self endSource];
    status=@"已恢复原输出，正在断开…";
    if(child.running)[child terminate];
    if(changed)changed();
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,10*NSEC_PER_SEC),dispatch_get_main_queue(),^{
        if(!self->ended&&self->child.running){[self->child interrupt];}
    });
}
@end
