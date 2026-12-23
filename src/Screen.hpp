#pragma once
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#import <AVFoundation/AVFoundation.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <Metal/Metal.h>
#include <atomic>
#include <vector>
#include <algorithm>
#include <cmath>
#include <unistd.h>
#include "Skins.hpp"

static void withoutAnimations(void(^work)(void)){
    [CATransaction begin];[CATransaction setDisableActions:YES];work();[CATransaction commit];
}
static NSColor *mint(){return isAmber()?ink(kGold):[NSColor colorWithSRGBRed:.33 green:.89 blue:.73 alpha:1];}
static const char *renderProgram=R"MSL(
#include <metal_stdlib>
using namespace metal;
struct XYUV { float4 position [[position]]; float2 uv; };
vertex XYUV card(uint i [[vertex_id]],constant float4 &uv[[buffer(0)]]){
  constexpr float2 p[]={{0,0},{0,1},{1,0},{1,1}};
  XYUV o;o.position=float4(p[i]*float2(2,-2)+float2(-1,1),0,1);
  o.uv=uv.xy+p[i]*uv.zw;return o;
}
fragment half4 pic(XYUV v [[stage_in]], texture2d<half> frame [[texture(0)]]){
  constexpr sampler filter0(coord::normalized,address::clamp_to_edge,filter::linear);
  return half4(frame.sample(filter0,v.uv).rgb,1);
})MSL";

