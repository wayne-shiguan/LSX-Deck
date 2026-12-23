#pragma once
#import <Cocoa/Cocoa.h>
#include "Bus.hpp"
#include <math.h>
#include <cstdint>
static const CGFloat W=466,H=474;
#include "Skins.hpp"
static inline NSRect R(CGFloat x,CGFloat y,CGFloat w,CGFloat h){return NSMakeRect(x,y,w,h);}
static inline NSRect inset(NSRect b,CGFloat z){return NSInsetRect(b,z,z);}
static NSBezierPath *roundbox(NSRect b,CGFloat radius){
    return [NSBezierPath bezierPathWithRoundedRect:b xRadius:radius yRadius:radius];
}
static void fill(NSRect b,int c,CGFloat r=0,CGFloat a=1){
    [ink(c,a) setFill];if(r)[roundbox(b,r) fill];else [NSBezierPath fillRect:b];
}
static void edge(NSRect b,int c,CGFloat r=0,CGFloat w=1,CGFloat a=1){
    [ink(c,a) setStroke];auto p=roundbox(inset(b,w*.5),r);p.lineWidth=w;[p stroke];
}
static void grad(NSRect b,CGFloat r,int top,int bottom,CGFloat deg=90){
    auto *g=[[NSGradient alloc] initWithStartingColor:ink(top) endingColor:ink(bottom)];
    [g drawInBezierPath:roundbox(b,r) angle:deg];
}
static void seg(CGFloat x,CGFloat y,CGFloat a,CGFloat b,int c,CGFloat width=1,CGFloat opacity=1){
    [ink(c,opacity) setStroke];auto p=[NSBezierPath bezierPath];p.lineWidth=width;
    [p moveToPoint:NSMakePoint(x,y)];[p lineToPoint:NSMakePoint(a,b)];[p stroke];
}
static void dot(CGFloat x,CGFloat y,CGFloat r,int c,CGFloat a=1){
    [ink(c,a) setFill];[[NSBezierPath bezierPathWithOvalInRect:R(x-r,y-r,2*r,2*r)]fill];
}
static void halo(NSRect b,int c,CGFloat rad,CGFloat a=.42){
    [NSGraphicsContext saveGraphicsState];NSShadow*s=[NSShadow new];s.shadowBlurRadius=rad;
    s.shadowOffset=NSMakeSize(0,0);s.shadowColor=ink(c,a);[s set];fill(b,c,2,a);[NSGraphicsContext restoreGraphicsState];
}
static void typeIn(NSString *txt,NSRect b,CGFloat size,int c,NSFontWeight weight=NSFontWeightMedium,NSTextAlignment alignment=NSTextAlignmentCenter,BOOL mono=NO,CGFloat spacing=0){
    if(!txt.length)return;
    NSFont*f=mono?[NSFont monospacedSystemFontOfSize:size weight:weight]:[NSFont systemFontOfSize:size weight:weight];
    auto *p=[NSMutableParagraphStyle new];p.alignment=alignment;p.lineBreakMode=NSLineBreakByTruncatingTail;
    NSDictionary *opts=@{NSFontAttributeName:f,NSForegroundColorAttributeName:ink(c),NSParagraphStyleAttributeName:p,NSKernAttributeName:@(spacing)};
    CGFloat line=ceil(f.ascender-f.descender+f.leading);
    b.origin.y+=round((b.size.height-line)*.5);b.size.height=line+3;
    [txt drawInRect:b withAttributes:opts];
}
static void bezel(NSRect b,CGFloat r=5){
    fill(NSOffsetRect(b,0,1),0xffffff,r,.78);
    grad(b,r,0x171b1d,0x697073);fill(inset(b,1.25),0x111819,r-1);
}
static void led(CGFloat x,CGFloat y,int c,BOOL on){
    dot(x,y+.7,4.4,kPaper,.6);dot(x,y,4.4,0x343b3d);dot(x,y-.15,3.2,0x192021);
    if(on)halo(R(x-3,y-3,6,6),c,6,.83);
    dot(x,y,2.65,c,on?1:.18);dot(x-.6,y-.9,1.1,kPaper,on?.83:.26);
}
static void engrave(CGFloat x,CGFloat y,CGFloat w,CGFloat h){
    fill(R(x+(w<=1?.75:0),y+(w>1?.75:0),w,h),0xffffff,0,.55);fill(R(x,y,w,h),0x657071,0,.42);
}
static void screw(CGFloat x,CGFloat y,BOOL slope){
    dot(x,y+.5,3.9,kPaper);dot(x,y,3.7,0x818788);grad(R(x-3,y-3,6,6),3,0xe2e5e0,0x929896);
    double d=slope?1.2:-1.2;seg(x-1.7,y-d,x+1.7,y+d,0x464b4c,.86);
}
static NSString *compactName(NSString *name){
    if([name isEqual:@"网易云音乐"])return @"网易云";
    if([name isEqual:@"DaVinci Resolve"])return @"达芬奇";
    if([name hasPrefix:@"MacBook Pro"])return @"内置";


    if([name containsString:@"AirPods"])return @"AirPods";
    return name;
}
@interface Chassis:NSView { @public int page; }
@end
@implementation Chassis
-(BOOL)isFlipped{return YES;}
-(BOOL)isOpaque{return YES;}
-(BOOL)mouseDownCanMoveWindow{return YES;}
-(void)drawRect:(NSRect)rect{
    grad(self.bounds,0,0xe4e5df,0xb9bdbb);
    // Fine brushed aluminium and bevels are drawn once on the static backing layer.
    uint32_t seed=10243;
    for(int i=0;i<H*2;i++){
        seed=seed*1664525u+1013904223u;
        fill(R(0,i*.5,W,.5),seed&32?0xffffff:0x606865,0,(seed&15)*.0029);
    }
    edge(self.bounds,0x969f9e,0,1);edge(inset(self.bounds,1),0xf6f6ec,0,1,.68);
    for(int x:{9,457}){screw(x,10,x==9);screw(x,H-10,x!=9);}
    typeIn(@"LSX",R(14,7,63,30),25,kDark,NSFontWeightBlack,NSTextAlignmentCenter,NO,-1.35);
    typeIn(@"DECK",R(20,36,53,13),9,kDark,NSFontWeightBold,NSTextAlignmentCenter,YES,2.8);
    bezel(R(86,10,262,42),6);
    typeIn(@"总开关",R(350,17,48,25),11,kText,NSFontWeightSemibold);
    for(int i=0;i<3;i++){
        int x=14+i*84;
        if(i)engrave(x,133,.8,235);
        typeIn([NSString stringWithFormat:@"CH  %02d",page*3+i+1],R(x+7,132,70,18),10,kDark,NSFontWeightBold,NSTextAlignmentCenter,YES,.6);
    }
    engrave(267,128,1,246);engrave(360,133,.8,235);
    typeIn(@"无线缓冲",R(269,131,91,21),12,kText,NSFontWeightBold);
    typeIn(@"音箱音量",R(362,131,89,21),12,kText,NSFontWeightBold);
    engrave(15,378,436,.9);engrave(15,426,436,.9);
}
@end

