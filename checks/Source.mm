#include "../src/Capture.hpp"
#import <AVFoundation/AVFoundation.h>
#import <mach/mach_time.h>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <sys/stat.h>

static std::atomic<long long> play{-1},count{0};
static double rate=0;
static double wanted[3],delivered[3],render[3];
static long long at[3];
static float gain;
static OSStatus fire(AudioObjectID,const AudioTimeStamp *now,const AudioBufferList*,const AudioTimeStamp*,AudioBufferList *out,const AudioTimeStamp *dst,void *){
    if(!out||!out->mNumberBuffers||!out->mBuffers[0].mNumberChannels)return noErr;
    int n=out->mBuffers[0].mDataByteSize/(4*out->mBuffers[0].mNumberChannels);
    long long frame=count.load(),start=play.load();
    for(int b=0;b<out->mNumberBuffers;b++)if(out->mBuffers[b].mData)memset(out->mBuffers[b].mData,0,out->mBuffers[b].mDataByteSize);
    if(start>=0){
        for(int q=0;q<3;q++){
            auto offset=start+at[q]-frame;
            if(offset>=n||offset<-(int)(.07*rate))continue;
            if(offset>=0){
                wanted[q]=[AVAudioTime secondsForHostTime:mach_absolute_time()]+offset/rate;
                render[q]=[AVAudioTime secondsForHostTime:now->mHostTime]+offset/rate;
                delivered[q]=[AVAudioTime secondsForHostTime:dst->mHostTime]+offset/rate;
            }
            double f0[]={820,2160,1100},f1[]={2350,670,3050};
            for(int j=std::max<int>(0,(int)offset);j<n;j++){
                double t=(j-offset)/rate;if(t>=.07)break;
                double s=(.5-.5*cos(2*M_PI*t/.07))*sin(2*M_PI*(f0[q]*t+.5*(f1[q]-f0[q])*t*t/.07))*gain;
                for(int b=0;b<out->mNumberBuffers;b++){
                    auto &buf=out->mBuffers[b];
                    if(!buf.mData)continue;
                    for(int c=0;c<buf.mNumberChannels;c++){
                        auto idx=j*buf.mNumberChannels+c;
                        if(idx<buf.mDataByteSize/4)((float*)buf.mData)[idx]=s;
                    }
                }
            }
        }
    }
    count.fetch_add(n);
    return noErr;
}
int main(int argc,char**argv){@autoreleasepool{
    if(argc!=2&&argc!=3)return 64;
    BOOL bt=argc==3&&!strcmp(argv[2],"kef-only");
    NSString *token=[NSString stringWithUTF8String:argv[1]];
    if([token rangeOfString:@"^[a-f0-9]{32}$" options:NSRegularExpressionSearch].length!=32)return 65;
    NSString *dir=[@"/private/tmp/lsxcheck-" stringByAppendingString:token];
    struct stat st;if(lstat(dir.fileSystemRepresentation,&st)!=0||!S_ISDIR(st.st_mode)||st.st_uid!=getuid()||(st.st_mode&0077))return 66;
    auto file=[&](NSString *s){return [dir stringByAppendingPathComponent:s];};
    auto write=[&](NSString *f,id obj){[[NSJSONSerialization dataWithJSONObject:obj options:0 error:nil] writeToFile:file(f) atomically:YES];};
    auto d=Audio::defaultOutput();
    if(bt){
        int found=0;
        for(auto obj:Audio::ids(1,kAudioHardwarePropertyDevices)){
            if(Audio::type(obj)!=kAudioDeviceTransportTypeBluetooth||Audio::ids(obj,kAudioDevicePropertyStreams,Audio::Out).empty())continue;
            NSString *nm=Audio::name(obj);
            if([nm isEqual:@"LSX II"]||[nm isEqual:@"KEF LSX II"]){d=obj;found++;}
        }
        if(found!=1){write(@"source",@{@"error":@"KEF Bluetooth output unavailable"});return 4;}
    }
    if(!bt&&Audio::type(d)!=kAudioDeviceTransportTypeBuiltIn){write(@"source",@{@"error":@"output changed"});return 3;}
    rate=Audio::prop<double>(d,kAudioDevicePropertyNominalSampleRate);
    at[0]=0;at[1]=lround(.872*rate);at[2]=lround(2.12*rate);
    gain=bt?.122f:.236f;
    if(!isfinite(rate)||rate<32000||rate>96000){write(@"source",@{@"error":@"rate"});return 3;}
    AudioDeviceIOProcID io=nullptr;
    if(AudioDeviceCreateIOProcID(d,fire,nullptr,&io)||AudioDeviceStart(d,io)){write(@"source",@{@"error":@"unavailable"});return 4;}
    usleep(160000);
    write(@"source",@{@"pid":@(getpid()),@"fmt":@(rate),@"out":@(count.load()),@"latency":@(Audio::prop<UInt32>(d,kAudioDevicePropertyLatency,Audio::Out)),@"block":@(Audio::prop<UInt32>(d,kAudioDevicePropertyBufferFrameSize))});
    for(int i=0;i<2600;i++){
        if([NSFileManager.defaultManager fileExistsAtPath:file(@"exit")])break;
        if([NSFileManager.defaultManager fileExistsAtPath:file(@"play")]){
            play.store(count.load()+long(.25*rate));
            usleep(2680000);
            write(@"emitted",@{@"callback":@[@(wanted[0]),@(wanted[1]),@(wanted[2])],@"now":@[@(render[0]),@(render[1]),@(render[2])],@"out":@[@(delivered[0]),@(delivered[1]),@(delivered[2])]});
            usleep(900000);break;
        }
        usleep(40000);
    }
    AudioDeviceStop(d,io);AudioDeviceDestroyIOProcID(d,io);return 0;
}}
