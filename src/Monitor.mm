#include "FrameFeed.hpp"
#include "BufferPresets.hpp"
#include <sys/stat.h>

static NSTextField *caption(NSView*parent,NSString *txt,CGFloat size,NSFontWeight weight,NSColor *fg){
    auto *v=[NSTextField labelWithString:txt];
    v.font=[NSFont systemFontOfSize:size weight:weight];v.textColor=fg;v.lineBreakMode=NSLineBreakByTruncatingTail;v.maximumNumberOfLines=1;
    [parent addSubview:v];return v;
}
static NSColor *white(CGFloat a){return [NSColor colorWithWhite:1 alpha:a];}
static int leadFor(int ms){return BufferPresets::monitor(ms);}
static int useLead(){
    auto *s=[NSUserDefaults.standardUserDefaults persistentDomainForName:@"io.github.lsxdeck.LSXDeck"];
    int ms=[s[@"lead-v1"] intValue];
    return leadFor(ms);
}
@interface Demo : NSView
@end
@implementation Demo
-(void)drawRect:(NSRect)dirty{
    double t=CACurrentMediaTime();[NSColor.blackColor setFill];NSRectFill(self.bounds);[mint() setFill];
    CGFloat x=fmod(t,2.)*.5*(self.bounds.size.width-20);NSRectFill(NSMakeRect(x,10,16,self.bounds.size.height-20));
    NSString *n=[NSString stringWithFormat:@"LSX   /   %05lld",(long long)(t*25)%100000];
    [n drawAtPoint:NSMakePoint(28,42) withAttributes:@{NSFontAttributeName:[NSFont monospacedDigitSystemFontOfSize:24 weight:NSFontWeightBold],NSForegroundColorAttributeName:white(1)}];
}
@end