@interface Display:NSView{
@public
    int level;
    BOOL amber,dim,milliseconds;
}
-(void)show:(int)number dimmed:(BOOL)flag;
@end
@implementation Display
-(BOOL)isFlipped{return YES;}
-(void)show:(int)n dimmed:(BOOL)flag{if(level==n&&dim==flag)return;level=n;dim=flag;self.needsDisplay=YES;}
-(void)drawRect:(NSRect)dirty{
    NSRect b=self.bounds;bezel(inset(b,1),5);
    int c=amber?kGold:kIce;
    fill(inset(b,3),c,3,dim?.018:.055);
    NSString *s=level<0?@"—":[NSString stringWithFormat:@"%d",level];
    [NSGraphicsContext saveGraphicsState];
    auto shadow=[NSShadow new];shadow.shadowColor=ink(c,.55);shadow.shadowOffset=NSZeroSize;shadow.shadowBlurRadius=4;
    if(!dim)[shadow set];
    typeIn(s,R(2,1,b.size.width-21,b.size.height-3),21,dim?0x83918b:c,NSFontWeightMedium,NSTextAlignmentRight,YES);
    typeIn(milliseconds?@"ms":@"%",R(b.size.width-(milliseconds?19:17),8,milliseconds?17:11,19),milliseconds?9.5:11,dim?0x83918b:c,NSFontWeightBold,NSTextAlignmentCenter,YES);
    [NSGraphicsContext restoreGraphicsState];
}
@end
enum class SwitchKind {key,menu,patch,rocker,power,monitor,spare};
@interface DeviceButton:NSButton{
@public
    SwitchKind kind;
    BOOL on,blink;
    NSString *legend;
    NSImage *badge;
}
-(void)show:(NSString*)s active:(BOOL)lit;
@end
@implementation DeviceButton
-(BOOL)isFlipped{return YES;}
-(BOOL)acceptsFirstMouse:(NSEvent*)e{return YES;}
-(void)show:(NSString*)s active:(BOOL)lit{
    if([legend isEqual:s]&&on==lit)return;legend=s;self.title=s;on=lit;self.needsDisplay=YES;
}
-(void)drawRect:(NSRect)dirty{
    NSRect b=inset(self.bounds,1.5);
    CGFloat w=self.bounds.size.width,h=self.bounds.size.height;
    BOOL down=self.highlighted;
    if(kind==SwitchKind::rocker||kind==SwitchKind::power){
        BOOL power=kind==SwitchKind::power;
        int glow=power?0xff7543:0x54edbe;
        bezel(b,6);
        fill(inset(b,2),on?(power?0x7a3925:0x20534c):0x252b2c,4);
        CGFloat half=floor((w-7)/2);
        CGFloat sx=on?w-half-4:4;
        NSRect cap=R(sx,4,half,h-8);
        CGFloat labelX=on?4:w-4-half;
        [NSGraphicsContext saveGraphicsState];
        if(on){NSShadow *s=[NSShadow new];s.shadowBlurRadius=5;s.shadowColor=ink(glow,.8);s.shadowOffset=NSZeroSize;[s set];}
        typeIn(on?(power?@"I":@"ON"):(power?@"O":@"OFF"),R(labelX,0,half,h),power?14:10,on?glow:0xa7aeac,NSFontWeightBold,NSTextAlignmentCenter,YES);
        [NSGraphicsContext restoreGraphicsState];
        fill(NSOffsetRect(cap,0,1),0x000000,3,.9);
        grad(cap,3,(power||(isAmber()&&on))?(on?0xff8d61:0xfc8957):0x8b9390,(power||(isAmber()&&on))?0xb73c19:0x4b5253);
        edge(cap,0xffffff,3,.7,.45);
        for(int i=-1;i<=1;i++){
            CGFloat xx=NSMidX(cap)+i*3.5;
            seg(xx,NSMinY(cap)+5,xx,NSMaxY(cap)-5,0x151716,1,.52);
            seg(xx+.85,NSMinY(cap)+5,xx+.85,NSMaxY(cap)-5,0xffffff,.85,.5);
        }
        if(down)fill(cap,0x111717,3,.18);
        return;
    }
    if(kind==SwitchKind::spare){
        NSBezierPath *outline=roundbox(inset(b,1),6);
        CGFloat pat[]={3,3};[outline setLineDash:pat count:2 phase:0];outline.lineWidth=1;
        [ink(0x858d89) setStroke];[outline stroke];
        if(down)fill(b,0x242928,6,.15);
        CGFloat xx=w/2,yy=h*.5-14;
        dot(xx,yy+1,15,0xf4f4ee,.7);dot(xx,yy,15,0x858d8e,.48);
        seg(xx-7,yy,xx+7,yy,kSoft,1.7);seg(xx,yy-7,xx,yy+7,kSoft,1.7);
        typeIn(@"加通道",R(0,yy+21,w,19),12,kSoft,NSFontWeightSemibold);
        return;
    }
    BOOL black=kind==SwitchKind::monitor||kind==SwitchKind::patch||on;
    BOOL arrow=kind==SwitchKind::menu||kind==SwitchKind::patch;
    BOOL hasIcon=badge!=nil;
    CGFloat l=hasIcon?24:arrow?5:3;
    fill(NSOffsetRect(b,0,1),0xfffffa,5,.62);fill(b,0x4a5050,5);
    auto cap=NSInsetRect(b,1,1);cap.size.height-=down?0:1.5;if(down)cap.origin.y+=.4;
    if(black)grad(cap,4,on?0x286357:0x525a5b,on?0x18473f:0x292e30);
    else grad(cap,4,down?0xb2b7b4:0xf7f7f2,down?0xd4d7d5:0xc8cbc8);
    edge(cap,0xffffff,4,.65,black?.28:.65);
    if(badge){
        auto iconBox=R(5,round((h-17)*.5)-.5,17,17);
        [badge drawInRect:iconBox fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:self.enabled?1:.5 respectFlipped:YES hints:nil];
        neutralBadge(iconBox);
    }
    int textColor=!self.enabled?0x858b8a:on?(isAmber()?0x202020:kIce):black?0xf2f3ee:kText;
    typeIn(legend,R(l,down?.2:-.8,w-l-(arrow?14:3),h),kind==SwitchKind::menu&&w<88?11:12,textColor,NSFontWeightSemibold);
    if(arrow){
        seg(w-14,h/2-2,w-11,h/2+1,textColor,1.2);seg(w-11,h/2+1,w-8,h/2-2,textColor,1.2);
    }
    if(down&&black)fill(cap,0x14201e,4,.23);
}
@end

