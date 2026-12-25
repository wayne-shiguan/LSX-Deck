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
// A diffuse light above the left shoulder of the desk. The footprint is
// offset in view space so that a moving fader and its shadow share one origin.
static void cast(NSRect b,CGFloat r,CGFloat dx,CGFloat dy,CGFloat blur,CGFloat alpha){
    // Feather the entire footprint, not just the edge of an opaque patch.
    NSRect foot=NSOffsetRect(b,dx,dy);
    for(int j=0;j<9;++j){
        CGFloat t=(j-4)*.25,expand=blur*t;
        fill(inset(foot,-expand),0x0b0d0d,std::max(.45,r+expand),alpha*(.145-.09*t*t));
    }
}
// Soft occlusion from the edge of a socket. All views use flipped coordinates.
static void well(NSRect b,CGFloat r,CGFloat falloff,CGFloat strength){
    if(NSIsEmptyRect(b))return;
    [NSGraphicsContext saveGraphicsState];[roundbox(b,r) addClip];
    CGFloat x=NSMinX(b),y=NSMinY(b),w=NSWidth(b),h=NSHeight(b);
    CGFloat f=std::min({falloff,h*.7,w*.7});
    auto shade=[](NSRect z,CGFloat a,CGFloat direction){
        auto g=[[NSGradient alloc]initWithStartingColor:rgb(0x030509,a) endingColor:rgb(0x040609,0)];
        [g drawInRect:z angle:direction];
    };
    shade(R(x,y,w,f),strength,90);
    shade(R(x,y,.65*f,h),strength*.75,0);
    shade(R(x+w-.48*f,y,.48*f,h),strength*.46,180);
    shade(R(x,y+h-.41*f,w,.41*f),strength*.30,270);
    [NSGraphicsContext restoreGraphicsState];
}
// Satin moulding catches a narrow line of light on its top / left radius.
static void crown(NSRect b,CGFloat r,CGFloat light){
    [NSGraphicsContext saveGraphicsState];[roundbox(b,r) addClip];
    CGFloat x=NSMinX(b),y=NSMinY(b),w=NSWidth(b),h=NSHeight(b);
    auto highlight=[[NSGradient alloc] initWithStartingColor:rgb(0xfffcf5,light) endingColor:rgb(0xfffcf5,0)];
    [highlight drawInRect:R(x,y,w,2.6) angle:90];
    [highlight drawInRect:R(x,y,1.9,h) angle:0];
    auto side=[[NSGradient alloc] initWithStartingColor:rgb(0x090904,.26) endingColor:rgb(0x090904,0)];
    [side drawInRect:R(x+w-2.45,y,2.45,h) angle:180];
    [side drawInRect:R(x,y+h-1.65,w,1.65) angle:270];
    [NSGraphicsContext restoreGraphicsState];
}
// Missing system fonts during a font service reload must never abort a draw.
static NSDictionary *textStyle(NSFont *font,NSColor *color,NSParagraphStyle *paragraph,CGFloat spacing){
    if(!font||!color||!paragraph||!std::isfinite(spacing))return nil;
    return @{NSFontAttributeName:font,NSForegroundColorAttributeName:color,
             NSParagraphStyleAttributeName:paragraph,NSKernAttributeName:@(spacing)};
}
static void typeIn(NSString *txt,NSRect b,CGFloat size,int c,NSFontWeight weight=NSFontWeightMedium,NSTextAlignment alignment=NSTextAlignmentCenter,BOOL mono=NO,CGFloat spacing=0){
    if(!txt.length||NSIsEmptyRect(b)||!std::isfinite(size)||size<=0)return;
    NSFont *f=mono?[NSFont monospacedSystemFontOfSize:size weight:weight]:nil;
    if(!f)f=[NSFont systemFontOfSize:size weight:weight]?:[NSFont labelFontOfSize:size];
    auto *p=[NSMutableParagraphStyle new];p.alignment=alignment;p.lineBreakMode=NSLineBreakByTruncatingTail;
    NSDictionary *opts=textStyle(f,ink(c),p,spacing);
    if(!opts)return;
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
    if([name isEqual:@"Apple Music"])return @"音乐";
    if([name isEqual:@"DaVinci Resolve"])return @"达芬奇";
    if([name hasPrefix:@"MacBook Pro"])return @"内置";


    if([name containsString:@"AirPods"])return @"AirPods";
    return name;
}
#include "Hardware.hpp"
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
        int x=14+i*108;
        if(i)engrave(x,166,.8,186);
        typeIn([NSString stringWithFormat:@"CH  %02d",page*3+i+1],R(x+4,162,100,18),10,kDark,NSFontWeightBold,NSTextAlignmentCenter,YES,.8);
    }
    engrave(15,160,319,.85);engrave(340,128,1,226);
    typeIn(@"音箱音量",R(341,128,111,21),12.5,kText,NSFontWeightBold);
    engrave(15,359,436,.9);
    bezel(R(127,397,98,31),5);
    engrave(340,364,1,62);
    typeIn(@"缓冲",R(343,363,32,24),11.5,kText,NSFontWeightBold);
    engrave(15,431,436,.9);
}
@end

