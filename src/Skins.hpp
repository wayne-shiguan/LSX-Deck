#pragma once
#import <Cocoa/Cocoa.h>

// Theme state is confined to AppKit's main thread. Changing the palette must
// never recreate a process tap, touch the sender, or read/write a speaker.
enum class DeckSkin { Classic, Amber };
static DeckSkin deckSkin=DeckSkin::Classic;
static bool isAmber(){return deckSkin==DeckSkin::Amber;}
static NSString *skinTitle(DeckSkin s){return s==DeckSkin::Amber?@"荧光橘":@"极光绿";}
static NSString *skinKey(DeckSkin s){return s==DeckSkin::Amber?@"amber":@"classic";}
static DeckSkin skinFrom(NSString *key){return [key isEqual:@"amber"]?DeckSkin::Amber:DeckSkin::Classic;}
static NSColor *rgb(int c,CGFloat a=1){
    return [NSColor colorWithSRGBRed:((c>>16)&255)/255. green:((c>>8)&255)/255. blue:(c&255)/255. alpha:a];
}
static constexpr int kDark=0x252a2c,kText=0x242a2c,kSoft=0x566061,kPaper=0xf7f7f0,kIce=0x68ffcd,kGold=0xffb562,kSignal=0xea622d;
static int finishColor(int color){
    if(!isAmber())return color;
    switch(color){
        // Backlit numerals and legends.
        case kIce:case kGold:return 0xff6814;
        case kSignal:case 0xb9faee:return 0xff5500;
        case 0x54edbe:case 0xff7543:return 0xff7125;
        case 0x7a3925:case 0x20534c:return 0x501803;
        case 0x382c1b:return 0x4c2010;
        case 0x211d18:return 0x20140f;
        // Moulded caps and anodised orange fader.
        case 0xff8d61:case 0xfc8957:return 0xff8441;
        case 0xb73c19:return 0xc73500;
        case 0xff9d66:return 0xff9c67;
        case 0xb73613:return 0xac2f00;
        case 0x923814:return 0x6c2208;
        case 0xdd4415:return 0xf24700;
        case 0xff7640:return 0xff7528;
        case 0xfff4dd:return 0xfff0dc;
        // Lit routing keys carry a dark legend against the orange fill.
        case 0x286357:return 0xff8130;
        case 0x18473f:return 0xf34d00;
        // Unified meter segments, brighter at the top.
        case 0x55ecab:case 0x5fe7ac:return 0xff5000;
        case 0xade671:return 0xff6309;
        case 0xffbc4f:case 0xffca57:return 0xff7627;
        case 0xff543c:case 0xff532e:return 0xff9760;
        // Neutral anodised aluminium and charcoal glass.
        case 0xe4e5df:return 0xe8e8e8;
        case 0xb9bdbb:return 0xbfbfbf;
        case 0x111819:return 0x171717;
        case 0x171b1d:return 0x141414;
    }
    int neutral=(54*((color>>16)&255)+183*((color>>8)&255)+19*(color&255)+128)>>8;
    return neutral*0x010101;
}
static NSColor *ink(int color,CGFloat a=1){return rgb(finishColor(color),a);}
static NSImage *samples(DeckSkin style){
    NSImage *pic=[NSImage imageWithSize:NSMakeSize(32,16) flipped:YES drawingHandler:^BOOL(NSRect dest){
        [rgb(0x242525) setFill];[[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(dest,0,1) xRadius:4 yRadius:4] fill];
        for(int j=0;j<2;j++){
            [rgb(style==DeckSkin::Amber?0xff6105:(j?0x55ecab:kIce)) setFill];
            [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(4+13*j,5,11,6) xRadius:1.5 yRadius:1.5] fill];
        }
        return YES;
    }];[pic setTemplate:NO];return pic;
}
