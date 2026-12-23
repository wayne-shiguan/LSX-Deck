#pragma once
#include "Route.hpp"

@interface Verifier : NSObject {
    NSString *dir;
    NSString *kind;
    LSXLink *link;
    Feed probe;
    NSTimer *ticker;
    int tick,phase,wait,switchStart;
    NSMutableArray *leads;
    int delay;
    NSString *initial;
}
-(void)run:(NSString*)identifier type:(NSString*)method latency:(int)value;
@end

@implementation Verifier
-(NSString*)path:(NSString*)s{return [dir stringByAppendingPathComponent:s];}
-(BOOL)got:(NSString*)s{return [NSFileManager.defaultManager fileExistsAtPath:[self path:s]];}
-(void)note:(NSString*)s obj:(id)data{
    NSData *d=[NSJSONSerialization dataWithJSONObject:data options:0 error:nil];
    [d writeToFile:[self path:s] atomically:YES];
}
-(void)finish:(NSString*)problem{
    if(phase>=8)return;phase=8;
    [ticker invalidate];ticker=nil;
    if(probe){probe->stop();probe.reset();}
    if(link&&!link->ended)[link stop];
    [self note:@"completed" obj:@{@"error":problem?:@"",@"after":link?link->lastEvent?:@{}:@{},@"feed":link?link->lastFeed?:@{}:@{},@"sent":link?link->stats?:@{}:@{},@"sameOutput":@([initial isEqual:Audio::uid(Audio::defaultOutput())])}];
    [NSApp terminate:nil];
}
-(void)run:(NSString*)identifier type:(NSString*)method latency:(int)value {
    if([identifier rangeOfString:@"^[0-9a-f]{32}$" options:NSRegularExpressionSearch].length!=32||value<30||value>900)exit(65);
    dir=[@"/private/tmp/lsxcheck-" stringByAppendingString:identifier];
    struct stat st;if(lstat(dir.fileSystemRepresentation,&st)!=0||!S_ISDIR(st.st_mode)||st.st_uid!=getuid()||(st.st_mode&0077))exit(65);
    kind=method;delay=value;initial=Audio::uid(Audio::defaultOutput());
    tick=phase=0;
    [self note:@"launched" obj:@{@"ok":@YES}];
    ticker=[NSTimer scheduledTimerWithTimeInterval:.06 target:self selector:@selector(check) userInfo:nil repeats:YES];
}
-(void)check{
    tick++;
    if([self got:@"exit"]||tick>1550){
        if(link&&!link->ended){[link stop];return;}
        [self finish:@"停止检查"];return;
    }
    if(phase==0){
        if(![self got:@"source"])return;
        auto p=Audio::processes();auto list=[NSMutableOrderedSet<NSNumber*> new];
        Audio::members(checkID,p,list);
        if(!list.count){
            if(tick>65)[self finish:@"没有找到校验进程"];return;
        }
        probe=std::make_shared<Audio::Capture>();
        auto problem=probe->open(checkID,nil,nil,false);
        if(problem){[self finish:problem];return;}
        [self note:@"configured" obj:@{@"n":@(probe->linked.count),@"hz":@(probe->rate)}];
        phase=1;wait=tick;return;
    }
    if(phase==1){
        if(probe->calls.load()<12||tick-wait<12)return;
        [self note:@"access" obj:@{@"reads":@(probe->calls.load()),@"frames":@(probe->frames.load()),@"errors":@(probe->bad.load()),@"rate":@(probe->rate),@"signals":@(probe->signalFrames.load())}];
        probe->stop();probe.reset();
        probe=std::make_shared<Audio::Capture>();
        auto problem=probe->open(cloudID,nil,nil,true);
        [self note:@"cloud" obj:@{@"problem":problem?:@"",@"n":@(probe->linked.count),@"rate":@(probe->rate)}];
        phase=2;wait=tick;return;
    }
    if(phase==2){
        if(tick-wait<10)return;
        [self note:@"cloudtest" obj:@{@"calls":@(probe->calls.load()),@"rate":@(probe->rate),@"errors":@(probe->bad.load())}];
        probe->stop();probe.reset();
        if([kind isEqual:@"--check"]){[self finish:nil];return;}
        if([kind isEqual:@"--check-local"]){
            probe=std::make_shared<Audio::Capture>();
            auto problem=probe->open(checkID,initial);
            if(problem){[self finish:problem];return;}
            phase=5;wait=tick;return;
        }
        BOOL presets=[kind isEqual:@"--check-presets"]&&delay==305;
        if(!presets&&![kind isEqual:@"--check-air"]){[self finish:@"无效测试"];return;}
        if(presets)leads=[NSMutableArray new];
        link=[[LSXLink alloc] initWithSource:checkID skip:nil delay:delay gain:presets?.27f:1.f];
        __weak Verifier *weakSelf=self;
        link->completed=^{Verifier *v=weakSelf;if(v)[v finish:v->link->error];};
        if(![link launch]){[self finish:link->error];return;}
        phase=3;return;
    }
    if(phase==3){
        if(!link->ready)return;
        auto a=std::atomic_load(&link->feed);
        if(!a||a->frames.load()<a->rate*.55)return;
        [self note:@"active" obj:@{@"routing":@YES,@"binding":@(a->linked.count),@"errors":@(a->bad.load()),@"hz":@(a->rate),@"block":@(a->q.inBlock.load())}];
        phase=4;wait=tick;return;
    }
    if(phase==4){
        if(leads){
            if(!switchStart&&[self got:@"play"])switchStart=tick;
            if(switchStart){
                int t=tick-switchStart;
                if(t==10)link->targetMs=520;
                if(t==25)link->targetMs=275;
                if(t==47)link->targetMs=305;
                NSNumber *applied=@(link->actualMs.load());
                if(![leads.lastObject isEqual:applied])[leads addObject:applied];
            }
        }
        if([self got:@"stop"]||tick-wait>215){
            auto cap=std::atomic_load(&link->feed);
            if(cap)[self note:@"transport" obj:@{@"leads":leads?:@[],@"packets":@(link->pulls.load()),@"signalpackets":@(link->signalled.load()),@"peak":@(link->peak.load()),@"frames":@(cap->frames.load()),@"signal":@(cap->signalFrames.load()),@"holes":@(cap->q.holes.load()),@"ms":@(cap->q.backlog.load()),@"trims":@(cap->q.trims.load()),@"overruns":@(cap->q.overruns.load())}];
            [link stop];phase=6;
        }
        return;
    }
    if(phase==5){
        if(tick-wait<20)return;
        [self note:@"localtest" obj:@{@"calls":@(probe->calls.load()),@"frames":@(probe->frames.load()),@"bad":@(probe->bad.load()),@"hz":@(probe->rate),@"binding":@(probe->linked.count)}];
        [self finish:nil];return;
    }
}
@end