// One detent on a physical mouse always changes one step. Precise devices
// generate many small samples per gesture. Accumulate them but discard inertia.
struct Wheel {
    double remainder=0,stamp=-1,lastStep=-1;
    int step(double dy,double dx,double now,bool precise,bool inverted,bool momentum,bool speaker,bool began=false){
        if(momentum||!std::isfinite(dy)||dy==0||fabs(dx)>fabs(dy))return 0;
        if(!precise){remainder=0;return (inverted?-dy:dy)>0?1:-1;}
        if(began||now-stamp>.24||dy*remainder<0)remainder=0;
        stamp=now;remainder+=dy;
        double threshold=speaker?13.:7.;
        if(fabs(remainder)<threshold||(speaker&&now-lastStep<.056))return 0;
        int sign=remainder>0?1:-1;
        lastStep=now;remainder=fmod(remainder,threshold);
        return sign;
    }
};
@interface MenuReadout:NSTextField{
@public
    Wheel wheel;
    void (^increment)(int);
}
@end
@implementation MenuReadout
-(void)scrollWheel:(NSEvent*)e{
    int delta=wheel.step(e.scrollingDeltaY,e.scrollingDeltaX,e.timestamp,e.hasPreciseScrollingDeltas,e.isDirectionInvertedFromDevice,e.momentumPhase!=NSEventPhaseNone,true,e.phase==NSEventPhaseBegan);
    if(delta&&increment)increment(delta);
}
@end
@interface LevelControl:NSSlider{
@public
    BOOL rotary,hardware,dragging,stepped;
    double lastWheelPreset;
    Wheel wheel;
    double startValue;
    NSPoint began;
}
@end
@implementation LevelControl
-(BOOL)isFlipped{return YES;}
-(BOOL)acceptsFirstMouse:(NSEvent*)e{return YES;}
-(BOOL)acceptsFirstResponder{return YES;}
-(void)sendLevel:(double)number{
    if(!self.enabled)return;
    NSInteger q=(NSInteger)lround(std::clamp(number,self.minValue,self.maxValue));
    if(q!=self.integerValue){
        self.integerValue=q;self.needsDisplay=YES;[self sendAction:self.action to:self.target];
    }
}
-(void)scrollWheel:(NSEvent*)e{
    if(!self.enabled||dragging)return;
    int n=wheel.step(e.scrollingDeltaY,e.scrollingDeltaX,e.timestamp,e.hasPreciseScrollingDeltas,e.isDirectionInvertedFromDevice,e.momentumPhase!=NSEventPhaseNone,hardware,e.phase==NSEventPhaseBegan);
    if(n&&(!stepped||!e.hasPreciseScrollingDeltas||e.timestamp-lastWheelPreset>.20||e.phase==NSEventPhaseBegan)){
        lastWheelPreset=e.timestamp;[self sendLevel:self.integerValue+n];
    }
}
-(void)mouseDown:(NSEvent*)e{
    if(!self.enabled)return;[self.window makeFirstResponder:self];
    began=[self convertPoint:e.locationInWindow fromView:nil];startValue=self.doubleValue;dragging=YES;
    if(stepped){
        if(e.clickCount>=2){[self sendLevel:1];dragging=NO;return;}
        double target=2.*(1.-(began.y-16.)/(NSHeight(self.bounds)-32.));
        if(fabs(target-startValue)>.24){[self sendLevel:target];startValue=self.doubleValue;}
        return;
    }
    if(e.clickCount==2&&rotary){[self sendLevel:100];dragging=NO;return;}
    if(!rotary&&!hardware){
        double span=NSHeight(self.bounds)-30;
        double y=15+span*(1-startValue/100.);
        if(fabs(y-began.y)>13){[self sendLevel:100.*(1-(began.y-15)/span)];startValue=self.doubleValue;}
    }
}
-(void)mouseDragged:(NSEvent*)e{
    if(!dragging||!self.enabled)return;
    NSPoint q=[self convertPoint:e.locationInWindow fromView:nil];
    double delta=began.y-q.y+(rotary?.5*(q.x-began.x):0);
    if(stepped){[self sendLevel:2.*(1.-(q.y-16.)/(NSHeight(self.bounds)-32.))];return;}
    [self sendLevel:startValue+delta*(rotary?.83:100./(NSHeight(self.bounds)-30))*(e.modifierFlags&NSEventModifierFlagShift?.25:1.)];
}
-(void)mouseUp:(NSEvent*)e{dragging=NO;}
-(BOOL)accessibilityPerformIncrement{if(!self.enabled)return NO;[self sendLevel:self.doubleValue+1];return YES;}
-(BOOL)accessibilityPerformDecrement{if(!self.enabled)return NO;[self sendLevel:self.doubleValue-1];return YES;}
-(void)keyDown:(NSEvent*)e{
    switch(e.keyCode){
        case 123:case 125:[self sendLevel:self.doubleValue-1];break;
        case 124:case 126:[self sendLevel:self.doubleValue+1];break;
        default:[super keyDown:e];break;
    }
}
-(void)drawRect:(NSRect)dirty{
    CGFloat w=NSWidth(self.bounds),h=NSHeight(self.bounds),v=self.doubleValue*.01;
    if(rotary){
        CGFloat x=w/2,y=h/2+2;
        for(int j=0;j<=20;j++){
            double phi=(135+270.*j/20)*M_PI/180,r=j%5==0?30:27.5;
            seg(x+cos(phi)*24.5,y+sin(phi)*24.5,x+cos(phi)*r,y+sin(phi)*r,j==20?kSignal:kSoft,j%5==0?1.65:1);
        }
        dot(x,y+2,22,0x172224,.36);dot(x,y,21,0x111618);
        grad(R(x-20,y-20,40,40),20,0x6e7473,0x14181b);
        for(int i=0;i<36;i++){
            double phi=i*M_PI/18;
            seg(x+cos(phi)*17,y+sin(phi)*17,x+cos(phi)*20,y+sin(phi)*20,0x0f1111,.9,.65);
        }
        grad(R(x-17,y-17,34,34),17,0x535a5d,0x22282a,60);
        edge(R(x-17,y-17,34,34),0x9da39f,17,.65,.7);
        double a=(135+270*v)*M_PI/180;
        seg(x+cos(a)*6,y+sin(a)*6,x+cos(a)*17,y+sin(a)*17,isAmber()?kSignal:0xefeee6,2.5);
        dot(x,y,2.5,0x181d1f);
        return;
    }
    CGFloat x=stepped?27:33,span=h-(stepped?32:30),at=stepped?16+round(span*(1-self.doubleValue*.5)):15+round(span*(1-v));
    if(stepped){
        NSArray *icons=@[@"hourglass",@"headphones",@"bolt.fill"];
        for(int j=0;j<3;j++){
            CGFloat y=16+round(span*j*.5);BOOL active=self.integerValue==2-j;
            fill(R(x-19,y-1,12,2),0xffffff,.7,.7);
            fill(R(x-19,y-1.5,12,2),active?0x151715:0x6a7071,.7);
            fill(R(x+7,y-1,10,2),0xffffff,.7,.65);
            fill(R(x+7,y-1.5,10,2),active?0x151715:0x6a7071,.7);
            CGFloat cx=59;
            dot(cx,y+.5,12.3,0xffffff,.62);
            dot(cx,y,12,active?0x23282a:0x777d7e);
            dot(cx,y,11,active?0x171b1d:0xd8dbd8);
            NSImage *icon=[[NSImage imageWithSystemSymbolName:icons[j] accessibilityDescription:nil] imageWithSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPointSize:13 weight:NSFontWeightBold]];
            int tone=active?kIce:kSoft;
            NSImageSymbolConfiguration *tint=[NSImageSymbolConfiguration configurationWithPaletteColors:@[ink(tone)]];
            icon=[icon imageWithSymbolConfiguration:tint];
            auto sz=icon.size;CGFloat scale=std::min(17./sz.width,16./sz.height);
            auto place=R(cx-sz.width*scale/2,y-sz.height*scale/2,sz.width*scale,sz.height*scale);
            [icon drawInRect:place fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1. respectFlipped:YES hints:nil];
        }
        for(int i=0;i<2;i++){
            CGFloat y=16+round(span*(.25+.5*i));
            for(int j=-1;j<=1;j++){
                seg(x-11,y+j*4,x-7,y+j*4,kSoft,1,.52);
                seg(x+7,y+j*4,x+11,y+j*4,kSoft,1,.52);
            }
        }
    }else for(int i=0;i<=20;i++){
        CGFloat y=round(15+span*i/20.)+.5,b=i%5==0?13:(i%2==0?9:6);
        seg(x-8-b,y,x-8,y,kSoft,1,.87);
        seg(x+8,y,x+8+b,y,kSoft,1,.87);
        if(!(i%5))typeIn([NSString stringWithFormat:@"%d",100-5*i],R(x+24,y-7,24,13),9,kSoft,NSFontWeightMedium,NSTextAlignmentLeft,YES);
    }
    fill(R(x-4,10,8,h-19),0xf6f7f0,4);fill(R(x-4,9,8,h-19),0x757b78,4);fill(R(x-3,10,6,h-21),0x1e2424,3);
    auto plate=R(x-17,at-12,34,24);
    fill(NSOffsetRect(inset(plate,-.5),.7,2.2),0x151d20,3,.35);
    grad(plate,3,hardware?0xff9d66:0x686f72,hardware?0xb73613:0x161c20);
    edge(plate,hardware?0x923814:0x1e2427,3,.85);
    grad(R(x-15,at-8,30,16),1,hardware?0xdd4415:0x222b2e,hardware?0xff7640:0x485058);
    for(int j:{-8,-5,5,8}){seg(x-14,at+j,x+14,at+j,0x080b0b,.85,.34);seg(x-14,at+j+.8,x+14,at+j+.8,0xffffff,.55,.42);}
    fill(R(x-16,at-1,32,2.3),hardware?0xfff4dd:0xb9faee,.6);
    if(!self.enabled)fill(plate,0xcdd0cb,3,.52);
}
@end
struct Lamp {
    float seen=0,hold=0;
    int ticks=0;
    int n=0,oldPeak=0;
    bool update(float level,int steps){
        float energy=level>.001f?std::clamp(1.f+20.f*log10f(level)/48.f,0.f,1.f):0.f;
        seen=std::max(energy,seen-.069f);
        if(energy>=hold){hold=energy;ticks=8;}
        else if(ticks>0)ticks--;else hold=std::max(0.f,hold-.047f);
        int k=(int)round(seen*steps),p=(int)round(hold*steps);
        bool changed=k!=n||oldPeak!=p;n=k;oldPeak=p;return changed;
    }
};
@interface BridgeView:NSView{
@public
    Lamp leds[4];
}
-(void)send:(StereoReadout)s heard:(StereoReadout)h;
@end
@implementation BridgeView
-(BOOL)isFlipped{return YES;}
-(void)send:(StereoReadout)s heard:(StereoReadout)h{
    float f[]={s.l,s.r,h.l,h.r};BOOL need=NO;
    for(int j=0;j<4;j++)need|=leds[j].update(f[j],28);
    if(need)self.needsDisplay=YES;
}
-(void)drawRect:(NSRect)rect{
    bezel(R(0,0,436,62),6);
    fill(R(218,7,1,48),0x354244);
    for(int z=0;z<2;z++){
        int x=z*218;
        typeIn(z?@"播出估算":@"发送电平",R(x+12,4,95,17),10,z?kGold:kIce,NSFontWeightSemibold,NSTextAlignmentLeft);
        typeIn(z?@"LSX II":@"AIRPLAY 2",R(x+99,4,106,17),9,0x97a9a6,NSFontWeightMedium,NSTextAlignmentRight,YES,.7);
        for(int j=0;j<2;j++){
            int y=23+10*j;
            typeIn(j?@"R":@"L",R(x+9,y-2,10,10),8,0xb2bfba,NSFontWeightBold,NSTextAlignmentCenter,YES);
            auto& l=leds[z*2+j];
            for(int i=0;i<28;i++){
                BOOL active=i<l.n||i==l.oldPeak-1;
                int c=i>=27?0xff543c:(i>=23?0xffbc4f:(i>=18?0xade671:0x55ecab));
                NSRect bulb=R(x+22+6.6*i,y,5.3,6.7);
                fill(bulb,c,.95,active?1:.113);
                if(active)fill(R(bulb.origin.x+.65,y+1,4,1.4),0xffffff,.4,.21);
            }
        }
        for(int mark:{-48,-36,-24,-12,-6,0}){
            float px=x+23+(48+mark)*3.72;
            typeIn([NSString stringWithFormat:@"%d",mark],R(px-12,42,25,14),8.2,0x859996,NSFontWeightMedium,NSTextAlignmentCenter,YES);
        }
    }
}
@end
@interface ChannelLamp:NSView{
@public
    Lamp value;
}
-(void)show:(float)n;
@end
@implementation ChannelLamp
-(BOOL)isFlipped{return YES;}
-(void)show:(float)n{if(value.update(n,11))self.needsDisplay=YES;}
-(void)drawRect:(NSRect)rect{
    bezel(R(0,0,9,56),3);
    for(int i=0;i<11;i++){
        int c=i==10?0xff532e:(i>7?0xffca57:0x5fe7ac);
        fill(R(2,49.5-i*4.65,5,3.7),c,.55,(i<value.n||i==value.oldPeak-1)?1:.12);
    }
}
@end
@interface DeckScreen:NSView{
@public
    NSString *primary,*secondary;
    int light;
}
-(void)line:(NSString*)a info:(NSString*)b tint:(int)t;
@end
@implementation DeckScreen
-(BOOL)isFlipped{return YES;}
-(void)line:(NSString*)a info:(NSString*)b tint:(int)t{
    if([primary isEqual:a]&&[secondary isEqual:b]&&light==t)return;
    primary=a;secondary=b;light=t;self.needsDisplay=YES;
    self.toolTip=[NSString stringWithFormat:@"%@ · %@",a,b];
    self.accessibilityElement=YES;self.accessibilityRole=NSAccessibilityStaticTextRole;self.accessibilityLabel=self.toolTip;
}
-(void)drawRect:(NSRect)rect{
    led(11,12,light,YES);typeIn(primary,R(23,0,223,21),12.2,light,NSFontWeightBold,NSTextAlignmentLeft);
    typeIn(secondary,R(23,18,224,18),10.5,0xbdcbc6,NSFontWeightMedium,NSTextAlignmentLeft);
}
@end

