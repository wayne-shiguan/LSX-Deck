#pragma once
#include "Recovery.hpp"
#import <Cocoa/Cocoa.h>
#import <CoreAudio/CoreAudio.h>
#import <CoreAudio/CATapDescription.h>
#import <CoreAudio/AudioHardwareTapping.h>
#include "Queue.hpp"
#include <memory>
#include <unistd.h>

namespace Audio {
constexpr auto Global=kAudioObjectPropertyScopeGlobal;
constexpr auto Out=kAudioObjectPropertyScopeOutput;
constexpr AudioObjectID SYS=kAudioObjectSystemObject;

template<class T> T prop(AudioObjectID obj,UInt32 selector,UInt32 scope=Global){
    AudioObjectPropertyAddress p={selector,scope,kAudioObjectPropertyElementMain};
    T value{};UInt32 size=sizeof(T);
    if(!obj || AudioObjectGetPropertyData(obj,&p,0,nullptr,&size,&value)!=noErr)return {};
    return value;
}
static NSString* str(AudioObjectID obj,UInt32 sel){
    CFStringRef v=prop<CFStringRef>(obj,sel);
    return v?CFBridgingRelease(v):@"";
}
static std::vector<UInt32> ids(AudioObjectID obj,UInt32 sel,UInt32 scope=Global){
    AudioObjectPropertyAddress addr={sel,scope,0};
    UInt32 size=0;
    if(AudioObjectGetPropertyDataSize(obj,&addr,0,NULL,&size)!=noErr||!size)return {};
    std::vector<UInt32> result(size/sizeof(UInt32));
    if(AudioObjectGetPropertyData(obj,&addr,0,NULL,&size,result.data())!=noErr)return {};
    result.resize(size/sizeof(UInt32));return result;
}
static AudioObjectID defaultOutput(){return prop<UInt32>(SYS,kAudioHardwarePropertyDefaultOutputDevice);}
static NSString *name(AudioObjectID obj){return str(obj,kAudioObjectPropertyName);}
static UInt32 type(AudioObjectID obj){return prop<UInt32>(obj,kAudioDevicePropertyTransportType);}
static NSString *uid(AudioObjectID obj){return str(obj,kAudioDevicePropertyDeviceUID);}
static NSDictionary *outputs(){
    NSMutableDictionary *result=[NSMutableDictionary dictionary];
    for(auto d:ids(SYS,kAudioHardwarePropertyDevices)){
        if(ids(d,kAudioDevicePropertyStreams,Out).empty()||type(d)==kAudioDeviceTransportTypeAggregate||type(d)==kAudioDeviceTransportTypeAirPlay||type(d)==kAudioDeviceTransportTypeVirtual)continue;
        NSString *key=uid(d);
        if(key.length)result[key]=name(d);
    }
    return result;
}
static UInt32 device(NSString *key){
    if(!key.length)return 0;
    for(auto d:ids(SYS,kAudioHardwarePropertyDevices))if([uid(d) isEqualToString:key])return d;
    return 0;
}
static bool childOf(NSString *x,NSString *root){
    return root.length&&([x isEqualToString:root]||[x hasPrefix:[root stringByAppendingString:@"."]]);
}
static NSArray<NSDictionary*>* processes(){
    NSMutableArray *a=[NSMutableArray new];
    for(auto item:ids(SYS,kAudioHardwarePropertyProcessObjectList)){
        pid_t pid=prop<pid_t>(item,kAudioProcessPropertyPID);
        if(pid<=0)continue;
        auto *app=[NSRunningApplication runningApplicationWithProcessIdentifier:pid];
        NSString *bundle=str(item,kAudioProcessPropertyBundleID);
        if(!bundle.length)bundle=app.bundleIdentifier?:@"";
        NSString *path=app.executableURL.path?:@"";
        NSString *parent=bundle;
        auto range=[path rangeOfString:@".app/Contents/"];
        if(range.location!=NSNotFound){
            NSString *appPath=[path substringToIndex:range.location+4];
            NSString *p=[NSBundle bundleWithPath:appPath].bundleIdentifier;
            if(p.length)parent=p;
        }
        auto on=prop<UInt32>(item,kAudioProcessPropertyIsRunningOutput);
        [a addObject:@{@"id":@(item),@"pid":@(pid),@"bundle":bundle,@"main":parent,@"on":@(on!=0),@"app":app.localizedName?:bundle}];
    }
    return a;
}
static NSSet<NSString*> *knownBundles(NSString *bid){
    NSMutableSet *b=[NSMutableSet new];
    if(bid.length)[b addObject:bid];
    if([bid isEqualToString:@"com.netease.163music"])for(NSString *s in @[@"helper",@"helper.gpu",@"helper.renderer",@"helper.plugin",@"helper.alerts"])
        [b addObject:[bid stringByAppendingFormat:@".%@",s]];
    return b;
}
static NSSet<NSString*> *members(NSString *bid,NSArray *procs, NSMutableOrderedSet<NSNumber*> *pids){
    NSMutableSet *keys=[knownBundles(bid) mutableCopy];
    if(!bid.length)return keys;
    for(NSDictionary *row in procs){
        if([row[@"main"] isEqualToString:bid]||[keys containsObject:row[@"bundle"]]||childOf(row[@"bundle"],bid)){
            [pids addObject:row[@"id"]];
            if([row[@"bundle"] length])[keys addObject:row[@"bundle"]];
        }
    }
    return keys;
}
static NSString *status(OSStatus s){
    char four[5]={char(s>>24),char(s>>16),char(s>>8),char(s),0};
    for(int c=0;c<4;c++)if(!isprint((unsigned char)four[c]))return [NSString stringWithFormat:@"%d",(int)s];
    return [NSString stringWithFormat:@"%s",four];
}
struct Capture {
    AudioObjectID tap=0,aggregate=0;
    AudioDeviceIOProcID io=nullptr;
    NSString *bundle=nil, *localUID=nil, *skip=nil;
    NSArray *linked=nil;
    double rate=0;
    bool running=false,global=false;
    std::atomic<uint64_t> calls{0},frames{0},signalFrames{0};
    std::atomic<int> bad{0};
    std::atomic<float> localGain{.65f};
    std::atomic<int> localPeak{0};
    std::atomic<int> stripPeak{0};
    Recovery::Progress progress;
    LiveQueue q;
    ~Capture(){stop();}
    void stop(){
        if(running&&aggregate&&io)AudioDeviceStop(aggregate,io);
        running=false;
        if(io&&aggregate)AudioDeviceDestroyIOProcID(aggregate,io);
        io=nullptr;
        if(aggregate)AudioHardwareDestroyAggregateDevice(aggregate);
        aggregate=0;
        if(tap)AudioHardwareDestroyProcessTap(tap);
        tap=0;
    }
    NSString *open(NSString *selected,NSString *targetUID=nil,NSString *exclude=nil,bool testOnly=false,NSArray<NSString*>* more=nil){
        bundle=selected;global=[selected isEqualToString:@"*"];skip=exclude;localUID=targetUID;
        auto procs=processes();
        auto keys=[NSMutableOrderedSet<NSNumber*> new];
        NSMutableSet<NSString*> *bundles=[members(global?exclude:selected,procs,keys) mutableCopy];
        if(global){
            for(NSString *extra in more)[bundles unionSet:members(extra,procs,keys)];
            for(NSDictionary *p in procs)if([p[@"pid"] intValue]==getpid())[keys addObject:p[@"id"]];
            [bundles addObject:NSBundle.mainBundle.bundleIdentifier?:@"io.github.lsxdeck.LSXDeck"];
        }
        linked=keys.array;
        if(!global&&!bundles.count)return @"没有选中可分流的应用";
        CATapDescription *d=global?[[CATapDescription alloc] initStereoGlobalTapButExcludeProcesses:keys.array]:[[CATapDescription alloc] initStereoMixdownOfProcesses:keys.array];
        d.privateTap=YES;
        d.name=@"LSX Deck · 私有音频";
        d.muteBehavior=testOnly?CATapUnmuted:CATapMutedWhenTapped;
        if(@available(macOS 26.0,*)){
            d.processRestoreEnabled=YES;
            d.bundleIDs=bundles.allObjects;
        }
        auto err=AudioHardwareCreateProcessTap(d,&tap);
        if(err||!tap)return [@"系统音频权限或来源不可用  " stringByAppendingString:status(err)];
        auto format=prop<AudioStreamBasicDescription>(tap,kAudioTapPropertyFormat);
        if(format.mFormatID!=kAudioFormatLinearPCM||format.mBitsPerChannel!=32||!(format.mFormatFlags&kAudioFormatFlagIsFloat)||format.mChannelsPerFrame!=2)
            return @"当前设备未提供双声道浮点音频";
        NSMutableDictionary *desc=[@{ @kAudioAggregateDeviceNameKey:@"LSX Deck · 私有转送",
                @kAudioAggregateDeviceUIDKey:[@"io.github.lsxdeck.LSXDeck." stringByAppendingString:NSUUID.UUID.UUIDString],
                @kAudioAggregateDeviceIsPrivateKey:@YES,
                @kAudioAggregateDeviceIsStackedKey:@NO,
                @kAudioAggregateDeviceTapAutoStartKey:@NO,
                @kAudioAggregateDeviceTapListKey:@[@{@kAudioSubTapUIDKey:d.UUID.UUIDString,@kAudioSubTapDriftCompensationKey:@YES}]
                } mutableCopy];
        if(targetUID.length){
            auto dev=device(targetUID);
            if(!dev||![outputs() objectForKey:targetUID])return @"指定的耳机或本机输出已断开";
            desc[@kAudioAggregateDeviceMainSubDeviceKey]=targetUID;
            desc[@kAudioAggregateDeviceSubDeviceListKey]=@[@{@kAudioSubDeviceUIDKey:targetUID,@kAudioSubDeviceInputChannelsKey:@0}];
        }
        err=AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef)desc,&aggregate);
        if(err||!aggregate)return [@"无法建立私有音频设备  " stringByAppendingString:status(err)];
        rate=prop<Float64>(aggregate,kAudioDevicePropertyNominalSampleRate);
        if(rate<16000||rate>192000)return @"采样率不可用，请检查输出设备";
        if(!targetUID.length)q.prepare(rate);
        isLocal=targetUID.length>0;
        err=AudioDeviceCreateIOProcID(aggregate,process,this,&io);
        if(err||!io)return [@"无法准备音频分流  " stringByAppendingString:status(err)];
        err=AudioDeviceStart(aggregate,io);
        if(err)return [@"无法启动分流，检查系统音频录制授权  " stringByAppendingString:status(err)];
        running=true;
        return nil;
    }
    bool isLocal=false;
    static OSStatus process(AudioObjectID,const AudioTimeStamp*,const AudioBufferList *in,const AudioTimeStamp*,AudioBufferList *out,const AudioTimeStamp*,void *ptr){
        auto &a=*static_cast<Capture*>(ptr);
        a.calls.fetch_add(1,std::memory_order_relaxed);
        if(!in||in->mNumberBuffers<1)return noErr;
        unsigned nbuf=in->mNumberBuffers;
        const AudioBuffer &last=in->mBuffers[nbuf-1];
        auto *data=(float*)last.mData;
        if(!data||last.mDataByteSize==0)return noErr;
        const float *l=nullptr,*r=nullptr;
        unsigned step=last.mNumberChannels;
        if(step==2){l=data;r=data+1;}
        else if(step==1&&nbuf>=2&&in->mBuffers[nbuf-2].mNumberChannels==1&&in->mBuffers[nbuf-2].mDataByteSize==last.mDataByteSize){
            l=(float*)in->mBuffers[nbuf-2].mData;r=data;
        }
        if(!l||!r||!step){a.bad++;return noErr;}
        unsigned n=last.mDataByteSize/sizeof(float)/step;
        if(!n||n>8192){a.bad++;return noErr;}
        a.frames.fetch_add(n,std::memory_order_relaxed);
        float peak=0;
        for(unsigned i=0;i<n;i++)peak=std::max(peak,std::max(std::abs(l[i*step]),std::abs(r[i*step])));
        if(peak>.00001f){
            int val=(int)(10000*std::min(peak,1.f)),old=a.stripPeak.load(std::memory_order_relaxed);
            if(val>old)a.stripPeak.store(val,std::memory_order_relaxed);
        }
        if(peak>.00001f)a.signalFrames.fetch_add(n,std::memory_order_relaxed);
        if(!a.isLocal){a.q.put(l,r,n,step);return noErr;}
        if(!out||!out->mNumberBuffers){a.bad++;return noErr;}
        float gain=a.localGain.load(std::memory_order_relaxed);
        a.localPeak.store((int)(10000*std::min(1.f,gain*peak)),std::memory_order_relaxed);
        unsigned channel=0;
        for(unsigned b=0;b<out->mNumberBuffers;b++){
            auto &o=out->mBuffers[b];
            if(!o.mData||!o.mNumberChannels)continue;
            auto *p=(float*)o.mData;
            memset(p,0,o.mDataByteSize);
            unsigned m=std::min(n,unsigned(o.mDataByteSize/sizeof(float)/o.mNumberChannels));
            for(unsigned c=0;c<o.mNumberChannels;c++,channel++){
                if(channel>=2)continue;
                const float *input=channel==0?l:r;
                for(unsigned j=0;j<m;j++)p[j*o.mNumberChannels+c]=std::clamp(input[j*step]*gain,-1.f,1.f);
            }
        }
        return noErr;
    }
};
}
