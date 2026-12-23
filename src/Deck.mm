#include "Verify.hpp"

@interface TopView:NSView
@end
@implementation TopView
-(BOOL)isFlipped{return YES;}
@end
static NSColor *accent(){return [NSColor colorWithSRGBRed:.035 green:.47 blue:.395 alpha:1];}
static NSImage *symbol(NSString *name){return [NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];}
static NSTextField *label(NSView *v,NSString *text,CGFloat x,CGFloat y,CGFloat w,CGFloat h,CGFloat size,NSFontWeight weight,NSColor *color){
    auto *l=[NSTextField labelWithString:text];
    l.frame=NSMakeRect(x,y,w,h);l.font=[NSFont systemFontOfSize:size weight:weight];l.textColor=color;
    l.lineBreakMode=NSLineBreakByTruncatingTail;l.maximumNumberOfLines=1;l.selectable=NO;
    [v addSubview:l];return l;
}
static void divider(NSView *v,CGFloat y){
    NSBox *line=[[NSBox alloc] initWithFrame:NSMakeRect(24,y,382,1)];line.boxType=NSBoxSeparator;[v addSubview:line];
}
static NSString *shorten(NSString *s){return s.length<32?s:[[s substringToIndex:30] stringByAppendingString:@"…"];}
static NSArray *apps(){
    NSMutableDictionary *out=[NSMutableDictionary new];
    out[cloudID]=@"网易云音乐";out[resolveID]=@"DaVinci Resolve";
    for(NSRunningApplication *v in NSWorkspace.sharedWorkspace.runningApplications){
        if(!v.bundleIdentifier.length||v.activationPolicy!=NSApplicationActivationPolicyRegular||[v.bundleIdentifier hasPrefix:@"io.github.lsxdeck.LSX"]||[v.bundleIdentifier isEqual:@"com.apple.finder"])continue;
        out[v.bundleIdentifier]=v.localizedName?:v.bundleIdentifier;
    }
    for(NSDictionary *p in Audio::processes()){
        NSString *a=p[@"main"];if(![p[@"on"] boolValue]||!a.length||[a hasPrefix:@"io.github.lsxdeck.LSX"]||[a hasPrefix:@"com.apple.audio"]||[a hasPrefix:@"com.apple.controlcenter"])continue;
        if(!out[a]&&[NSRunningApplication runningApplicationsWithBundleIdentifier:a].count)out[a]=p[@"app"];
    }
    return [out keysSortedByValueUsingSelector:@selector(localizedStandardCompare:)];
}
@interface Deck:NSObject<NSApplicationDelegate,NSMenuDelegate,NSWindowDelegate>{
    NSStatusItem *item;NSMenu *menu;NSWindow *win;
    NSTextField *headline,*subtitle,*value,*detail,*speakerName,*levelText,*localText,*about;
    NSButton *playAll,*playMusic,*halt,*advanced;NSSlider *fader;NSProgressIndicator *meter;
    NSPopUpButton *choice,*latency;
    LSXLink *link;
    Feed local;
    NSString *secondApp,*secondUID,*notice,*fallback;
    NSInteger delay;
    float volume;
    BOOL quitting,hasAppeared;
    NSTimer *tick;
    uint64_t lastCalls,localLast;
    int silent,localSilent,cycle;
    NSString *previousHardware;
    id sleepObserver;
    Verifier *check;
}
@end
@implementation Deck
-(NSButton *)button:(NSString*)title at:(NSRect)rect action:(SEL)sel view:(NSView*)v{
    auto *b=[NSButton buttonWithTitle:title target:self action:sel];
    b.bezelStyle=NSBezelStyleRounded;b.frame=rect;b.controlSize=NSControlSizeLarge;
    b.font=[NSFont systemFontOfSize:14 weight:NSFontWeightMedium];
    [v addSubview:b];return b;
}
-(NSMenuItem*)add:(NSMenu*)m title:(NSString*)s icon:(NSString*)icon action:(SEL)action value:(id)obj{
    NSMenuItem *i=[[NSMenuItem alloc] initWithTitle:s action:action keyEquivalent:@""];
    if(icon)i.image=symbol(icon);
    i.target=self;i.representedObject=obj;i.enabled=action!=nil;
    [m addItem:i];return i;
}
-(void)buildWindow{
    win=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,430,455) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    win.title=@"LSX Deck";win.releasedWhenClosed=NO;win.delegate=self;
    auto *v=[[TopView alloc] initWithFrame:NSMakeRect(0,0,430,455)];win.contentView=v;
    auto *icon=[NSImageView imageViewWithImage:[symbol(@"hifispeaker.2.fill") imageWithSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPointSize:34 weight:NSFontWeightRegular]]];
    icon.frame=NSMakeRect(21,19,49,48);icon.contentTintColor=accent();icon.imageScaling=NSImageScaleProportionallyUpOrDown;[v addSubview:icon];
    speakerName=label(v,@"LSX II",81,16,270,25,20,NSFontWeightSemibold,NSColor.labelColor);
    headline=label(v,@"",82,43,326,22,13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    divider(v,79);
    subtitle=label(v,@"要让音箱播放什么？",24,95,379,24,14,NSFontWeightSemibold,NSColor.labelColor);
    playMusic=[self button:@" 仅网易云音乐" at:NSMakeRect(19,124,195,43) action:@selector(music:) view:v];
    playMusic.image=symbol(@"music.note");playMusic.imagePosition=NSImageLeft;
    playAll=[self button:@" 全部声音" at:NSMakeRect(214,124,196,43) action:@selector(all:) view:v];
    playAll.image=symbol(@"macbook");playAll.imagePosition=NSImageLeft;
    choice=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(21,173,253,30) pullsDown:YES];
    choice.menu.delegate=self;choice.controlSize=NSControlSizeRegular;
    [choice addItemWithTitle:@"单独转送其他应用…"];[v addSubview:choice];
    advanced=[self button:@"耳机分流…" at:NSMakeRect(277,169,133,38) action:@selector(other:) view:v];
    localText=label(v,@"",25,208,380,21,12,NSFontWeightRegular,NSColor.secondaryLabelColor);
    divider(v,238);
    label(v,@"发送音量",24,255,80,20,13,NSFontWeightMedium,NSColor.labelColor);
    fader=[NSSlider sliderWithValue:volume*100 minValue:0 maxValue:100 target:self action:@selector(gain:)];fader.frame=NSMakeRect(105,254,244,23);fader.continuous=YES;fader.trackFillColor=accent();
    fader.accessibilityLabel=@"发送音量";[v addSubview:fader];
    value=label(v,@"",350,255,55,22,13,NSFontWeightMedium,NSColor.labelColor);value.alignment=NSTextAlignmentRight;
    label(v,@"无线缓冲",24,294,78,23,13,NSFontWeightMedium,NSColor.labelColor);
    latency=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(103,288,304,30) pullsDown:NO];latency.target=self;latency.action=@selector(setting:);
    for(NSString *title in @[@"较短  ·  275 毫秒（试用）",@"日常  ·  305 毫秒",@"稳定  ·  520 毫秒"])[latency addItemWithTitle:title];
    [latency selectItemAtIndex:delay==275?0:delay==520?2:1];[v addSubview:latency];
    detail=label(v,@"",25,323,381,20,12,NSFontWeightRegular,NSColor.secondaryLabelColor);
    meter=[[NSProgressIndicator alloc] initWithFrame:NSMakeRect(24,346,382,6)];
    meter.indeterminate=NO;meter.minValue=0;meter.maxValue=1;meter.style=NSProgressIndicatorStyleBar;meter.controlSize=NSControlSizeSmall;[v addSubview:meter];
    halt=[self button:@"停止分流，恢复原输出" at:NSMakeRect(19,364,392,43) action:@selector(stopAll:) view:v];
    about=label(v,@"",24,416,383,21,12,NSFontWeightRegular,NSColor.secondaryLabelColor);about.alignment=NSTextAlignmentCenter;
    [win center];[win setFrameAutosaveName:@"LSXDeckHome"];
}
-(void)show:(id)sender{
    if(!win)[self buildWindow];[self update];
    [NSApp activateIgnoringOtherApps:YES];[win makeKeyAndOrderFront:nil];
}
-(BOOL)applicationShouldHandleReopen:(NSApplication*)app hasVisibleWindows:(BOOL)visible{[self show:nil];return YES;}
-(void)applicationDidFinishLaunching:(NSNotification*)n{
    signal(SIGPIPE,SIG_IGN);
    NSArray<NSString*> *args=NSProcessInfo.processInfo.arguments;
    if(args.count==4&&[args[1] hasPrefix:@"--check"]){
        check=[Verifier new];[check run:args[2] type:args[1] latency:[args[3] intValue]];return;
    }
    for(NSRunningApplication *c in [NSRunningApplication runningApplicationsWithBundleIdentifier:NSBundle.mainBundle.bundleIdentifier]){
        if(c.processIdentifier==getpid()||c.terminated)continue;
        [NSDistributedNotificationCenter.defaultCenter postNotificationName:@"io.github.lsxdeck.LSXDeck.show" object:nil];
        [NSApp terminate:nil];return;
    }
    [NSDistributedNotificationCenter.defaultCenter addObserver:self selector:@selector(show:) name:@"io.github.lsxdeck.LSXDeck.show" object:nil];
    NSInteger d=[NSUserDefaults.standardUserDefaults integerForKey:@"lead-v1"];
    delay=(d==520||d==275)?d:305;
    volume=[NSUserDefaults.standardUserDefaults objectForKey:@"volume"]?std::clamp([NSUserDefaults.standardUserDefaults floatForKey:@"volume"],0.f,1.f):.68f;
    item=[NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    item.button.imagePosition=NSImageLeft;
    menu=[NSMenu new];menu.delegate=self;menu.autoenablesItems=NO;item.menu=menu;
    [self buildWindow];
    fallback=Audio::name(Audio::defaultOutput());
    tick=[NSTimer scheduledTimerWithTimeInterval:.2 target:self selector:@selector(pulse) userInfo:nil repeats:YES];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(stopAll:) name:NSWorkspaceWillSleepNotification object:nil];
    [self update];
    if(![args containsObject:@"--menu"])[self show:nil];
}
-(void)menuNeedsUpdate:(NSMenu*)m{
    if(m==choice.menu){[self fillApps:m titled:YES];return;}
    if(m!=menu)return;
    [m removeAllItems];
    [self add:m title:link&&link->ready?[NSString stringWithFormat:@"%@  →  LSX II",niceTitle(link->source)]:@"LSX II" icon:@"hifispeaker.2" action:nil value:nil];
    if(notice.length||link)[self add:m title:notice.length?notice:link->status icon:nil action:nil value:nil];
    [m addItem:NSMenuItem.separatorItem];
    auto *a=[self add:m title:@"仅网易云音乐" icon:@"music.note" action:@selector(music:) value:nil];
    auto *b=[self add:m title:@"全部声音" icon:@"macbook" action:@selector(all:) value:nil];
    if(link){a.state=[link->source isEqual:cloudID]?NSControlStateValueOn:0;b.state=[link->source isEqual:@"*"]?NSControlStateValueOn:0;}
    auto *appsItem=[self add:m title:@"单独转送其他应用" icon:@"app.dashed" action:nullptr value:nil];
    appsItem.enabled=YES;appsItem.submenu=[NSMenu new];[self fillApps:appsItem.submenu titled:NO];
    auto *extra=[self add:m title:@"耳机或其他输出" icon:@"headphones" action:nullptr value:nil];
    extra.enabled=YES;extra.submenu=[self localMenu];
    [m addItem:NSMenuItem.separatorItem];
    auto *s=[self add:m title:@"停止分流，恢复原输出" icon:@"stop.circle" action:@selector(stopAll:) value:nil];s.enabled=link||bool(local);
    [self add:m title:@"打开控制面板…" icon:@"slider.horizontal.3" action:@selector(show:) value:nil];
    [self add:m title:@"退出 LSX Deck" icon:nil action:@selector(quit:) value:nil].keyEquivalent=@"q";
}
-(void)fillApps:(NSMenu*)m titled:(BOOL)title{
    [m removeAllItems];
    if(title)[self add:m title:@"单独转送其他应用…" icon:nil action:nil value:nil];
    for(NSString *key in apps()){
        if([key isEqual:cloudID])continue;
        auto *i=[self add:m title:shorten(niceTitle(key)) icon:nil action:@selector(select:) value:key];
        if(link&&[link->source isEqual:key])i.state=NSControlStateValueOn;
    }
}
-(NSMenu*)localMenu{
    auto *m=[NSMenu new];m.autoenablesItems=NO;
    auto *s=[self add:m title:secondApp.length?@"关闭这一路分流":@"把单个应用送到已连接的设备" icon:nil action:secondApp.length?@selector(unroute:):nullptr value:nil];
    s.enabled=secondApp.length>0;
    [m addItem:NSMenuItem.separatorItem];
    NSDictionary *devices=Audio::outputs();
    for(NSString *dev in [devices keysSortedByValueUsingSelector:@selector(localizedStandardCompare:)]){
        NSMenuItem *it=[self add:m title:devices[dev] icon:nil action:nullptr value:nil];it.enabled=YES;
        NSMenu *sub=[NSMenu new];sub.autoenablesItems=NO;
        for(NSString *bid in apps()){
            auto *x=[self add:sub title:shorten(niceTitle(bid)) icon:nil action:@selector(assign:) value:@[bid,dev]];
            if([secondApp isEqual:bid]&&[secondUID isEqual:dev])x.state=NSControlStateValueOn;
            if(link&&[bid isEqual:link->source])x.enabled=NO;
        }
        it.submenu=sub;
    }
    return m;
}
-(void)other:(id)sender{
    NSMenu *m=[self localMenu];
    [m popUpMenuPositioningItem:nil atLocation:NSMakePoint(0,advanced.bounds.size.height+2) inView:advanced];
}
-(void)setSource:(NSString*)key{
    if(!key.length||quitting)return;
    if([secondApp isEqual:key]){[self unroute:nil];}
    notice=nil;
    if(Audio::type(Audio::defaultOutput())==kAudioDeviceTransportTypeAirPlay){
        notice=@"请先把 Mac 系统输出切回内置扬声器或耳机";[self show:nil];return;
    }
    if(link){
        if(link->ready&&![link->source isEqual:key])[link replace:key excluding:secondApp];
        else if(!link->closing)link->source=key;
        [self update];return;
    }
    auto *c=[[LSXLink alloc] initWithSource:key skip:secondApp delay:delay gain:volume];
    link=c;lastCalls=0;silent=0;
    __weak Deck *owner=self;
    c->changed=^{Deck *me=owner;if(me){me->lastCalls=0;me->silent=0;[me update];}};
    c->completed=^{Deck *me=owner;if(me)[me disconnected];};
    previousHardware=Audio::uid(Audio::defaultOutput());
    if(![c launch]){[self disconnected];return;}
    [self update];
}
-(void)disconnected{
    if(link&&link->error.length)notice=link->error;
    link=nil;
    if(quitting){[NSApp replyToApplicationShouldTerminate:YES];return;}
    [self update];if(notice.length)[self show:nil];
}
-(void)assign:(NSMenuItem*)sender{
    NSString *key=[sender.representedObject firstObject],*uid=[sender.representedObject lastObject];
    if(link&&[link->source isEqual:key])return;
    notice=nil;
    if(local){local->stop();local.reset();}
    secondApp=nil;secondUID=nil;
    if(![uid isEqual:Audio::uid(Audio::defaultOutput())]){
        auto cap=std::make_shared<Audio::Capture>();
        NSString *err=cap->open(key,uid);
        if(err){notice=err;cap->stop();}
        else{local=cap;localLast=0;localSilent=0;secondApp=key;secondUID=uid;}
    }else if(link&&[link->source isEqual:@"*"]){
        // Choosing the default device here simply excludes this app from a global tap.
        secondApp=key;secondUID=uid;
    }else notice=@"这个设备已经是 Mac 的默认输出";
    if(link){
        link->exclude=secondApp;
        if(link->ready&&[link->source isEqual:@"*"])[link replace:@"*" excluding:secondApp];
    }
    [self update];if(notice)[self show:nil];
}
-(void)unroute:(id)sender{
    if(local){local->stop();local.reset();}
    secondApp=nil;secondUID=nil;
    if(link){link->exclude=nil;if(link->ready&&[link->source isEqual:@"*"])[link replace:@"*" excluding:nil];}
    [self update];
}
-(void)select:(NSMenuItem*)sender{[self setSource:sender.representedObject];}
-(void)music:(id)sender{[self setSource:cloudID];}
-(void)all:(id)sender{[self setSource:@"*"];}
-(void)setting:(id)sender{
    delay=latency.indexOfSelectedItem==0?275:latency.indexOfSelectedItem==1?305:520;
    [NSUserDefaults.standardUserDefaults setInteger:delay forKey:@"lead-v1"];
    [self update];
}
-(void)gain:(NSSlider*)s{
    volume=s.floatValue*.01f;
    [NSUserDefaults.standardUserDefaults setFloat:volume forKey:@"volume"];
    if(link)[link applyVolume:volume];
    value.stringValue=[NSString stringWithFormat:@"%d%%",(int)lround(volume*100)];
}
-(void)stopAll:(id)sender{
    notice=nil;
    if(link)[link stop];
    if(local){local->stop();local.reset();}
    secondApp=nil;secondUID=nil;
    [self update];
}
-(void)quit:(id)sender{[NSApp terminate:nil];}
-(NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)app{
    quitting=YES;
    if(local){local->stop();local.reset();}
    if(link&&!link->ended){
        [link stop];
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,12*NSEC_PER_SEC),dispatch_get_main_queue(),^{[NSApp replyToApplicationShouldTerminate:YES];});
        return NSTerminateLater;
    }
    return NSTerminateNow;
}
-(void)pulse{
    cycle++;
    float power=link?link->peak.exchange(0)/10000.f:0;
    meter.doubleValue=std::max<double>(power>0?std::clamp(1.+20*std::log10(power)/54.,0.,1.):0.,meter.doubleValue*.57);
    if(cycle%5!=0)return;
    auto hardware=Audio::defaultOutput();
    fallback=Audio::name(hardware);
    if(link&&link->ready){
        auto cap=std::atomic_load(&link->feed);
        if(cap){
            auto count=cap->calls.load();silent=count==lastCalls?silent+1:0;lastCalls=count;
            if(cap->bad>5||silent>=4||Audio::type(hardware)==kAudioDeviceTransportTypeAirPlay){
                link->error=@"音频来源有变，已恢复原输出";[link stop];
            }else if(![previousHardware isEqual:Audio::uid(hardware)]){
                previousHardware=Audio::uid(hardware);
                [link replace:link->source excluding:secondApp];
            }
        }
    }
    if(secondUID){
        auto dev=Audio::device(secondUID);
        if(local){auto count=local->calls.load();localSilent=localLast==count?localSilent+1:0;localLast=count;}
        if(!dev||(local&&(local->bad.load()>5||localSilent>5))||(!local&&dev!=hardware)){
            [self stopAll:nil];notice=@"耳机或分流设备发生变化，已恢复原输出";
        }
    }
    if(win.visible||cycle%5==0)[self update];
}
-(void)update{
    if(!win)return;
    BOOL running=link&&link->ready;
    BOOL stopping=link&&link->closing;
    BOOL cloud=running&&[link->source isEqual:cloudID];
    BOOL all=running&&[link->source isEqual:@"*"];
    BOOL active=running||secondApp.length>0;
    item.button.image=symbol(active?@"hifispeaker.2.fill":@"hifispeaker.2");
    item.button.title=active?@" LSX ●":link?@" LSX …":@" LSX";
    item.button.toolTip=running?[NSString stringWithFormat:@"%@ → LSX II",niceTitle(link->source)]:@"LSX Deck";
    value.stringValue=[NSString stringWithFormat:@"%d%%",(int)lround(volume*100)];
    headline.stringValue=notice.length?notice:(running?[NSString stringWithFormat:@"%@ → AirPlay 2",niceTitle(link->source)]:link?link->status:@"待命 · 点击下方按钮连接");
    headline.textColor=notice.length?NSColor.systemOrangeColor:running?accent():NSColor.secondaryLabelColor;
    subtitle.stringValue=running?@"切换音箱播放的内容":@"要让音箱播放什么？";
    if(!fallback.length)fallback=Audio::name(Audio::defaultOutput());
    if(secondApp.length){
        localText.stringValue=[NSString stringWithFormat:@"另一路  %@ → %@",niceTitle(secondApp),Audio::name(Audio::device(secondUID))];
    }else if(all)localText.stringValue=@"其他设备可在「耳机分流」里单独指定。";
    else localText.stringValue=[NSString stringWithFormat:@"其余声音留在%@",fallback];
    playMusic.bezelColor=cloud?accent():nil;playAll.bezelColor=all?accent():nil;
    playMusic.enabled=playAll.enabled=choice.enabled=advanced.enabled=!stopping;
    halt.enabled=(!stopping&&link)||secondApp.length;
    latency.enabled=!link;
    if(running){
        auto cap=std::atomic_load(&link->feed);
        if(cap){
            bool hasSignal=cap->signalFrames.load()>0;
            auto skips=cap->q.trims.load()+cap->q.holes.load()+cap->q.overruns.load();
            if(skips>2)detail.stringValue=@"检测到音频中断，停止后可选择「稳定」。";
            else detail.stringValue=hasSignal?@"正在转送 · Apple 无损音频 · 44.1 kHz · 立体声":@"正在等待音频，请在所选应用里播放。";
        }
    }else if(delay==275)detail.stringValue=@"缓冲较短，容易漏音。出声不稳时选「日常」。";
    else if(delay==520)detail.stringValue=@"适合听歌。传输留有余量，声音响应会更慢。";
    else detail.stringValue=@"缓冲是发送参数，实际出声还要算上设备处理时间。";
    about.stringValue=link?@"关闭窗口仍会播放，点菜单栏 LSX 可以随时停止。":@"菜单栏 LSX 可以快速切换。无需更改系统默认输出。";
}
@end

int main(int argc,const char **argv){@autoreleasepool{
    NSApplication *app=NSApplication.sharedApplication;
    [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
    __attribute__((objc_precise_lifetime)) Deck *d=[Deck new];app.delegate=d;[app run];(void)d;return 0;
}}