// The status item and the menu header use the same brushed rocker as the deck.
static NSImage *switchGlyph(BOOL active,BOOL pending){
    auto *img=[NSImage imageWithSize:NSMakeSize(34,18) flipped:YES drawingHandler:^BOOL(NSRect b){
        NSRect shell=R(1,1.5,32,15);
        fill(shell,0x1c2022,5);edge(shell,0xffffff,5,.65,.52);
        int c=pending?kGold:kIce;
        CGFloat x=active?18:3,mid=active?10:24;
        if(active||pending)fill(R(mid-6,3.5,12,11),c,3,.12);
        CGFloat counts[]={3,6,10,6,4};
        for(int i=0;i<5;i++){
            CGFloat h=active||pending?counts[i]:2;
            fill(R(mid-4.75+i*2,9-h*.5,1.35,h),active||pending?c:0xb5b7b5,.6);
        }
        grad(R(x,3,13,12),3,active?(isAmber()?0xff8d61:0xeeeeea):0xb8bcb9,active&&isAmber()?0xb73c19:0x747c7d);
        for(int i=0;i<3;i++)seg(x+4+i*2.5,6,x+4+i*2.5,12,0x131717,.7,.6);
        return YES;
    }];
    [img setTemplate:NO];return img;
}
@interface RackHeader:NSView
@end
@implementation RackHeader
-(BOOL)isFlipped{return YES;}
-(void)drawRect:(NSRect)dirty{
    grad(inset(self.bounds,1),8,0xe4e5df,0xb9bdbb);
    edge(inset(self.bounds,1),0x969f9e,8,.75);
    bezel(R(8,7,190,42),5);engrave(9,54,244,1);
    bezel(R(8,61,144,32),5);
}
@end


