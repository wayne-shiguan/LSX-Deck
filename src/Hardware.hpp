#pragma once
#include "PlayerPolicy.hpp"
// AppKit, point coordinates, flipped view. These visual controls have no audio side effects.
static void transportIcon(NSString *name,CGFloat cx,CGFloat cy,CGFloat extent,int color){
    NSImage *im=[NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];
    auto *cfg=[NSImageSymbolConfiguration configurationWithPointSize:15 weight:NSFontWeightBold];
    im=[im imageWithSymbolConfiguration:cfg];
    im=[im imageWithSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPaletteColors:@[ink(color)]]];
    NSSize size=im.size;if(size.width<=0||size.height<=0)return;
    CGFloat s=std::min(extent/size.width,extent/size.height);
    auto box=R(round((cx-size.width*s/2)*2)/2,round((cy-size.height*s/2)*2)/2,size.width*s,size.height*s);
    [im drawInRect:box fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1. respectFlipped:YES hints:nil];
}
static void keyBase(NSRect rect){
    fill(NSOffsetRect(rect,0,1.15),0xfafbf8,6,.77);
    grad(rect,6,0x16191a,0x62696a);
    fill(inset(rect,1.15),0x101313,5);
    edge(inset(rect,1.8),0x000000,4.4,.65,.75);
    well(inset(rect,1.25),4.85,5,.91);
}
// Recessed rocker. Selected positions sink and show a light pipe at their front edge.
// Unselected faces have an exposed edge and a brighter rear bevel.
static void rockerFace(NSRect slot,BOOL selected,BOOL pushed,NSString *mark,BOOL pictogram,int accent,BOOL powered=YES){
    CGFloat y=slot.origin.y,x=slot.origin.x,w=slot.size.width,h=slot.size.height;
    CGFloat dip=pushed?3.4:selected?2.35:0;
    NSRect face=R(x,y+dip,w,h-(pushed?4.1:selected?3.0:4.35));
    if(!selected&&!pushed){
        cast(inset(face,.5),3,.42,3.9,1.9,.78);
        grad(R(x,y+4,w,h-3.7),3.2,0x444a4d,0x181a1b);
        seg(x+3,y+h-1.45,x+w-3,y+h-1.45,0xa8acaa,.6,.36);
    }
    if(selected||pushed)fill(R(x,y+.2,w,h-.2),0x080908,3.7);
    int top=selected?(powered?(isAmber()?0x382c1b:0x183732):0x212424):0x62696c;
    int floor=selected?(powered?(isAmber()?0x211d18:0x172526):0x292e30):0x2b2f31;
    grad(face,3.4,top,floor);
    if(selected||pushed)well(face,3.4,7,.85);
    else crown(face,3.4,.39);
    edge(face,0xffffff,3.4,.7,selected?.14:.37);
    seg(x+3,NSMinY(face)+1.25,x+w-3,NSMinY(face)+1.25,0xffffff,.55,selected?.07:.25);
    if(selected){
        fill(R(x+2.5,NSMinY(face)+.4,w-5,1.3),0x050707,.6,.56);
        seg(x+4,NSMaxY(face)-1.5,x+w-4,NSMaxY(face)-1.5,0xffffff,.65,.24);
    }
    int tone=selected?(powered?accent:0xebedeb):0xdce0df;
    CGFloat cx=NSMidX(face),cy=NSMidY(face)-.6;
    if(selected&&powered){
        NSRect light=R(cx-8,NSMaxY(face)-4.4,16,1.8);
        halo(light,accent,4,.46);fill(light,accent,.9);
    }else if(selected){
        fill(R(cx-7,NSMaxY(face)-3.9,14,1.4),0xbfc5c1,.7,.8);
    }
    if(pictogram)transportIcon(mark,cx,cy-1,17,tone);
    else typeIn(mark,R(x,cy-(selected?9.65:8.5),w,17),11.5,tone,NSFontWeightBold,NSTextAlignmentCenter,NO,.3);
    if(pushed)fill(face,0x000000,3,.14);
}
static void threePresetRocker(NSRect b,NSInteger current,BOOL pressing,NSInteger touch){
    keyBase(inset(b,1.35));
    CGFloat gap=2,step=(NSWidth(b)-8+gap)/3.;
    NSArray *icons=@[@"bolt.fill",@"headphones",@"hourglass"];
    for(int j=0;j<3;j++){
        auto loc=R(4+j*step,4,step-gap,NSHeight(b)-8.5);
        rockerFace(loc,j==current,pressing&&touch==j,icons[j],YES,kIce);
    }
}
// The player selector and its status share the small display under Play.
@interface SourceTitle:NSButton
@end
@implementation SourceTitle
-(BOOL)isFlipped{return YES;}
-(void)drawRect:(NSRect)rect{
    NSFont *f=[NSFont systemFontOfSize:10.5 weight:NSFontWeightSemibold];
    CGFloat s=f&&[self.title sizeWithAttributes:@{NSFontAttributeName:f}].width>NSWidth(self.bounds)?9.5:10.5;
    typeIn(self.title,self.bounds,s,self.highlighted?kIce:0xeaf0ed,NSFontWeightSemibold);
}
@end
@interface PlayerButton:NSButton
@end
@implementation PlayerButton
-(BOOL)acceptsFirstMouse:(NSEvent*)e{return YES;}
-(BOOL)mouseDownCanMoveWindow{return NO;}
// Keep the playback keys from dragging the mixer window.
// The standard button tracking loop still handles drag-out cancellation.
-(void)mouseDown:(NSEvent*)event{
    if(self.enabled)[super mouseDown:event];
}
@end
@interface TapeKey:PlayerButton {
@public
    BOOL playing,liked;
}
-(void)player:(NSString*)name active:(BOOL)active liked:(BOOL)saved enabled:(BOOL)can hint:(NSString*)reason;
@end
@implementation TapeKey
-(BOOL)isFlipped{return YES;}
-(void)player:(NSString*)name active:(BOOL)active liked:(BOOL)saved enabled:(BOOL)can hint:(NSString*)reason{
    using namespace Transport;
    NSString *action=self.tag==Reject?@"不喜欢并下一首":self.tag==Previous?@"上一首":
        self.tag==Next?@"下一首":self.tag==Love?(saved?(can?@"取消收藏":@"已收藏"):@"收藏"):(active?@"暂停":@"播放");
    NSString *desc=[NSString stringWithFormat:@"%@ · %@",name,action];
    if(playing==active&&liked==saved&&self.enabled==can&&[self.accessibilityLabel isEqual:desc]&&[self.toolTip isEqual:reason])return;
    playing=active;liked=saved;self.enabled=can;self.title=action;
    self.accessibilityLabel=desc;self.toolTip=reason;self.needsDisplay=YES;
}
-(void)drawRect:(NSRect)dirty{
    using namespace Transport;
    NSRect b=self.bounds;BOOL center=self.tag==Toggle;BOOL down=self.highlighted;
    CGFloat w=NSWidth(b),h=NSHeight(b),depth=down?3.7:0;
    keyBase(inset(b,1.35));
    fill(R(3.5,5,w-7,h-9),0x222628,3.8);
    if(!down){
        cast(R(4,4,w-8,h-12),3.8,.55,4,2.35,.78);
        grad(R(4,7,w-8,h-11),3.8,center?0x3a3e40:0x9ca2a3,center?0x151719:0x51585a);
    }
    NSRect face=R(3.8,3.5+depth,w-7.6,h-11.2);
    grad(face,3.7,center?0x52595b:0xf9faf7,center?0x232729:0xbdc2c2);
    if(down)well(face,3.7,7,.7);
    else crown(face,3.7,center?.37:.75);
    edge(face,0xffffff,3.6,.75,down?.21:center?.33:.65);
    if(!down)seg(7,NSMinY(face)+1, w-7,NSMinY(face)+1,0xffffff,.65,center?.26:.86);
    BOOL heart=self.tag==Love,lit=heart&&liked;
    NSString *pic=self.tag==Reject?@"trash":self.tag==Previous?@"backward.end.fill":
        self.tag==Next?@"forward.end.fill":heart?(lit?@"heart.fill":@"heart"):(playing?@"pause.fill":@"play.fill");
    int hue=center?(playing?kIce:kGold):lit?(isAmber()?0xff8d61:0xe63441):kDark;
    if(!self.enabled&&!lit)hue=center?0x999e9e:0x808688;
    if(center&&self.enabled){
        [NSGraphicsContext saveGraphicsState];
        NSShadow *s=[NSShadow new];s.shadowColor=ink(hue,.5);s.shadowOffset=NSZeroSize;s.shadowBlurRadius=4;[s set];
    }
    if(lit&&isAmber()){
        // Amber lens over a dark contour, consistent with the single-accent finish.
        transportIcon(@"heart.fill",NSMidX(face),NSMidY(face),20,0x6f7172);
    }
    transportIcon(pic,NSMidX(face)+(center&&!playing?.75:0),NSMidY(face),heart?17.5:center?16.5:self.tag==Reject?16:17,hue);
    if(center&&self.enabled)[NSGraphicsContext restoreGraphicsState];
    if(down)fill(face,0x111313,3.5,.13);
    if(!self.enabled&&!lit)fill(face,0x949998,3.5,.29);
}
@end