@interface Monitor : NSObject<NSApplicationDelegate,NSWindowDelegate,SCContentSharingPickerObserver>{
    NSWindow *window,*generator;
    NSView *root,*plate;
    NSButton *pick,*reset,*halt,*osc,*adopt,*down,*up;
    NSTextField *summary,*title,*intro,*privacy,*desc,*timing,*value,*left,*hint;
    NSImageView *mark;
    NSSlider *fader;
    Canvas *canvas;
    FrameFeed *feed;
    SCContentSharingPicker* picker;
    int ms;BOOL theater,testing,done,choosing,following;
    double latest,lastTiming;
    int lateDrops;
    id<MTLTexture> lastTexture;
    std::vector<double> samples;
    NSTimer *spin;
    id keyMonitor,sleepToken;
    NSString *testFolder;
}
@end
@implementation Monitor
-(NSButton*)button:(NSString*)label action:(SEL)sel{
    auto *b=[NSButton buttonWithTitle:label target:self action:sel];b.controlSize=NSControlSizeLarge;
    b.font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium];[root addSubview:b];return b;
}
-(void)arrange{
    auto b=root.bounds;CGFloat w=b.size.width,h=b.size.height;
    BOOL plain=theater&&feed;
    for(NSView *v in root.subviews)if(v!=canvas&&v!=plate)v.hidden=plain;
    canvas.frame=plain?b:NSMakeRect(0,89,w,h-148);
    plate.frame=canvas.frame;
    CGFloat mid=plate.bounds.size.height*.5;
    mark.frame=NSMakeRect(w/2-34,mid+34,68,62);
    title.frame=NSMakeRect(16,mid-9,w-32,34);intro.frame=NSMakeRect(12,mid-41,w-24,26);
    privacy.frame=NSMakeRect(12,mid-72,w-24,24);
    pick.frame=NSMakeRect(13,h-47,132,36);
    reset.frame=NSMakeRect(146,h-47,102,36);
    osc.frame=NSMakeRect(249,h-47,96,36);
    summary.frame=NSMakeRect(359,h-43,w-494,27);
    halt.frame=NSMakeRect(w-120,h-47,108,36);
    left.frame=NSMakeRect(20,47,81,24);down.frame=NSMakeRect(92,41,62,34);
    fader.frame=NSMakeRect(164,47,w-516,22);up.frame=NSMakeRect(w-346,41,62,34);
    value.frame=NSMakeRect(w-275,42,108,31);adopt.frame=NSMakeRect(w-160,41,147,34);
    hint.frame=NSMakeRect(20,12,w-264,22);timing.frame=NSMakeRect(w-246,12,226,22);
    [canvas setNeedsLayout:YES];[canvas layoutSubtreeIfNeeded];
    if(lastTexture&&feed)[canvas showTexture:lastTexture target:0 callback:nil];
}
-(void)windowDidResize:(NSNotification*)n{[self arrange];}
-(void)windowDidChangeBackingProperties:(NSNotification*)n{[self arrange];}
-(void)update{
    adopt.title=following?@"✓ 跟随 LSX Deck":@"跟随 LSX Deck 档位";
    adopt.toolTip=following?@"切换调音台缓冲时自动更新，手动调整后暂停跟随":@"按调音台当前档位重置画面补偿并恢复自动跟随";
    halt.enabled=feed!=nil;pick.enabled=!choosing&&feed==nil;
    reset.enabled=feed&&(!NSEqualRects(canvas->crop,NSMakeRect(0,0,1,1)));
    osc.enabled=feed!=nil;
    plate.hidden=feed&&lastTexture;
    fader.integerValue=ms;
    value.stringValue=[NSString stringWithFormat:@"%d ms",ms];
    hint.stringValue=feed?@"在画面上拖框放大预览区。双击切换纯画面，Esc 返回。":@"声音比画面晚时加大数值。只延后这扇窗口，不改工程。";
    if(!feed){timing.stringValue=@"";summary.stringValue=choosing?@"请在系统里点选窗口":@"待命";}
    else summary.stringValue=testing?@"合成图案自检":(lastTexture?@"监看中  ·  仅图像":@"等待首帧…");
}
-(void)adjust:(NSInteger)next{
    following=NO;[self applyDelay:next];
}
-(void)applyDelay:(NSInteger)next{
    ms=(int)std::clamp<NSInteger>(next,0,650);
    if(feed)feed->delay=ms;
    [self update];
}
-(void)adjustDrag:(id)s{[self adjust:fader.integerValue];}
-(void)less:(id)s{[self adjust:ms-10];}
-(void)more:(id)s{[self adjust:ms+10];}
-(void)adopt:(id)s{following=YES;[self applyDelay:useLead()];}
-(void)deckDidChange:(NSNotification*)note{
    if(testing||done||![note.object isKindOfClass:NSString.class])return;
    NSString *payload=note.object;
    if([note.name isEqual:@"io.github.lsxdeck.LSXDeck.skin"]){
        if(![payload isEqual:@"amber"]&&![payload isEqual:@"classic"])return;
        deckSkin=skinFrom(payload);[self appearanceForDeck];
    }else if(following&&BufferPresets::valid(payload.integerValue)&&[payload isEqual:@(payload.integerValue).stringValue]){
        [self applyDelay:leadFor(payload.intValue)];
    }
}
-(void)appearanceForDeck{
    mark.contentTintColor=mint();summary.textColor=mint();value.textColor=mint();
    fader.trackFillColor=mint();pick.bezelColor=isAmber()?rgb(0xc76600):[NSColor colorWithSRGBRed:.02 green:.43 blue:.35 alpha:1];
    if(canvas&&canvas->box){canvas->box.strokeColor=mint().CGColor;canvas->box.fillColor=[mint() colorWithAlphaComponent:.16].CGColor;}
    window.backgroundColor=isAmber()?white(.12):[NSColor colorWithSRGBRed:.102 green:.122 blue:.13 alpha:1];
}
-(void)reset:(id)s{
    canvas->crop=NSMakeRect(0,0,1,1);[self arrange];[self update];
}
-(void)toggle:(id)s{
    if(!feed)return;theater=!theater;[self arrange];[self update];
}
-(void)stop:(id)sender{
    if(feed){[feed stop];feed=nil;}
    [canvas blank];lastTexture=nil;latest=0;
    theater=NO;choosing=NO;[self arrange];[self update];
}
-(void)fail:(NSString*)msg{
    if(testing){[self finish:msg];return;}
    [self stop:nil];summary.stringValue=msg;summary.toolTip=msg;
    intro.stringValue=msg;
}
-(void)choose:(id)sender{
    if(feed||choosing)return;
    choosing=YES;[self update];[picker presentPickerUsingContentStyle:SCShareableContentStyleWindow];
}
-(void)start:(SCContentFilter*)filter {
    if(feed||done)return;
    latest=lastTiming=0;lateDrops=0;choosing=NO;
    samples.clear();
    feed=[FrameFeed new];feed->delay=ms;
    __weak Monitor *weakSelf=self;__weak FrameFeed *current=feed;
    feed->problem=^(NSString *message){Monitor *m=weakSelf;if(m&&current==m->feed)[m fail:message];};
    feed->show=^(id<MTLTexture> tex,double stamp,double due,double ideal){
        Monitor *m=weakSelf;
        if(!m||!current||m->feed!=current||stamp<=m->latest)return;
        m->latest=stamp;
        if(m->lastTexture&&CACurrentMediaTime()-due>.016&&m->feed->inflight.load()>1){
            m->lateDrops++;
            __weak Monitor* w=weakSelf;
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,20*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                Monitor *owner=w;
                if(!owner||!current||owner->feed!=current||owner->latest!=stamp)return;
                owner->lastTexture=tex;[owner->canvas showTexture:tex target:0 callback:nil];
            });
            return;
        }
        BOOL fresh=!m->lastTexture;
        m->lastTexture=tex;
        if(fresh){[m update];}
        [m->canvas showTexture:tex target:due callback:^(double time){
            Monitor *obj=weakSelf;if(!obj||!current||obj->feed!=current)return;
            double delta=(time-stamp)*1000;
            // Use actual display feedback to absorb compositor / refresh phase, without
            // chasing timing outliers when the window is resized or dragged across screens.
            auto active=obj->feed;
            double error=time-ideal;
            if(fabs(error)<.050&&ideal-stamp>.080){
                active->displayLead=std::clamp(active->displayLead.load()+.025*error,0.,.049);
            }
            if(obj->testing)obj->samples.push_back(delta);
            if(time-obj->lastTiming>.35){
                obj->lastTiming=time;
                obj->timing.stringValue=[NSString stringWithFormat:@"最近一帧延后  %.0f ms",delta];
            }
        }];
    };
    [self update];[feed capture:filter canvas:canvas];
}
-(void)contentSharingPicker:(SCContentSharingPicker*)p didUpdateWithFilter:(SCContentFilter*)filter forStream:(SCStream*)stream{
    dispatch_async(dispatch_get_main_queue(),^{if(self->choosing&&!self->testing)[self start:filter];});
}
-(void)contentSharingPicker:(SCContentSharingPicker*)p didCancelForStream:(SCStream*)stream{
    dispatch_async(dispatch_get_main_queue(),^{self->choosing=NO;[self update];});
}
-(void)contentSharingPickerStartDidFailWithError:(NSError*)err{
    dispatch_async(dispatch_get_main_queue(),^{[self fail:@"系统窗口选择器暂不可用，请重新选择。"];});
}
-(void)finish:(NSString*)problem{
    if(done)return;
    done=YES;[spin invalidate];spin=nil;
    std::sort(samples.begin(),samples.end());
    auto q=[&](double p){return samples.empty()?0.:samples[(size_t)((samples.size()-1)*p)];};
    BOOL ok=(!problem&&samples.size()>24&&fabs(q(.50)-ms)<10&&fabs(q(.95)-ms)<25);
    NSDictionary *result=@{@"ok":@(ok),@"issue":problem?:@"",@"requested":@(ms),@"received":@(feed?feed->downloads.load():0),@"fallback":@(feed?feed->fallbackTime.load():0),@"skipped":@(feed?feed->misses.load():0),@"shown":@(samples.size()),@"lateDrops":@(lateDrops),@"lead":@(feed?feed->displayLead.load()*1000:0),@"msP05":@(q(.05)),@"msP50":@(q(.50)),@"msP95":@(q(.95))};
    [self stop:nil];[generator orderOut:nil];generator=nil;
    if(testFolder)[[NSJSONSerialization dataWithJSONObject:result options:0 error:nil] writeToFile:[testFolder stringByAppendingPathComponent:@"result"] atomically:YES];
    [NSApp terminate:nil];
}
-(void)selfTest{
    generator=[[NSWindow alloc] initWithContentRect:NSMakeRect(46,126,400,244) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    generator.title=@"LSX · 本机时序校验";generator.releasedWhenClosed=NO;
    generator.contentView=[[Demo alloc] initWithFrame:NSMakeRect(0,0,400,244)];
    [generator orderFrontRegardless];[window orderFrontRegardless];
    spin=[NSTimer scheduledTimerWithTimeInterval:1./30 repeats:YES block:^(NSTimer*timer){[self->generator.contentView setNeedsDisplay:YES];}];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,450*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        [SCShareableContent getCurrentProcessShareableContentWithCompletionHandler:^(SCShareableContent *list,NSError *error){
            dispatch_async(dispatch_get_main_queue(),^{
                for(SCWindow* w in list.windows){
                    if(w.windowID!=self->generator.windowNumber||w.owningApplication.processID!=getpid())continue;
                    [self start:[[SCContentFilter alloc] initWithDesktopIndependentWindow:w]];return;
                }
                [self finish:@"当前进程未提供自检窗口"];
            });
        }];
    });
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,6*NSEC_PER_SEC),dispatch_get_main_queue(),^{[self finish:nil];});
}
-(void)applicationDidFinishLaunching:(NSNotification*)n{
    NSArray<NSString*>* args=NSProcessInfo.processInfo.arguments;
    following=YES;ms=useLead();
    deckSkin=skinFrom([[NSUserDefaults.standardUserDefaults persistentDomainForName:@"io.github.lsxdeck.LSXDeck"] objectForKey:@"skin-v1"]);
    if(args.count==4&&[args[1] isEqual:@"--selftest"]){
        if([args[2] rangeOfString:@"^[a-f0-9]{32}$" options:NSRegularExpressionSearch].length!=32)exit(64);
        testFolder=[@"/private/tmp/lsxmonitor-" stringByAppendingString:args[2]];
        struct stat st;if(lstat(testFolder.fileSystemRepresentation,&st)||st.st_uid!=getuid()||!S_ISDIR(st.st_mode)||(st.st_mode&0077))exit(65);
        testing=YES;ms=std::clamp(args[3].intValue,20,650);
    }
    NSMenu *main=[NSMenu new];auto *top=[main addItemWithTitle:@"" action:nil keyEquivalent:@""];
    NSMenu *appmenu=[NSMenu new];top.submenu=appmenu;
    [appmenu addItemWithTitle:@"选择窗口…" action:@selector(choose:) keyEquivalent:@"o"].target=self;
    [appmenu addItemWithTitle:@"停止监看" action:@selector(stop:) keyEquivalent:@"."].target=self;
    [appmenu addItemWithTitle:@"恢复全画面" action:@selector(reset:) keyEquivalent:@"0"].target=self;
    [appmenu addItem:NSMenuItem.separatorItem];
    [appmenu addItemWithTitle:@"退出 LSX 同步监看" action:@selector(terminate:) keyEquivalent:@"q"];NSApp.mainMenu=main;
    window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,888,626) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO];
    window.title=@"LSX 同步监看";window.releasedWhenClosed=NO;
    window.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    window.backgroundColor=[NSColor colorWithSRGBRed:.102 green:.122 blue:.13 alpha:1];
    window.contentMinSize=NSMakeSize(725,380);
    window.collectionBehavior=NSWindowCollectionBehaviorFullScreenPrimary;
    root=window.contentView;
    canvas=[[Canvas alloc] initWithFrame:root.bounds];[root addSubview:canvas];NSString *failure=[canvas prepare];
    __weak Monitor *weakSelf=self;
    canvas->setCrop=^(NSRect rect){Monitor *m=weakSelf;if(!m)return;m->canvas->crop=rect;[m arrange];[m update];};
    canvas->toggleView=^{[weakSelf toggle:nil];};
    plate=[[NSView alloc] initWithFrame:root.bounds];[root addSubview:plate];
    auto *large=[NSImageSymbolConfiguration configurationWithPointSize:44 weight:NSFontWeightLight];
    mark=[NSImageView imageViewWithImage:[[NSImage imageWithSystemSymbolName:@"rectangle.on.rectangle" accessibilityDescription:nil] imageWithSymbolConfiguration:large]];mark.contentTintColor=mint();[plate addSubview:mark];
    title=caption(plate,@"在副屏看同步画面",23,NSFontWeightSemibold,white(.97));
    intro=caption(plate,@"点「选择窗口」，选达芬奇的主窗口或干净视频输出，然后拖框选中预览区。",14,NSFontWeightRegular,white(.83));
    privacy=caption(plate,@"只显示你选的窗口 · 本机内存暂存 · 不采集声音，不保存文件",13,NSFontWeightRegular,white(.57));
    title.alignment=intro.alignment=privacy.alignment=NSTextAlignmentCenter;
    pick=[self button:@" 选择窗口…" action:@selector(choose:)];pick.bezelColor=[NSColor colorWithSRGBRed:.02 green:.43 blue:.35 alpha:1];
    pick.image=[NSImage imageWithSystemSymbolName:@"macwindow.badge.plus" accessibilityDescription:nil];pick.imagePosition=NSImageLeft;
    reset=[self button:@"恢复全画面" action:@selector(reset:)];
    osc=[self button:@"纯画面" action:@selector(toggle:)];
    halt=[self button:@"停止监看" action:@selector(stop:)];
    summary=caption(root,@"待命",13,NSFontWeightMedium,mint());summary.alignment=NSTextAlignmentRight;
    left=caption(root,@"画面延后",14,NSFontWeightSemibold,white(.93));
    down=[self button:@"−10" action:@selector(less:)];up=[self button:@"+10" action:@selector(more:)];
    fader=[NSSlider sliderWithValue:ms minValue:0 maxValue:650 target:self action:@selector(adjustDrag:)];
    fader.continuous=YES;fader.trackFillColor=mint();fader.accessibilityLabel=@"画面延后毫秒数";[root addSubview:fader];
    value=caption(root,@"",18,NSFontWeightSemibold,mint());value.alignment=NSTextAlignmentCenter;
    value.font=[NSFont monospacedDigitSystemFontOfSize:19 weight:NSFontWeightSemibold];
    adopt=[self button:@"跟随 LSX Deck 档位" action:@selector(adopt:)];
    hint=caption(root,@"",12,NSFontWeightRegular,white(.73));
    timing=caption(root,@"",12,NSFontWeightMedium,white(.69));timing.alignment=NSTextAlignmentRight;
    keyMonitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent*(NSEvent*e){
        Monitor*m=weakSelf;if(!m||e.window!=m->window)return e;
        if(e.keyCode==53&&m->theater){[m toggle:nil];return nil;}
        if(e.modifierFlags&(NSEventModifierFlagOption|NSEventModifierFlagCommand|NSEventModifierFlagControl))return e;
        if(e.keyCode==123||e.keyCode==124){[m adjust:m->ms+(e.keyCode==123?-1:1)];return nil;}
        return e;
    }];
    window.delegate=self;[window center];if(!testing)[window setFrameAutosaveName:@"LSXSyncMain"];
    [window makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];[self arrange];[self update];
    if(failure){[self fail:failure];pick.enabled=NO;return;}
    [self appearanceForDeck];
    if(testing){[self selfTest];return;}
    for(NSString *note in @[@"io.github.lsxdeck.LSXDeck.lead",@"io.github.lsxdeck.LSXDeck.skin"])
        [NSDistributedNotificationCenter.defaultCenter addObserver:self selector:@selector(deckDidChange:) name:note object:nil suspensionBehavior:NSNotificationSuspensionBehaviorDeliverImmediately];
    picker=SCContentSharingPicker.sharedPicker;
    auto config=[SCContentSharingPickerConfiguration new];config.allowedPickerModes=SCContentSharingPickerModeSingleWindow;
    config.allowsChangingSelectedContent=NO;config.excludedBundleIDs=@[NSBundle.mainBundle.bundleIdentifier];config.excludedWindowIDs=@[@(window.windowNumber)];
    picker.defaultConfiguration=config;picker.maximumStreamCount=@1;[picker addObserver:self];picker.active=YES;
    sleepToken=[NSWorkspace.sharedWorkspace.notificationCenter addObserverForName:NSWorkspaceWillSleepNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *n){[weakSelf stop:nil];}];
}
-(void)windowWillClose:(NSNotification*)n{[self stop:nil];[NSApp terminate:nil];}
-(void)applicationWillTerminate:(NSNotification*)n{
    done=YES;[NSDistributedNotificationCenter.defaultCenter removeObserver:self];
    if(picker){[picker removeObserver:self];picker.active=NO;}
    if(sleepToken)[NSWorkspace.sharedWorkspace.notificationCenter removeObserver:sleepToken];
    if(keyMonitor)[NSEvent removeMonitor:keyMonitor];[feed stop];
}
@end
int main(int argc,const char**argv){@autoreleasepool{
    NSApplication *app=NSApplication.sharedApplication;[app setActivationPolicy:NSApplicationActivationPolicyRegular];
    __attribute__((objc_precise_lifetime)) Monitor *main=[Monitor new];app.delegate=main;[app run];(void)main;return 0;
}}