// A two-position slide switch. Positions stay fixed when the engraved lever
// moves. Commit only on mouse-up, so passing across the slot cannot reroute audio.
@interface AllSoundsSwitch:NSButton {
@public
    BOOL routed;
@private
    BOOL held,moved;
    CGFloat origin,thumb;
}
-(void)reflect:(BOOL)active;
@end
@implementation AllSoundsSwitch
-(BOOL)isFlipped{return YES;}
-(BOOL)acceptsFirstMouse:(NSEvent*)event{return YES;}
-(BOOL)acceptsFirstResponder{return YES;}
-(void)reflect:(BOOL)state{
    routed=state;
    self.title=state?@"全部声音 已开":@"全部声音 已关";
    self.accessibilityLabel=self.title;
    self.needsDisplay=YES;
}
-(void)commit:(BOOL)desired{
    if(self.enabled&&desired!=routed)[self sendAction:self.action to:self.target];
    self.needsDisplay=YES;
}
-(void)mouseDown:(NSEvent*)event{
    if(!self.enabled)return;
    [self.window makeFirstResponder:self];
    held=YES;moved=NO;
    origin=[self convertPoint:event.locationInWindow fromView:nil].x;
    thumb=routed?1.:0.;self.needsDisplay=YES;
}
-(void)mouseDragged:(NSEvent*)event{
    if(!held)return;
    CGFloat x=[self convertPoint:event.locationInWindow fromView:nil].x;
    if(fabs(x-origin)>3)moved=YES;
    if(moved){thumb=std::clamp<CGFloat>((x-110.)/42.,0.,1.);self.needsDisplay=YES;}
}
-(void)mouseUp:(NSEvent*)event{
    if(!held)return;
    held=NO;self.needsDisplay=YES;
    NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(!NSPointInRect(p,NSInsetRect(self.bounds,-5,-9)))return;
    // Click a detent or its label to select it. Clicking the title toggles.
    BOOL desired=p.x<65&&!moved?!routed:fabs(p.x-131.)<4&&!moved?!routed:p.x>=131.;
    [self commit:desired];
}
-(void)keyDown:(NSEvent*)event{
    if(event.keyCode==123||event.keyCode==124){[self commit:event.keyCode==124];return;}
    [super keyDown:event];
}
-(void)drawRect:(NSRect)dirty{
    CGFloat t=held?thumb:(routed?1.:0.);
    BOOL lit=held?t>.5:routed;
    typeIn(@"全部声音",R(0,0,64,41),12.5,kText,NSFontWeightBold);
    NSRect base=R(65,3,132,35);
    bezel(base,6);
    fill(inset(base,2),lit?0x20534c:0x252b2c,4);
    typeIn(@"关",R(67,0,23,41),11.5,lit?0xa7aeac:0xf6f7f0,NSFontWeightBold);
    typeIn(@"开",R(172,0,23,41),11.5,lit?kIce:0xa7aeac,NSFontWeightBold);
    fill(R(90,7,82,28),0x0b1011,4);edge(R(90,7,82,28),0x818788,4,.8,.6);
    fill(R(99,18,64,5),0x383f40,2.5);
    if(t>0)fill(R(100,19,t*55,3),kIce,1.5,.83);
    for(int x:{99,163})dot(x,20.5,2.2,lit?kIce:0x818788,lit?.85:.45);
    NSRect cap=R(92+round(t*42),8,36,25);
    fill(NSOffsetRect(cap,0,1.2),0x000000,3,.8);
    BOOL hot=lit&&isAmber();
    grad(cap,3,hot?0xff8d61:0xd4d7d5,hot?0xb73c19:0x62696a);
    edge(cap,0xffffff,3,.8,.66);
    int middle=(int)NSMidX(cap);
    for(int j=-2;j<=2;j++){
        CGFloat x=middle+j*4.;
        seg(x,12,x,29,0x151716,1.25,.69);
        seg(x+1,12,x+1,29,0xffffff,.8,.62);
    }
    if(held||self.highlighted)fill(cap,0x111717,3,.13);
}
@end
