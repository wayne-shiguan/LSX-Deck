#pragma once
#include "PlayerPolicy.hpp"
#include <unistd.h>
#include <cerrno>

// Only keep the routed player's display metadata in RAM. No song history,
// album art, player accounts, artwork requests, global commands or logs.
namespace Song {
static NSString *clean(id raw) {
    if(![raw isKindOfClass:NSString.class]||![raw length]||[raw length]>4096)return nil;
    NSMutableString *out=[NSMutableString string];
    BOOL separator=NO;
    for(NSUInteger i=0;i<[raw length];++i){
        unichar c=[raw characterAtIndex:i];
        if(c<0x20||c==0x7f||[NSCharacterSet.whitespaceAndNewlineCharacterSet characterIsMember:c]){
            separator=out.length>0;continue;
        }
        if(c==0x200b||c==0xfeff||(c>=0x202a&&c<=0x202e)||(c>=0x2066&&c<=0x2069))continue;
        if(separator)[out appendString:@" "];
        NSUInteger count=CFStringIsSurrogateHighCharacter(c)&&i+1<[raw length]&&
          CFStringIsSurrogateLowCharacter([raw characterAtIndex:i+1])?2:1;
        [out appendString:[raw substringWithRange:NSMakeRange(i,count)]];
        i+=count-1;separator=NO;
    }
    if(!out.length)return nil;
    if(out.length>256){
        NSRange last=[out rangeOfComposedCharacterSequenceAtIndex:255];
        return last.location?[out substringToIndex:last.location]:nil;
    }
    return [out copy];
}
// Fit by measured width. Keep grapheme clusters intact, including emoji.
static inline NSString *fit(NSString *text,NSFont *font,CGFloat width){
    if(!text.length)return @"";
    if(!font)font=[NSFont systemFontOfSize:13];
    if(!font)return @"…";
    NSDictionary *attrs=@{NSFontAttributeName:font};
    if([text sizeWithAttributes:attrs].width<=width)return text;
    NSString *end=@"…";
    if([end sizeWithAttributes:attrs].width>width)return @"";
    NSUInteger best=0;
    while(best<text.length){
        NSRange cluster=[text rangeOfComposedCharacterSequenceAtIndex:best];
        NSUInteger next=NSMaxRange(cluster);
        if([[[text substringToIndex:next] stringByAppendingString:end] sizeWithAttributes:attrs].width>width)break;
        best=next;
    }
    return [[text substringToIndex:best] stringByAppendingString:end];
}
struct Value {
    NSString *title=nil;
    NSString *identifier=nil;
    int active=-1;
    bool matches(const Value &other) const {
        return (title==other.title||[title isEqual:other.title])&&
          (identifier==other.identifier||[identifier isEqual:other.identifier]);
    }
};
static Value parse(NSData *data,unsigned source,pid_t pid){
    Value empty;
    NSString *expected=Transport::bundle(source);
    if(!expected.length||pid<=0||!data.length||data.length>131072)return empty;
    id message=[NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    if(![message isKindOfClass:NSDictionary.class]||![message[@"type"] isEqual:@"data"]||
       ![message[@"diff"] isEqual:@NO])return empty;
    id payload=message[@"payload"];
    if(![payload isKindOfClass:NSDictionary.class]||![payload[@"bundleIdentifier"] isEqual:expected])return empty;
    NSNumber *from=payload[@"processIdentifier"];
    if(![from isKindOfClass:NSNumber.class]||from.longLongValue!=pid)return empty;
    NSString *title=clean(payload[@"title"]);
    if(!title.length)return empty;
    id key=payload[@"contentItemIdentifier"];
    if([key isKindOfClass:NSNumber.class])key=[key stringValue];
    id playing=payload[@"playing"];
    return {title,clean(key),[playing isKindOfClass:NSNumber.class]?([playing boolValue]?1:0):-1};
}
} // namespace Song

// One subscription per selected player. Never run this inside an audio callback.
// The pinned adapter emits complete, debounced, line-delimited snapshots.
@interface SongReader:NSObject{
    NSTask *task;
    NSUInteger generation;
    unsigned owner;
    pid_t processID;
    double retryAfter;
@public
    void (^changed)(Song::Value);
}
-(void)watch:(unsigned)source process:(pid_t)pid;
-(void)stop;
@end

@implementation SongReader
-(void)stop{
    ++generation;
    NSTask *old=task;task=nil;owner=0;processID=0;retryAfter=0;
    if(old.running)[old terminate];
}
-(void)dealloc{if(task.running)[task terminate];}
-(void)watch:(unsigned)source process:(pid_t)pid{
    if(owner!=source||processID!=pid){
        [self stop];owner=source;processID=pid;
    }
    double now=NSProcessInfo.processInfo.systemUptime;
    if(!Transport::bundle(source)||pid<=0||task||now<retryAfter)return;
    retryAfter=now+20;
    NSBundle *app=NSBundle.mainBundle;
    NSString *wrapper=[app.resourcePath stringByAppendingPathComponent:@"NowPlaying/mediaremote-adapter.pl"];
    NSString *framework=[app.privateFrameworksPath stringByAppendingPathComponent:@"MediaRemoteAdapter.framework"];
    NSFileManager *fs=NSFileManager.defaultManager;
    if(![fs isExecutableFileAtPath:@"/usr/bin/perl"]||![fs isReadableFileAtPath:wrapper]||
       ![fs isReadableFileAtPath:[framework stringByAppendingPathComponent:@"MediaRemoteAdapter"]])return;
    NSTask *child=[NSTask new];NSPipe *pipe=[NSPipe pipe];
    child.executableURL=[NSURL fileURLWithPath:@"/usr/bin/perl"];
    child.arguments=@[wrapper,framework,@"stream",@"--no-artwork",@"--no-diff",@"--debounce=140"];
    child.environment=@{@"PATH":@"/usr/bin:/bin",@"LANG":@"en_US.UTF-8",@"HOME":NSHomeDirectory()};
    child.standardInput=NSFileHandle.fileHandleWithNullDevice;
    child.standardOutput=pipe;child.standardError=NSFileHandle.fileHandleWithNullDevice;
    if(![child launchAndReturnError:nil])return;
    task=child;
    NSUInteger token=++generation;
    __weak SongReader *weak=self;
    NSFileHandle *input=pipe.fileHandleForReading;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{
        @autoreleasepool{
            NSMutableData *frame=[NSMutableData new];BOOL oversized=NO;
            for(;;){
                @autoreleasepool{
                    // A pipe may stay open for hours. Process the first available bytes
                    // instead of waiting for a full Foundation read or end-of-file.
                    uint8_t bytes[8192];
                    ssize_t n=read(input.fileDescriptor,bytes,sizeof(bytes));
                    if(n<0&&errno==EINTR)continue;
                    if(n<=0)break;
                    NSUInteger begin=0,length=static_cast<NSUInteger>(n);
                    for(NSUInteger i=0;i<=length;i++){
                        if(i<length&&bytes[i]!='\n')continue;
                        if(!oversized&&frame.length+i-begin>131072){oversized=YES;[frame setLength:0];}
                        if(!oversized)[frame appendBytes:bytes+begin length:i-begin];
                        if(i==length)break;
                        Song::Value result=Song::parse(frame,source,pid);
                        [frame setLength:0];oversized=NO;begin=i+1;
                        dispatch_async(dispatch_get_main_queue(),^{
                            SongReader *reader=weak;
                            if(reader&&token==reader->generation&&reader->changed)reader->changed(result);
                        });
                    }
                }
            }
            [input closeFile];
            if(child.running)[child terminate];
            [child waitUntilExit];
            dispatch_async(dispatch_get_main_queue(),^{
                SongReader *reader=weak;
                if(!reader||token!=reader->generation)return;
                reader->task=nil;
                if(reader->changed)reader->changed(Song::Value{});
            });
        }
    });
}
@end
