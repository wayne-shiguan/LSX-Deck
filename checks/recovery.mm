// Simulate the driver lifecycle. No process, network, audio tap or permission request.
#include "../src/Bus.hpp"
#include <cstdio>
#include <cassert>
static NSString *simulateOpen(const Feed &f,NSString *key){f->bundle=key;return nil;}
#define LSX_STARTUP_TEST 1
#include "../src/Route.hpp"
@interface RestartProbe:LSXLink{
@public unsigned launches;
}
@end
@implementation RestartProbe
-(BOOL)launch{
    ++launches;
    assert(ready&&recovering&&!closing&&!ended&&bank);
    fault=nil;
    [self event:@{@"event":@"connected"}];assert(!playing);
    [self event:@{@"event":@"ready"}];assert(ready&&playing&&!recovering);
    return YES;
}
@end
static RestartProbe *session(){
    auto *s=[[RestartProbe alloc]initWithSource:@"player" skip:nil delay:380 gain:1];
    s->bank=std::make_shared<MixInputs>();
    s->feed=std::make_shared<Audio::Capture>();
    s->bank->tracks.push_back(s->feed);
    s->feed->bundle=@"player";s->ready=s->playing=YES;
    return s;
}
static void drop(LSXLink *s,NSString *code){
    if(code)[s event:@{@"event":@"failure",@"reason":code}];
    [s finishAttempt];
}
int main(){@autoreleasepool{
    assert([Recovery::reason(@"unknown string") isEqual:@"helper-error"]);
    assert([Recovery::reason(NSNull.null) isEqual:@"helper-error"]);
    assert([Recovery::reason(@"no-profile") isEqual:@"no-profile"]);
    Recovery::Progress p;
    for(int i=0;i<3600;i++)assert(!p.stalled(0,false));
    for(int i=0;i<5;++i)assert(!p.stalled(0,true));
    assert(!p.stalled(512,true));
    for(int i=0;i<5;++i)assert(!p.stalled(512,true));
    assert(p.stalled(512,true)&&!p.stalled(512,false));
    Recovery::Budget cooldown;
    cooldown.flowing(1);assert(cooldown.wait(2)==1&&cooldown.wait(5)==3&&cooldown.wait(8)==7&&!cooldown.wait(13));
    cooldown.flowing(20);assert(cooldown.wait(111)==1);
    for(NSString *reason in @[@"source-changed",@"wrong-device",@"speaker-busy",@"PermissionError",@"unconfirmed-setup",@"lossless-unavailable"]){
        auto *s=session();drop(s,reason);
        assert(s->ended&&s->error&&!s->bank&&!s->recovering&&!s->launches);
    }
    auto *resume=session(),*cancel=session(),*exited=session(),*fresh=session();
    Bank hold=resume->bank;
    drop(resume,@"scheduler-late");drop(cancel,@"connection-lost");drop(exited,nil);
    assert(resume->recovering&&resume->bank==hold&&resume->ready&&!resume->ended&&!resume->error);
    [cancel stop];
    [fresh refreshCapture];
    auto *failed=session();failed->retries.attempts=3;drop(failed,@"host-unresponsive");
    assert(failed->ended&&failed->error&&!failed->bank);
    auto *denied=session();denied->ready=NO;drop(denied,@"offline");assert(denied->ended);
    NSDate *until=[NSDate dateWithTimeIntervalSinceNow:4.];
    while((!resume->launches||!exited->launches||!cancel->ended||!fresh->ready)&&until.timeIntervalSinceNow>0)
        [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.02]];
    assert(cancel->ended&&!cancel->launches&&!cancel->bank);
    assert(resume->launches==1&&resume->playing&&resume->bank==hold&&resume->retries.attempts==1);
    assert(exited->launches==1&&exited->ready&&!exited->recovering);
    assert(fresh->ready&&fresh->bank&&!fresh->launches);
    auto rebound=fresh->bank;
    [fresh refreshCapture];assert(fresh->ready&&fresh->bank==rebound);
    [resume stop];[exited stop];[fresh stop];
    puts("PASS 3600 idle checks, active tap rebind, scheduled retry, driver EOF, retained tap, cancellation, exhaustion and terminal states");
}}
