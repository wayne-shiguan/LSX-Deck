#pragma once
#import <Foundation/Foundation.h>
#include <cstdint>
#include <os/log.h>

namespace Recovery {
// Only an established Wi-Fi route may recover. A new input, an occupied
// receiver, revoked permissions or an ambiguous setup are always terminal.
inline bool transient(NSString *code){
    return [@[@"connection-lost",@"host-unresponsive",@"scheduler-late",@"helper-exit",
              @"offline",@"TimeoutError",@"ConnectionError",@"ConnectionResetError",
              @"OSError",@"gaierror",@"ConnectionRefusedError",@"BrokenPipeError",
              @"URLError",@"ConnectionAbortedError"] containsObject:code?:@""];
}
inline NSString *reason(id value){
    if(![value isKindOfClass:NSString.class])return @"helper-error";
    if(transient(value)||[@[@"source-changed",@"speaker-busy",@"wrong-device",
        @"lossless-unavailable",@"no-profile",@"unconfirmed-setup",@"PermissionError"] containsObject:value])
        return value;
    return @"helper-error";
}
struct Budget{
    unsigned attempts=0;
    double flowingSince=-1;
    void flowing(double now){if(flowingSince<0)flowingSince=now;}
    unsigned wait(double now){
        if(flowingSince>=0&&now-flowingSince>=90.)attempts=0;
        flowingSince=-1;
        constexpr unsigned seconds[]={1,3,7};
        return attempts<3?seconds[attempts++]:0;
    }
};
struct Progress{
    uint64_t frames=0;
    unsigned missing=0;
    // Silence and pauses are valid. A handful of malformed buffers over
    // several days do not mean that today's capture is permanently lost.
    bool stalled(uint64_t value,bool expected){
        if(!expected||frames!=value)missing=0;
        else if(missing<6)++missing;
        frames=value;
        return missing>=6;
    }
};
inline void note(const char *event,NSString *code,unsigned attempt,uint64_t packets){
#ifndef MIXER_PROOF
    static os_log_t journal=os_log_create("io.github.lsxdeck","route");
    // Only fixed event codes, counters and reason codes. Never log a title,
    // an audio buffer, the receiver address or a user-provided string.
    os_log_with_type(journal,OS_LOG_TYPE_DEFAULT,
         "%{public}s reason=%{public}s attempt=%{public}u packets=%{public}llu",
         event,(code?:@"none").UTF8String,attempt,(unsigned long long)packets);
#else
    (void)event;(void)code;(void)attempt;(void)packets;
#endif
}
}
