#pragma once
#include "BufferPresets.hpp"

// A two-scale radio dial. The upper line is a fixed reference, the lower
// needle is the signed change to the sending lead, never a microphone reading.
@interface SyncTuner:NSSlider {
@public
    Wheel wheel;
    double shown,speed;
    NSInteger lastMode,lastOffset;
}
-(void)animateNeedle;
-(void)request:(double)value;
-(void)calibrate:(NSInteger)preset offset:(NSInteger)offset;
@end
@implementation SyncTuner
-(BOOL)isFlipped{return YES;}
-(BOOL)acceptsFirstResponder{return YES;}
-(BOOL)acceptsFirstMouse:(NSEvent*)event{return YES;}
-(BOOL)mouseDownCanMoveWindow{return NO;}
-(void)calibrate:(NSInteger)preset offset:(NSInteger)offset{
    if(!BufferPresets::valid(preset))return;
    NSInteger lo=BufferPresets::lower(preset),hi=BufferPresets::upper(preset);
    NSInteger target=BufferPresets::fine(preset,offset);
    if(lastMode==preset&&lastOffset==target&&self.integerValue==target)return;
    lastMode=preset;lastOffset=target;
    self.minValue=lo;self.maxValue=hi;self.integerValue=target;
    self.accessibilityLabel=@"声音微调（毫秒）";
    self.accessibilityValueDescription=[NSString stringWithFormat:@"%+ld 毫秒，发送缓冲 %ld 毫秒",(long)target,(long)(preset+target)];
    NSString *bounds=target==lo?@" · 已到本档最早":target==hi?@" · 已到本档最晚":@"";
    self.toolTip=[NSString stringWithFormat:@"微调 %+ld ms · 发送缓冲 %ld ms%@\n滚轮每格 5 ms，双击归零。上针固定，下针左早右晚。",(long)target,(long)(preset+target),bounds];
    self.needsDisplay=YES;
}
-(void)request:(double)value{
    if(!self.enabled||!std::isfinite(value))return;
    int target=BufferPresets::step*(int)std::round(std::clamp(value,self.minValue,self.maxValue)/BufferPresets::step);
    if(target==self.integerValue)return;
    self.integerValue=target;
    [self sendAction:self.action to:self.target];
    self.needsDisplay=YES;
}
-(void)animateNeedle{
    double delta=self.integerValue-shown;
    if(fabs(delta)<.03&&fabs(speed)<.03&&shown==self.integerValue)return;
    if((fabs(delta)<.09&&fabs(speed)<.1)||NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion){
        shown=self.integerValue;speed=0;
    }else{
        speed=.53*speed+.295*delta;
        shown=std::clamp(shown+speed,-75.,75.);
    }
    self.needsDisplay=YES;
}
-(void)scrollWheel:(NSEvent*)e{
    int d=wheel.step(e.scrollingDeltaY,e.scrollingDeltaX,e.timestamp,e.hasPreciseScrollingDeltas,
                     e.isDirectionInvertedFromDevice,e.momentumPhase!=NSEventPhaseNone,false,e.phase==NSEventPhaseBegan);
    if(d)[self request:self.integerValue+d*BufferPresets::step];
}
-(void)mouseDown:(NSEvent*)e{
    if(!self.enabled)return;
    [self.window makeFirstResponder:self];
    // A click does not seek. In particular, the first click of a double
    // click must not transmit a spurious change to the live sender.
    if(e.clickCount==2)[self request:0];
}
-(void)keyDown:(NSEvent*)e{
    switch(e.keyCode){
        case 123:case 125:[self accessibilityPerformDecrement];break;
        case 124:case 126:[self accessibilityPerformIncrement];break;
        case 29:case 82:case 115:[self request:0];break;
        default:[super keyDown:e];break;
    }
}
-(BOOL)accessibilityPerformIncrement{if(!self.enabled)return NO;[self request:self.integerValue+5];return YES;}
-(BOOL)accessibilityPerformDecrement{if(!self.enabled)return NO;[self request:self.integerValue-5];return YES;}
-(void)drawRect:(NSRect)dirty{
    // From back to front: case, printed scale, track, sliding pointer and glass.
    const bool amber=isAmber();
    const int tick=amber?kGold:0xf5e7be;
    const CGFloat mid=NSMidX(self.bounds),y=NSMidY(self.bounds);
    auto face=[](std::initializer_list<NSPoint> points,int c,CGFloat opacity=1){
        NSBezierPath *p=[NSBezierPath bezierPath];
        auto it=points.begin();[p moveToPoint:*it++];
        for(;it!=points.end();++it)[p lineToPoint:*it];
        [p closePath];[rgb(c,opacity) setFill];[p fill];
    };
    auto slope=[](NSRect r,int a,int b,CGFloat alpha,CGFloat beta,CGFloat angle){
        NSGradient *wash=[[NSGradient alloc]initWithStartingColor:rgb(a,alpha) endingColor:rgb(b,beta)];
        [wash drawInRect:r angle:angle];
    };
    NSRect rim=NSInsetRect(self.bounds,.7,3.6);
    grad(rim,4.2,0x020405,0x788080);
    grad(inset(rim,.9),3.5,0x050708,0x282d2c);
    NSRect glass=inset(rim,2);
    [NSGraphicsContext saveGraphicsState];[roundbox(glass,2.6) addClip];
    fill(glass,0x080909);
    // Under-cut side walls and a backlit bed set several mm behind the rails.
    grad(R(7,10,150,40),1.8,0x101716,0x373631);
    slope(R(7,11,150,17),0x000000,0x000000,.85,0,90);
    slope(R(7,36,150,13),0x000000,0x000000,0,.72,90);
    for(int i=0;i<44;++i)
        seg(7,14+i*.75,157,14+i*.75,i%3?0xffffff:0x000000,.3,i%3?.026:.065);
    for(int side:{0,1}){
        CGFloat x=side?161:3,d=side?-1:1;
        slope(R(side?139:7,9,18,42),0x000000,0x000000,.80,0,side?180:0);
        face({{x,6},{x+5*d,11},{x+5*d,49},{x,54}},0x656761,side?.38:.19);
        seg(x+4.8*d,10,x+4.8*d,50,0x000000,.8,.75);
    }
    // The dimmed half of the lower track indicates a physical stop.
    for(int lane:{0,1}){
        CGFloat sign=lane?-1:1,base=y-sign*13.5;
        for(int i=-15;i<=15;i++){
            CGFloat x=mid+4*i,len=i==0?9:i%5==0?7.4:3.7;
            bool live=!lane||(5*i>=self.minValue&&5*i<=self.maxValue);
            seg(x+.38,base+.66,x+.38,base+.66+sign*len,0x030100,1.05,.88);
            seg(x,base,x,base+sign*len,tick,i%5?.72:1.14,live?.94:.18);
        }
    }
    seg(mid-60,y,mid+60,y,0x060706,.85,.73);
    seg(mid-60,y+.6,mid+60,y+.6,0xb0ae93,.47,.45);
    for(CGFloat x:{mid-69,mid+69}){
        seg(x-3.5,y+.6,x+3.5,y+.6,0x010201,1.4);
        seg(x-3.5,y,x+3.5,y,tick,1.15);
    }
    seg(mid+69,y-3.5,mid+69,y+3.5,tick,1.15);
    // Twin turned steel guides anchored behind the lip of the enclosure.
    for(CGFloat rail:{y-19.5,y+19.5}){
        fill(R(8,rail-2,148,5.6),0x010202,1.1,.81);
        grad(R(9,rail-1.15,146,2.4),1.2,0xa19f91,0x292d2b);
        seg(10,rail-.52,154,rail-.52,0xf9f0d3,.49,.75);
        seg(9,rail+1,155,rail+1,0x0a0c0a,.55,.78);
        for(CGFloat x:{10.,154.}){
            grad(R(x-2,rail-2.4,4,5.3),.65,0x565b55,0x181b19);
            dot(x,rail,1.42,0x161b18);dot(x,rail-.15,.86,0x90918a);
            seg(x-.55,rail+.4,x+.55,rail-.6,0x181a1b,.5);
        }
    }
    // Stamped carriage, chamfered enamel blade, polished edge and cast shadow.
    // Both pieces meet tip to tip at zero. Only the lower one travels.
    for(int row:{0,1}){
        CGFloat x=mid+(row?shown*.8:0.),d=row?-1:1,rail=y-d*19.5;
        auto at=[&](CGFloat dx,CGFloat h){return NSMakePoint(x+dx,rail+d*h);};
        auto blade=[&](CGFloat dx,CGFloat dy,int color,CGFloat alpha){
            face({at(dx-2.6,dy+1.6),at(dx+2.6,dy+1.6),at(dx+1.65,dy+5.6),
                  at(dx+1.18,dy+16.7),at(dx,dy+19.42),at(dx-1.18,dy+16.7),
                  at(dx-1.65,dy+5.6)},color,alpha);
        };
        for(double step:{1.,1.7,2.4,3.1})blade(step,d*step*.75,0x000000,.22);
        fill(R(x-4.3,rail-1.3,12,5.9),0x030302,1.2,.68);
        blade(0,0,amber?0xff5d00:0xe6291e,1);
        face({at(-2.55,2),at(-1.55,5.5),at(-1.14,16.65),at(0,19.3),
              at(-.38,15),at(-.47,5.4),at(-.8,2)},amber?0xffaf74:0xff8872,.96);
        face({at(2.55,2),at(1.58,5.6),at(1.12,16.6),at(0,19.4),at(.48,15.9),
              at(.69,5.3),at(.9,2)},amber?0xa12a00:0x7b0d0a,.96);
        face({at(-1.35,4.6),at(1.3,4.6),at(1.6,5.45),at(-1.55,5.45)},0xffefd8,.46);
        fill(R(x-5.9,rail-2.9,11.8,5.8),0x111314,1.2);
        grad(R(x-5.45,rail-2.55,10.9,5.1),.9,0xdad9c8,0x35362f);
        grad(R(x-4.05,rail-2.5,8.1,5),.65,0xff9d66,0x923814);
        grad(R(x-3.55,rail-2.1,7.1,3.75),.5,0xff7640,0xb73613);
        seg(x-3,rail-1.55,x+3,rail-1.55,0xffecd5,.64,.64);
        dot(x,rail+.1,1.35,0x201a12);dot(x,rail,.91,0xd2c7ab);
        seg(x-.63,rail+.18,x+.63,rail-.28,0x3d372d,.46);
    }
    // Light catches the inside of the bevel, then the outer pane.
    slope(R(3,5,158,8),0x000000,0x000000,.80,0,90);
    slope(R(3,48,158,7),0x000000,0x000000,0,.66,90);
    face({{3,54},{8,49},{156,49},{161,54}},0xefeada,.045);
    face({{2,5},{162,5},{162,14},{2,27}},0xf4fff9,.033);
    face({{32,5},{62,5},{36,55},{6,55}},0xf5fff9,.028);
    face({{65,5},{68,5},{42,55},{39,55}},0xeafffa,.025);
    seg(6,6.3,157,6.3,0xf4ffff,.65,.32);
    seg(6,53,158,53,0xeceee5,.5,.23);
    [NSGraphicsContext restoreGraphicsState];
    edge(glass,0x030404,2.6,.68,.83);
}
@end