@interface Canvas : NSView{
@public
    CAMetalLayer *surface;
    id<MTLDevice> gpu;
    id<MTLCommandQueue> queue;
    id<MTLRenderPipelineState> pipeline;
    NSRect crop;
    NSRect inside;
    NSPoint anchor;
    CAShapeLayer* box;
    BOOL selecting;
    void(^setCrop)(NSRect);
    void(^toggleView)(void);
}
-(NSString*)prepare;
-(void)showTexture:(id<MTLTexture>)src target:(double)when callback:(void(^)(double))result;
-(void)blank;
@end
@implementation Canvas
-(BOOL)isFlipped{return YES;}
-(BOOL)acceptsFirstResponder{return YES;}
-(BOOL)acceptsFirstMouse:(NSEvent*)e{return YES;}
-(NSString*)prepare{
    self.wantsLayer=YES;
    self.layer.backgroundColor=[NSColor colorWithSRGBRed:.032 green:.042 blue:.048 alpha:1].CGColor;
    crop=NSMakeRect(0,0,1,1);
    gpu=MTLCreateSystemDefaultDevice();if(!gpu)return @"这台 Mac 没有可用的 Metal 设备";
    queue=[gpu newCommandQueue];if(!queue)return @"显卡队列不可用";
    surface=[CAMetalLayer layer];surface.device=gpu;surface.pixelFormat=MTLPixelFormatBGRA8Unorm;
    surface.framebufferOnly=YES;surface.maximumDrawableCount=3;surface.opaque=YES;surface.displaySyncEnabled=YES;
    auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);surface.colorspace=cs;CGColorSpaceRelease(cs);
    [self.layer addSublayer:surface];
    box=[CAShapeLayer layer];box.lineWidth=2;box.strokeColor=mint().CGColor;
    box.fillColor=[mint() colorWithAlphaComponent:.16].CGColor;box.hidden=YES;[self.layer addSublayer:box];
    NSError* error=nil;
    id<MTLLibrary> lib=[gpu newLibraryWithSource:[NSString stringWithUTF8String:renderProgram] options:nil error:&error];
    if(!lib)return error.localizedDescription?:@"预览着色器未就绪";
    auto *p=[MTLRenderPipelineDescriptor new];
    p.vertexFunction=[lib newFunctionWithName:@"card"];p.fragmentFunction=[lib newFunctionWithName:@"pic"];
    p.colorAttachments[0].pixelFormat=surface.pixelFormat;
    pipeline=[gpu newRenderPipelineStateWithDescriptor:p error:&error];
    if(!pipeline)return error.localizedDescription?:@"预览初始化失败";
    [self blank];return nil;
}
-(void)layout{
    [super layout];
    if(!surface)return;
    CGFloat scale=self.window.backingScaleFactor?:1;
    withoutAnimations(^{
        self->surface.frame=self.bounds; self->surface.contentsScale=scale;
        self->surface.drawableSize=CGSizeMake(MAX(2,round(self.bounds.size.width*scale)),MAX(2,round(self.bounds.size.height*scale)));
        self->box.frame=self.bounds;
    });
}
-(void)blank{
    surface.hidden=YES;box.hidden=YES;selecting=NO;inside=NSZeroRect;
    crop=NSMakeRect(0,0,1,1);
}
-(void)showTexture:(id<MTLTexture>)src target:(double)when callback:(void(^)(double))result{
    if(!src||!queue||!pipeline||!self.window.visible)return;
    if(surface.hidden)withoutAnimations(^{self->surface.hidden=NO;});
    id<CAMetalDrawable> drawable=[surface nextDrawable];if(!drawable)return;
    id<MTLCommandBuffer> cmd=[queue commandBuffer];
    auto *pass=[MTLRenderPassDescriptor renderPassDescriptor];
    auto att=pass.colorAttachments[0];att.texture=drawable.texture;
    att.loadAction=MTLLoadActionClear;att.storeAction=MTLStoreActionStore;att.clearColor=MTLClearColorMake(.006,.008,.009,1);
    id<MTLRenderCommandEncoder> enc=[cmd renderCommandEncoderWithDescriptor:pass];
    double w=drawable.texture.width,h=drawable.texture.height,ar=src.width*crop.size.width/(src.height*crop.size.height);
    double ww=std::min(w,h*ar),hh=ww/ar;
    inside=NSMakeRect((1-ww/w)*.5*self.bounds.size.width,(1-hh/h)*.5*self.bounds.size.height,self.bounds.size.width*ww/w,self.bounds.size.height*hh/h);
    MTLViewport viewport={(w-ww)*.5,(h-hh)*.5,ww,hh,0,1};
    float uv[]={(float)crop.origin.x,(float)crop.origin.y,(float)crop.size.width,(float)crop.size.height};
    [enc setViewport:viewport];[enc setRenderPipelineState:pipeline];
    [enc setVertexBytes:uv length:sizeof(uv) atIndex:0];[enc setFragmentTexture:src atIndex:0];
    [enc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];[enc endEncoding];
    if(result)[drawable addPresentedHandler:^(id<MTLDrawable> d){double t=d.presentedTime;if(t>0)dispatch_async(dispatch_get_main_queue(),^{result(t);});}];
    if(when>CACurrentMediaTime())[cmd presentDrawable:drawable atTime:when];else [cmd presentDrawable:drawable];
    [cmd commit];
}
-(NSPoint)constrained:(NSEvent*)event{
    NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    return NSMakePoint(std::clamp(p.x,NSMinX(inside),NSMaxX(inside)),std::clamp(p.y,NSMinY(inside),NSMaxY(inside)));
}
-(void)mouseDown:(NSEvent*)e{
    if(NSIsEmptyRect(inside))return;
    if(e.clickCount>1){if(toggleView)toggleView();return;}
    anchor=[self constrained:e];selecting=YES;
}
-(NSRect)selection:(NSEvent*)e{
    NSPoint b=[self constrained:e];
    return NSMakeRect(MIN(b.x,anchor.x),MIN(b.y,anchor.y),fabs(b.x-anchor.x),fabs(b.y-anchor.y));
}
-(void)mouseDragged:(NSEvent*)e{
    if(!selecting)return;
    auto path=CGPathCreateWithRect([self selection:e],nil);
    withoutAnimations(^{self->box.path=path;self->box.hidden=NO;});
    CGPathRelease(path);
}
-(void)mouseUp:(NSEvent*)e{
    if(!selecting)return;
    box.hidden=YES;selecting=NO;NSRect r=[self selection:e];
    if(r.size.width<28||r.size.height<22||!setCrop||NSIsEmptyRect(inside))return;
    CGFloat sx=crop.size.width/inside.size.width,sy=crop.size.height/inside.size.height;
    NSRect next=NSMakeRect(crop.origin.x+(r.origin.x-inside.origin.x)*sx,crop.origin.y+(r.origin.y-inside.origin.y)*sy,r.size.width*sx,r.size.height*sy);
    if(next.size.width>.025&&next.size.height>.025)setCrop(next);
}
@end