@interface Display:NSView{
@public
    int level;
    BOOL dim,milliseconds;
}
-(void)show:(int)number dimmed:(BOOL)flag;
@end
@implementation Display
-(BOOL)isFlipped{return YES;}
-(BOOL)isAccessibilityElement{return YES;}
-(NSString*)accessibilityRole{return NSAccessibilityStaticTextRole;}
-(NSString*)accessibilityLabel{return milliseconds?@"发送缓冲":@"音箱读数";}
-(id)accessibilityValue{return level<0?@"无读数":[NSString stringWithFormat:@"%d%@",level,milliseconds?@" ms":@"%"];}
-(NSString*)accessibilityHelp{return self.toolTip;}
-(void)show:(int)n dimmed:(BOOL)flag{if(level==n&&dim==flag)return;level=n;dim=flag;self.needsDisplay=YES;}
-(void)drawRect:(NSRect)dirty{
    NSRect b=self.bounds;bezel(inset(b,1),5);
    int c=kIce;
    fill(inset(b,3),c,3,dim?.018:.055);
    NSString *s=level<0?@"—":[NSString stringWithFormat:@"%d",level];
    [NSGraphicsContext saveGraphicsState];
    auto shadow=[NSShadow new];shadow.shadowColor=ink(c,.55);shadow.shadowOffset=NSZeroSize;shadow.shadowBlurRadius=4;
    if(!dim)[shadow set];
    if(milliseconds){
        typeIn([s stringByAppendingString:@" ms"],R(1,-.6,NSWidth(b)-2,NSHeight(b)),12.5,c,NSFontWeightSemibold,NSTextAlignmentCenter,YES);
    }else{
        typeIn(s,R(2,1,b.size.width-23,b.size.height-3),21,dim?0x83918b:c,NSFontWeightMedium,NSTextAlignmentRight,YES);
        typeIn(@"%",R(b.size.width-20,8,13,19),11,dim?0x83918b:c,NSFontWeightBold,NSTextAlignmentCenter,YES);
    }
    [NSGraphicsContext restoreGraphicsState];
}
@end
enum class SwitchKind {key,menu,patch,rocker,power,monitor,spare};
@interface DeviceButton:NSButton{
@public
    SwitchKind kind;
    BOOL on,blink,rockerHeld,rockerRight;
    NSString *legend;
    NSImage *badge;
}
-(void)show:(NSString*)s active:(BOOL)lit;
@end
@implementation DeviceButton
-(BOOL)isFlipped{return YES;}
-(BOOL)acceptsFirstMouse:(NSEvent*)e{return YES;}
-(BOOL)rightAt:(NSEvent*)event{
    CGFloat x=[self convertPoint:event.locationInWindow fromView:nil].x-NSMidX(self.bounds);
    return fabs(x)<3?!on:x>0;
}
-(void)mouseDown:(NSEvent*)event{
    if(kind!=SwitchKind::rocker){[super mouseDown:event];return;}
    if(!self.enabled)return;
    rockerHeld=YES;rockerRight=[self rightAt:event];self.needsDisplay=YES;
}
-(void)mouseDragged:(NSEvent*)event{
    if(kind!=SwitchKind::rocker){[super mouseDragged:event];return;}
    if(!rockerHeld)return;
    rockerRight=[self rightAt:event];self.needsDisplay=YES;
}
-(void)mouseUp:(NSEvent*)event{
    if(kind!=SwitchKind::rocker){[super mouseUp:event];return;}
    if(!rockerHeld)return;
    rockerHeld=NO;self.needsDisplay=YES;
    if(!self.enabled||!NSPointInRect([self convertPoint:event.locationInWindow fromView:nil],self.bounds))return;
    if(on!=[self rightAt:event])[self sendAction:self.action to:self.target];
}
-(void)show:(NSString*)s active:(BOOL)lit{
    if([legend isEqual:s]&&on==lit)return;legend=s;self.title=s;on=lit;self.needsDisplay=YES;
}
-(void)drawRect:(NSRect)dirty{
    NSRect b=inset(self.bounds,1.5);
    CGFloat w=self.bounds.size.width,h=self.bounds.size.height;
    BOOL down=self.highlighted;
    if(kind==SwitchKind::rocker){
        keyBase(b);
        rockerFace(R(4,4,w/2-5,h-8.5),!on,(rockerHeld&&!rockerRight)||(down&&on),@"OFF",NO,kIce,NO);
        rockerFace(R(w/2+1,4,w/2-5,h-8.5),on,(rockerHeld&&rockerRight)||(down&&!on),@"ON",NO,kIce);
        return;
    }
    if(kind==SwitchKind::power){
        int glow=isAmber()?0xff7543:0x54edbe;
        bezel(b,6);
        fill(inset(b,2),on?(isAmber()?0x7a3925:0x154939):0x252b2c,4);
        well(inset(b,2),4,7,.9);
        CGFloat half=floor((w-7)/2);
        CGFloat sx=on?w-half-4:4;
        NSRect cap=R(sx,down?5.5:4,half,h-9.5);
        CGFloat labelX=on?4:w-4-half;
        [NSGraphicsContext saveGraphicsState];
        if(on){NSShadow *s=[NSShadow new];s.shadowBlurRadius=5;s.shadowColor=ink(glow,.8);s.shadowOffset=NSZeroSize;[s set];}
        typeIn(on?@"I":@"O",R(labelX,0,half,h),14,on?glow:0xa7aeac,NSFontWeightBold,NSTextAlignmentCenter,YES);
        [NSGraphicsContext restoreGraphicsState];
        cast(cap,3,.75,down?.5:2.25,2.2,.76);
        grad(cap,3,isAmber()?0xff8d61:0xfc7764,isAmber()?0xb73c19:0x981f1c);
        // Chamfered shoulder and ribbed grip, with a narrow reflected edge.
        grad(R(sx+1,NSMinY(cap)+2,half-2,NSHeight(cap)-5),2.2,
             isAmber()?0xff7640:0xeb4937,isAmber()?0xdd4415:0xb52c24);
        seg(sx+2,NSMinY(cap)+1.25,sx+half-2,NSMinY(cap)+1.25,0xfff4dd,.7,.65);
        seg(sx+2,NSMaxY(cap)-1.25,sx+half-2,NSMaxY(cap)-1.25,0x211617,.65,.46);
        if(down)well(cap,3,6,.71);
        else crown(cap,3,.48);
        edge(cap,0xffffff,3,.7,.45);
        for(int i=-1;i<=1;i++){
            CGFloat xx=NSMidX(cap)+i*3.5;
            seg(xx,NSMinY(cap)+5,xx,NSMaxY(cap)-5,0x151716,1.15,.58);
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
    fill(NSOffsetRect(b,0,1),0xfffffa,5,.62);grad(b,5,0x2b3031,0x515959);
    auto cap=NSInsetRect(b,1,1);cap.size.height-=1.85;if(down)cap.origin.y+=1.6;
    if(!down){
        cast(inset(cap,.65),4,.35,2.15,1.8,.76);
        grad(NSOffsetRect(cap,0,1.7),4,black?0x25292a:0xa9adaa,black?0x131718:0x727876);
    }
    if(black)grad(cap,4,on?0x286357:0x525a5b,on?0x18473f:0x292e30);
    else grad(cap,4,down?0xb2b7b4:0xf7f7f2,down?0xd4d7d5:0xc8cbc8);
    if(down)well(cap,4,5,.71);
    else crown(cap,4,black?.30:.64);
    edge(cap,0xffffff,4,.65,down?.15:black?.30:.67);
    if(badge){
        auto iconBox=R(5,round((h-17)*.5)+(down?.75:-.85),17,17);
        [badge drawInRect:iconBox fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:self.enabled?1:.5 respectFlipped:YES hints:nil];
    }
    int textColor=!self.enabled?0x858b8a:on?(isAmber()?0x202020:kIce):black?0xf2f3ee:kText;
    typeIn(legend,R(l,down?.72:-.88,w-l-(arrow?14:3),h),h<20?10:(kind==SwitchKind::menu&&w<88?11:12),textColor,NSFontWeightSemibold);
    if(arrow){
        CGFloat cy=h/2+(down?.72:-.88);
        seg(w-14,cy-2,w-11,cy+1,textColor,1.2);seg(w-11,cy+1,w-8,cy-2,textColor,1.2);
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
    NSInteger pressedSlot;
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
-(NSInteger)positionForPoint:(NSPoint)point{
    return NSPointInRect(point,self.bounds)?std::clamp<NSInteger>(floor(point.x*3./NSWidth(self.bounds)),0,2):-1;
}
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
        pressedSlot=[self positionForPoint:began];self.needsDisplay=YES;return;
    }
    if(e.clickCount==2&&rotary){[self sendLevel:100];dragging=NO;return;}
    if(!rotary&&!hardware){
        double span=NSHeight(self.bounds)-34;
        double y=15+span*(1-startValue/100.);
        if(fabs(y-began.y)>13){[self sendLevel:100.*(1-(began.y-15)/span)];startValue=self.doubleValue;}
    }
}
-(void)mouseDragged:(NSEvent*)e{
    if(!dragging||!self.enabled)return;
    NSPoint q=[self convertPoint:e.locationInWindow fromView:nil];
    double delta=began.y-q.y+(rotary?.5*(q.x-began.x):0);
    if(stepped){pressedSlot=[self positionForPoint:q];self.needsDisplay=YES;return;}
    [self sendLevel:startValue+delta*(rotary?.83:100./(NSHeight(self.bounds)-34))*(e.modifierFlags&NSEventModifierFlagShift?.25:1.)];
}
-(void)mouseUp:(NSEvent*)e{
    BOOL commit=dragging&&stepped;dragging=NO;
    if(!commit)return;
    NSInteger release=[self positionForPoint:[self convertPoint:e.locationInWindow fromView:nil]];
    if(release>=0)[self sendLevel:release];
    self.needsDisplay=YES;
}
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
        double a=(135+270*v)*M_PI/180,dx=cos(a),dy=sin(a);
        // Fixed overhead light and contact shadow. The raised index and
        // fluting turn with the cap, changing its silhouette only slightly.
        cast(R(x-20,y-20,40,40),20,1.7+.55*dx,4.7+.55*dy,4.4,.55);
        cast(R(x-20.35,y-20.35,40.7,40.7),20.35,.65,2.45,1.75,.54);
        dot(x,y+1.7,21,0x161a1b);
        grad(R(x-21,y-21,42,42),21,0x929692,0x15191a,64);
        edge(R(x-21,y-21,42,42),0x171c1c,21,.8);
        for(int i=0;i<40;i++){
            double phi=a+i*M_PI/20.;
            auto rib=[&](double t,int tone,double weight,double opacity){
                seg(x+cos(t)*16.5,y+sin(t)*16.5,x+cos(t)*20.35,y+sin(t)*20.35,tone,weight,opacity);
            };
            rib(phi+.032,0x0b0e0f,1.26,.78);
            rib(phi-.022,0xfafff6,.59,.10+.18*std::max(0.,-cos(phi)-sin(phi)));
        }
        dot(x,y+.45,17.65,0x171c1d);
        auto top=R(x-17,y-17,34,34);
        grad(top,17,0x575e60,0x1e2426,60);
        crown(top,17,.26);edge(top,0x9da39f,17,.62,.68);
        // A fine embossed line, its own soft shadow and a recessed centre.
        for(double r:{5.,8.5,12.,14.5})edge(R(x-r,y-r,2*r,2*r),0x131a19,r,.45,.23);
        auto mark=[&](double u,double z,int tone,double width,double opacity){
            seg(x+dx*5.7+u,y+dy*5.7+z,x+dx*17.6+u,y+dy*17.6+z,tone,width,opacity);
        };
        mark(.65+dx*.32,1.32+dy*.32,0x040707,4.05,.37);
        mark(0,0,0x0a0c0d,3.8,.8);
        mark(0,0,isAmber()?kSignal:0xe5e4db,2.55,1);
        mark(-.38,-.37,0xffffff,.79,.66);
        dot(x,y+.4,2.6,0xb2baba,.35);dot(x,y,2.6,0x141a1b);
        dot(x-.36,y-.64,1.63,0x0b1010,.62);
        return;
    }
    if(stepped){threePresetRocker(self.bounds,self.integerValue,dragging,pressedSlot);return;}
    CGFloat x=33,span=h-34,at=15+round(span*(1-v));
    for(int i=0;i<=20;i++){
        CGFloat y=round(15+span*i/20.)+.5,b=i%5==0?13:(i%2==0?9:6);
        seg(x-8-b,y,x-8,y,kSoft,1,.87);
        seg(x+8,y,x+8+b,y,kSoft,1,.87);
        if(!(i%5))typeIn([NSString stringWithFormat:@"%d",100-5*i],R(x+24,y-7,24,13),9,kSoft,NSFontWeightMedium,NSTextAlignmentLeft,YES);
    }
    auto track=R(x-4,9,8,h-23);
    fill(NSOffsetRect(track,0,1.1),0xf6f7f0,4);
    grad(track,4,0x383e3d,0x8d9591,0);
    fill(inset(track,.9),0x101414,3.1);
    seg(x+1.1,14,x+1.1,h-18,0x747873,.75,.50);
    well(inset(track,.8),3.2,4,.93);
    // The index stays at the scale mark. The skirt extends below the face.
    const bool warm=hardware&&isAmber();
    NSRect cap=R(x-16.6,at-11,33.2,21.25);
    [NSGraphicsContext saveGraphicsState];
    cast(inset(cap,.45),3.2,1.85,5.5,5,.57);
    cast(cap,3.4,.75,3.65,1.85,.46);
    auto skirt=R(x-16.7,at-9,33.4,22.5);
    grad(skirt,3.6,hardware?(warm?0xb73613:0x842827):0x484a4b,hardware?(warm?0x923814:0x45191a):0x161719);
    edge(skirt,0x251112,3.6,.6,.84);
    seg(x-13,at+12.25,x+12.8,at+12.25,0xcd9786,.45,.37);
    if(hardware){
        grad(cap,3.1,warm?0xff9d66:0xffa090,warm?0xb73613:0x971e16);
        [NSGraphicsContext saveGraphicsState];[roundbox(cap,3.1) addClip];
        // Shallow concavity. A cooler shaded slope and a warm reflection
        // near the front edge give the finger rest its thickness.
        grad(R(x-16.6,at-9.3,33.2,17.65),0,warm?0xb73c19:0xc1352c,warm?0xff7640:0xef5741);
        grad(R(x-16.6,at-7.6,33.2,14.95),0,warm?0xdd4415:0xb52c24,warm?0xff8d61:0xeb4937);
        for(int n=-16;n<=15;n++){
            seg(x-15,at+n*.5,x+15,at+n*.5,n%3?0x341012:0xfff4dd,.34,n%3?.045:.095);
        }
        [NSGraphicsContext restoreGraphicsState];
    }else grad(cap,3.1,0x393e40,0x616465);
    crown(cap,3.1,.36);
    edge(cap,0x301012,3.1,.64,.76);
    seg(x-13.6,at-10,x+13.4,at-10,0xfff4dd,.66,.63);
    for(double j:{-7.4,-4.8,4.8,7.4}){
        fill(R(x-14.5,at+j-.38,29,.96),0x571614,.44,.65);
        seg(x-14,at+j+.64,x+14,at+j+.64,0xfff0e5,.6,.57);
    }
    fill(R(x-16,at-1.35,32,2.78),0x501410,.44,.72);
    fill(R(x-15.87,at-.88,31.74,1.96),hardware?(warm?0xfff4dd:0xfff9ed):0xb9faee,.35);
    seg(x+14.45,at,x+16.2,at,0x351211,1.9,.20);
    if(!self.enabled)fill(cap,0xcdd0cb,3,.36);
    [NSGraphicsContext restoreGraphicsState];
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
// Only the lamps redraw at playback speed. Meter labels live in the
// stationary housing, so font attributes are not rebuilt on every packet.
@interface MeterLamps:NSView {
@public Lamp lamps[2];
}
-(void)show:(StereoReadout)v;
@end
@implementation MeterLamps
-(BOOL)isFlipped{return YES;}
-(void)show:(StereoReadout)v{
    bool left=lamps[0].update(v.l,22),right=lamps[1].update(v.r,22);
    if(left||right)self.needsDisplay=YES;
}
-(void)drawRect:(NSRect)rect{
    for(int j=0;j<2;j++){
        auto &l=lamps[j];
        for(int i=0;i<22;i++){
            bool active=i<l.n||i==l.oldPeak-1;
            int c=i>=21?0xff543c:(i>=18?0xffbc4f:(i>=14?0xade671:0x55ecab));
            NSRect b=R(i*4.95,1+11*j,3.95,7.5);
            fill(b,c,.85,active?1:.12);
            if(active)fill(R(NSMinX(b)+.5,NSMinY(b)+1,3,1.2),0xffffff,.35,.23);
        }
    }
}
@end
#include "Tuner.hpp"
@interface BridgeView:NSView {
@public
    MeterLamps *sides[2];
    SyncTuner *tuner;
}
-(void)send:(StereoReadout)s heard:(StereoReadout)h;
@end
@implementation BridgeView
-(BOOL)isFlipped{return YES;}
-(instancetype)initWithFrame:(NSRect)frame{
    if((self=[super initWithFrame:frame])){
        self.wantsLayer=YES;
        for(int i=0;i<2;i++){
            sides[i]=[[MeterLamps alloc] initWithFrame:R(i*300+19,21,109,21)];
            sides[i].wantsLayer=YES;[self addSubview:sides[i]];
        }
        tuner=[[SyncTuner alloc] initWithFrame:R(136,1,164,60)];
        tuner.wantsLayer=YES;[self addSubview:tuner];
    }
    return self;
}
-(void)send:(StereoReadout)s heard:(StereoReadout)h{
    [sides[0] show:s];[sides[1] show:h];[tuner animateNeedle];
}
-(void)drawRect:(NSRect)rect{
    bezel(R(0,0,436,62),6);
    for(int z=0;z<2;z++){
        int x=z*300;
        typeIn(z?@"播出估算":@"发送电平",R(x+9,4,74,17),10,kIce,NSFontWeightSemibold,NSTextAlignmentLeft);
        typeIn(z?@"LSX II":@"SEND",R(x+76,4,51,17),8.5,0x97a9a6,NSFontWeightSemibold,NSTextAlignmentRight,YES,.6);
        for(int j=0;j<2;j++)typeIn(j?@"R":@"L",R(x+6,20+11*j,10,11),8,0xb2bfba,NSFontWeightBold,NSTextAlignmentCenter,YES);
        for(int mark:{-48,-36,-24,-12,0}){
            auto px=x+21+(48+mark)*2.16;
            typeIn([NSString stringWithFormat:@"%d",mark],R(px-10,42,20,14),7.8,0x98aaa6,NSFontWeightMedium,NSTextAlignmentCenter,YES);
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
    CGFloat width=NSWidth(self.bounds)-28;
    led(11,12,light,YES);typeIn(primary,R(23,0,width,21),12.2,light,NSFontWeightBold,NSTextAlignmentLeft);
    typeIn(secondary,R(23,18,width,18),10.5,0xbdcbc6,NSFontWeightMedium,NSTextAlignmentLeft);
}
@end

// The status item and the menu header use the same brushed rocker as the deck.
static NSImage *switchGlyph(BOOL active,BOOL pending){
    auto *img=[NSImage imageWithSize:NSMakeSize(34,18) flipped:YES drawingHandler:^BOOL(NSRect){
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
        grad(R(x,3,13,12),3,active?(isAmber()?0xff8d61:0xfc7764):0xb8bcb9,active?(isAmber()?0xb73c19:0x981f1c):0x747c7d);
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
    bezel(R(8,7,190,42),5);
    engrave(9,54,244,1);
    bezel(R(8,61,144,32),5);
}
@end


// A two-position rocker. Only commit on release so a drag across it cannot reroute audio.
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
    thumb=origin<65||fabs(origin-131.)<4?!routed:origin>=131.;self.needsDisplay=YES;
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
    BOOL lit=held?thumb>=.5:routed;
    typeIn(@"全部声音",R(0,0,64,37),12.5,kText,NSFontWeightBold);
    keyBase(R(65,2,132,33));
    rockerFace(R(68,5,62,26.5),!routed,held&&!lit,@"关",NO,kIce,NO);
    rockerFace(R(132,5,62,26.5),routed,held&&lit,@"开",NO,kIce);
}
@end
