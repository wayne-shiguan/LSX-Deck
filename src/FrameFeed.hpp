#pragma once
#include "Screen.hpp"

// The capture delegate promptly releases each IOSurface after a private GPU copy.
// The presentation queue holds a bounded number of GPU textures only.
@interface FrameFeed : NSObject<SCStreamDelegate,SCStreamOutput>{
@public
    SCStream *stream;
    dispatch_queue_t samples;
    id<MTLDevice> gpu;
    id<MTLCommandQueue> queue;
    CVMetalTextureCacheRef cache;
    std::atomic<bool> ended;
    std::atomic<int> inflight,downloads,misses;
    std::atomic<int> delay;
    std::atomic<double> displayLead;
    void(^show)(id<MTLTexture>,double,double,double);
    void(^problem)(NSString*);
    std::atomic<int> fallbackTime;
}
-(void)capture:(SCContentFilter*)filter canvas:(Canvas*)canvas;
-(void)stop;
@end
@implementation FrameFeed
-(instancetype)init{
    if((self=[super init])){
        ended=false;displayLead=.019;inflight=downloads=misses=fallbackTime=0;cache=nullptr;
        samples=dispatch_queue_create("io.github.lsxdeck.LSXMonitor.preview",dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL,QOS_CLASS_USER_INTERACTIVE,0));
    }
    return self;
}
-(void)dealloc{if(cache)CFRelease(cache);}
-(void)alert:(NSString*)s{
    dispatch_async(dispatch_get_main_queue(),^{if(!self->ended.load()&&self->problem)self->problem(s);});
}
-(void)capture:(SCContentFilter*)filter canvas:(Canvas*)canvas{
    gpu=canvas->gpu;queue=canvas->queue;
    if(filter.style!=SCShareableContentStyleWindow){[self alert:@"请选择单独一个窗口"];return;}
    if(CVMetalTextureCacheCreate(nil,nil,gpu,nil,&cache)!=kCVReturnSuccess){[self alert:@"无法使用视频显存"];return;}
    auto config=[SCStreamConfiguration new];
    auto r=filter.contentRect;double w=r.size.width,h=r.size.height;
    if(w<2||h<2){[self alert:@"所选窗口暂时不可见"];return;}
    double factor=std::min({1920./w,1080./h,1.*std::max(1.f,filter.pointPixelScale)});
    config.width=std::max(2,(int)floor(w*factor)&~1);config.height=std::max(2,(int)floor(h*factor)&~1);
    config.minimumFrameInterval=CMTimeMake(1,60);config.queueDepth=4;config.pixelFormat=kCVPixelFormatType_32BGRA;
    config.colorSpaceName=kCGColorSpaceSRGB;config.preservesAspectRatio=YES;config.scalesToFit=YES;
    config.ignoreShadowsSingleWindow=YES;config.showsCursor=NO;
    config.capturesAudio=NO;config.captureMicrophone=NO;config.includeChildWindows=NO;
    stream=[[SCStream alloc] initWithFilter:filter configuration:config delegate:self];
    NSError *e=nil;
    if(![stream addStreamOutput:self type:SCStreamOutputTypeScreen sampleHandlerQueue:samples error:&e]){
        [self alert:e.localizedDescription?:@"无法打开窗口预览"];return;
    }
    [stream startCaptureWithCompletionHandler:^(NSError*error){
        if(error)[self alert:[NSString stringWithFormat:@"没有开始共享，请重新选窗口  (%ld)",(long)error.code]];
    }];
}
-(void)stop{
    if(ended.exchange(true))return;
    show=nil;problem=nil;
    if(stream){
        [stream removeStreamOutput:self type:SCStreamOutputTypeScreen error:nil];
        [stream stopCaptureWithCompletionHandler:^(NSError*e){}];
        stream=nil;
    }
}
-(void)stream:(SCStream*)s didStopWithError:(NSError*)e{[self alert:@"已停止窗口共享，请重新选择。"];}
-(void)stream:(SCStream*)s didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type{
  @autoreleasepool {
    if(type!=SCStreamOutputTypeScreen||ended.load()||!CMSampleBufferIsValid(sample)||!CMSampleBufferDataIsReady(sample))return;
    auto items=(__bridge NSArray*)CMSampleBufferGetSampleAttachmentsArray(sample,NO);
    NSDictionary *info=items.firstObject;
    if(!info||[info[SCStreamFrameInfoStatus] integerValue]!=SCFrameStatusComplete)return;
    CVPixelBufferRef frame=CMSampleBufferGetImageBuffer(sample);if(!frame)return;
    double now=CACurrentMediaTime();
    double ts=[AVAudioTime secondsForHostTime:[info[SCStreamFrameInfoDisplayTime] unsignedLongLongValue]];
    if(ts<=0||fabs(now-ts)>1.5){ts=CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(sample));if(!std::isfinite(ts)||ts<=0||fabs(now-ts)>1.5){ts=now;fallbackTime++;}}
    int ms=delay.load();
    if(inflight.load()>=47){misses++;return;}
    size_t w=CVPixelBufferGetWidth(frame),h=CVPixelBufferGetHeight(frame);
    if(w*h>1920*1080||!w||!h)return;
    CVMetalTextureRef cvTex=nullptr;
    if(CVMetalTextureCacheCreateTextureFromImage(nil,cache,frame,nil,MTLPixelFormatBGRA8Unorm,w,h,0,&cvTex)!=kCVReturnSuccess||!cvTex){
        if(++misses==6)[self alert:@"不能读取所选窗口的画面"];return;
    }
    id<MTLTexture> src=CVMetalTextureGetTexture(cvTex);
    auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:w height:h mipmapped:NO];
    desc.storageMode=MTLStorageModePrivate;desc.usage=MTLTextureUsageShaderRead;
    id<MTLTexture> delayed=[gpu newTextureWithDescriptor:desc];
    if(!src||!delayed){misses++;CFRelease(cvTex);return;}
    inflight++;downloads++;
    auto cmd=[queue commandBuffer];auto enc=[cmd blitCommandEncoder];
    [enc copyFromTexture:src toTexture:delayed];[enc endEncoding];
    CFRetain(frame);
    [cmd addCompletedHandler:^(id<MTLCommandBuffer> _){CFRelease(cvTex);CFRelease(frame);}];
    [cmd commit];
    double ideal=ts+ms*.001;
    double due=ideal-displayLead.load();
    int64_t ns=(int64_t)(1e9*std::max(0.,due-CACurrentMediaTime()-.004));
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,ns),dispatch_get_main_queue(),^{
        if(!self->ended.load()&&self->show)self->show(delayed,ts,due,ideal);
        self->inflight--;
    });
  }
}
@end
