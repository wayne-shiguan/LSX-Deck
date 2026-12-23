#pragma once
#import <Cocoa/Cocoa.h>
#include <algorithm>
#include <unistd.h>

// All state transitions are on the main thread. The single helper is lazily
// started, preserving order across the panel, menu slider and physical remote.
@interface SpeakerRemote:NSObject {
@public
    NSInteger current,desired,maximum;
    BOOL good,muted,busy,closing;
    NSString *input,*message;
    double lastSeen,nextRead,lastIssue;
    void (^changed)(void);
@private
    NSTask *task;
    NSFileHandle *tx,*rx;
    dispatch_queue_t ioQueue;
}
-(void)refresh;
-(void)setTarget:(NSInteger)n;
-(void)stop;
-(BOOL)enabled;
-(NSInteger)displayLevel;
@end
@implementation SpeakerRemote
-(instancetype)init{
    if((self=[super init])){
        current=desired=-1;maximum=100;message=@"读取音箱…";
        ioQueue=dispatch_queue_create("io.github.lsxdeck.LSXDeck.speaker",DISPATCH_QUEUE_SERIAL);
    }
    return self;
}
-(void)stop {
    closing=YES;desired=-1;
    [tx closeFile];if(task.running)[task terminate];
}
-(BOOL)enabled{return good&&current>=0&&![input isEqual:@"standby"]&&NSDate.timeIntervalSinceReferenceDate-lastSeen<7.;}
-(NSInteger)displayLevel{return desired>=0?desired:good?current:-1;}
-(BOOL)makeHelper {
    if(task.running)return YES;
    NSString *res=NSBundle.mainBundle.resourcePath;
    task=[NSTask new];task.executableURL=[NSURL fileURLWithPath:[res stringByAppendingPathComponent:@"Runtime/bin/python3.12"]];
    task.currentDirectoryURL=[NSURL fileURLWithPath:res];
    task.arguments=@[@"-I",@"-B",@"-u",[res stringByAppendingPathComponent:@"speaker.py"]];
    task.environment=@{@"PATH":@"/usr/bin:/bin",@"HOME":NSHomeDirectory(),@"LANG":@"en_US.UTF-8",@"TMPDIR":NSTemporaryDirectory()};
    NSPipe *to=[NSPipe pipe],*from=[NSPipe pipe];
    task.standardInput=to;task.standardOutput=from;task.standardError=NSFileHandle.fileHandleWithNullDevice;
    if(![task launchAndReturnError:nil])return NO;
    tx=to.fileHandleForWriting;rx=from.fileHandleForReading;
    return YES;
}
-(void)accept:(NSDictionary*)v target:(NSInteger)goal {
    busy=NO;if(closing)return;
    double now=NSDate.timeIntervalSinceReferenceDate;
    NSString *code=v[@"issue"]?:@"offline";
    good=v[@"volume"]&&v[@"src"]&&v[@"max"];
    BOOL same=!input||[input isEqual:v[@"src"]];
    NSInteger earlier=current;
    if(good){
        current=[v[@"volume"] integerValue];maximum=[v[@"max"] integerValue];
        input=v[@"src"];muted=[v[@"muted"] boolValue];lastSeen=now;
    }
    if(good&&goal<0&&desired>=0&&current!=earlier&&same)code=@"external";
    if(!good||!same||[input isEqual:@"standby"]||code.length||desired==goal||desired==current)desired=-1;
    if(code.length){
        NSDictionary* errors=@{@"no-profile":@"请先运行 tools/configure.py",@"target":@"请确认 LSX II 的名称与网络",@"changed":@"输入有变，未调音",@"external":@"音量已被遥控器调整，请重试",@"expired":@"请求超时，未调音",@"limited":@"受音箱音量限制",@"unconfirmed":@"音箱未确认，已刷新",@"offline":@"未连到音箱 · 自动重试"};
        message=errors[code]?:@"无法读取 KEF 音量";lastIssue=now;
    }else if(now-lastIssue>2||goal>=0)message=nil;
    nextRead=now+(good?1.25:3.5);
    if(changed)changed();
    if(desired>=0&&desired!=current)[self refresh];
    else desired=-1;
}
-(void)refresh{
    if(closing||busy)return;
    busy=YES;
    NSInteger goal=desired;
    if(goal>=0&&![self enabled])goal=desired=-1;
    NSDictionary *payload=goal>=0?@{@"level":@(goal),@"base":@(current),@"src":input,@"at":@(NSDate.date.timeIntervalSince1970)}:@{};
    NSMutableData *wire=[[NSJSONSerialization dataWithJSONObject:payload options:0 error:nil] mutableCopy];
    [wire appendBytes:"\n" length:1];
    if(![self makeHelper]){[self accept:nil target:goal];return;}
    NSFileHandle *inF=rx,*outF=tx;
    dispatch_async(ioQueue,^{
        @autoreleasepool{
            NSDictionary *response=nil;
            @try{
                NSError *io=nil;
                if([outF writeData:wire error:&io]){
                    NSMutableData *data=[NSMutableData data];
                    while(data.length<4096){
                        NSData* part=inF.availableData;if(!part.length)break;
                        [data appendData:part];
                        if(((const char*)data.bytes)[data.length-1]=='\n'){
                            id event=[NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
                            if([event isKindOfClass:NSDictionary.class])response=event;
                            break;
                        }
                    }
                }
            }@catch(NSException *exception){}
            dispatch_async(dispatch_get_main_queue(),^{[self accept:response target:goal];});
        }
    });
}
-(void)setTarget:(NSInteger)n {
    if(closing||![self enabled]){[self refresh];return;}
    if(n>maximum&&current>maximum){[self refresh];return;}
    desired=std::clamp<NSInteger>(n,0,maximum);
    if(desired==current&&!busy){desired=-1;if(changed)changed();return;}
    if(changed)changed();
    [self refresh];
}
@end
