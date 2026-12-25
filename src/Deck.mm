#include "Verify.hpp"
#include "Remote.hpp"
#include "Face.hpp"
#include "Transport.hpp"
#include "SongTitle.hpp"

static NSImage *symbol(NSString *name){return [NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];}
static NSString *const wireless=@"air";
static NSString *shorten(NSString *s){return s.length<36?s:[[s substringToIndex:33] stringByAppendingString:@"…"];}
static NSString *pct(NSInteger n){return n<0?@"—":[NSString stringWithFormat:@"%ld%%",(long)n];}
static NSTextField *caption(NSView *v,NSString *text,NSRect b,CGFloat size,BOOL mono=NO){
    auto *l=[NSTextField labelWithString:text];
    l.frame=b;l.textColor=ink(kText);l.alignment=NSTextAlignmentCenter;
    l.font=mono?[NSFont monospacedDigitSystemFontOfSize:size weight:NSFontWeightSemibold]:[NSFont systemFontOfSize:size weight:NSFontWeightMedium];
    l.maximumNumberOfLines=1;l.lineBreakMode=NSLineBreakByTruncatingTail;l.selectable=NO;
    l.drawsBackground=NO;[v addSubview:l];return l;
}
static NSImage *appBadge(NSString *bid){
#ifdef MIXER_PROOF
    return symbol([bid isEqual:resolveID]?@"film":@"music.note");
#endif
    NSWorkspace *ws=NSWorkspace.sharedWorkspace;
    NSURL *url=[ws URLForApplicationWithBundleIdentifier:bid];
    return url?[ws iconForFile:url.path]:nil;
}
static NSString *outputName(NSString *v){

    return v?:@"未连接";
}
static NSArray *apps(){
    NSMutableDictionary *out=[NSMutableDictionary new];
    out[cloudID]=@"网易云音乐";out[resolveID]=@"DaVinci Resolve";out[@"com.apple.Music"]=@"Apple Music";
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

@interface Strip:NSObject {
@public
    NSString *bid,*dest,*name,*to;
    NSImage *icon;
    NSInteger trim;
    BOOL active;
    Feed local;
}
-(instancetype)initWithKey:(NSString*)key;
-(BOOL)air;
-(void)releaseLocal;
@end
@implementation Strip
-(instancetype)initWithKey:(NSString*)key{
    if((self=[super init])){
        bid=key;dest=wireless;trim=100;icon=appBadge(key);name=niceTitle(key);
    }
    return self;
}
-(BOOL)air{return [dest isEqual:wireless];}
-(void)releaseLocal{if(local){local->stop();local.reset();}}
@end
struct PanelStrip {
    DeviceButton *choose=nil,*patch=nil,*rocker=nil,*spare=nil;
    LevelControl *knob=nil;
    ChannelLamp *vu=nil;
    NSTextField *percent=nil;
};
struct PanelMain {
    Display *lcd=nil;
    LevelControl *fader=nil;
};

#ifdef MIXER_PROOF
@interface TestWheelEvent:NSObject { @public double delta; BOOL momentum; }
@end
@implementation TestWheelEvent
-(CGFloat)scrollingDeltaY{return delta;}
-(CGFloat)scrollingDeltaX{return 0;}
-(double)timestamp{return 101.;}
-(BOOL)hasPreciseScrollingDeltas{return NO;}
-(BOOL)isDirectionInvertedFromDevice{return NO;}
-(NSEventPhase)momentumPhase{return momentum?NSEventPhaseChanged:NSEventPhaseNone;}
-(NSEventPhase)phase{return NSEventPhaseNone;}
@end
#endif
@interface Deck:NSObject<NSApplicationDelegate,NSMenuDelegate,NSWindowDelegate>{
    NSStatusItem *item;NSMenu *menu;
    NSWindow *win;Chassis *body;DeckScreen *screen;BridgeView *bars;
    PanelStrip ch[3];PanelMain out[2];
    AllSoundsSwitch *all;
    DeviceButton *power,*earlier,*later,*monitorButton,*skinButton;
    NSTextField *paging,*hint,*playerState;
    TapeKey *tape[Transport::keyCount];
#ifdef MIXER_PROOF
    NSInteger capturedKey;
#endif
    SongReader *songReader;
    Song::Value streamedSong;
    NSString *trackName,*statusCaption;
    NSUInteger trackGeneration;
    double nextHiddenRead;
    BOOL tapeBusy,readingPlayer;
    NSButton *playerTitle;
    DeviceButton *allowPlayer;
    unsigned transportSource,selectedSource,recentSource;
    pid_t sourcePID;
    Transport::Routes playerRoutes;
    Transport::Snapshot transportInfo;
    double lastRating;
    LSXLink *representedLink;
    NSUInteger playerGeneration;
    NSString *tapeMessage;
    double tapeMessageUntil;
    NSMutableArray<Strip*> *strips;
    NSInteger page,delay,offset;
    NSUInteger tuningChange;
    Strip *systemStrip;
    NSString *notice,*oldOutput,*fallback;
    BOOL full,quitting,menuOpen,returnAll;
    NSSet *resumeIDs;
    NSDictionary *available;
    LSXLink *link;
    SpeakerRemote *remote;
    RackHeader *menuPane;
    DeviceButton *menuRocker;
    DeckScreen *menuScreen;
    NSInteger previousGlyph;
    MenuReadout *menuValue;
    NSButton *menuLess,*menuMore;
    NSTimer *tick;
    Verifier *check;
    double nextCheck;
}
-(void)drawState;
-(void)nowPlaying;
-(void)displayPlayer:(const Transport::Snapshot&)snapshot;
-(void)sync:(BOOL)force;
-(void)updateSpeaker;
@end
@implementation Deck
-(NSMenuItem*)add:(NSMenu*)m title:(NSString*)s icon:(NSString*)icon action:(SEL)action value:(id)obj{
    NSMenuItem *i=[[NSMenuItem alloc] initWithTitle:s action:action keyEquivalent:@""];
    if(icon)i.image=symbol(icon);
    i.target=self;i.representedObject=obj;i.enabled=action!=nil;
    [m addItem:i];return i;
}
-(DeviceButton*)button:(SwitchKind)style rect:(NSRect)b label:(NSString*)name action:(SEL)action tag:(NSInteger)tag{
    DeviceButton *v=[[DeviceButton alloc]initWithFrame:b];
    v.bordered=NO;v.buttonType=NSButtonTypeMomentaryPushIn;v->kind=style;
    v.target=self;v.action=action;v.tag=tag;
    v.accessibilityLabel=name;[v show:name active:NO];[body addSubview:v];return v;
}
-(LevelControl*)level:(NSRect)b label:(NSString*)s tag:(NSInteger)i action:(SEL)sel rotary:(BOOL)knob hardware:(BOOL)hw{
    LevelControl *v=[[LevelControl alloc] initWithFrame:b];
    v.target=self;v.action=sel;v.tag=i;v.accessibilityLabel=s;
    v->rotary=knob;v->hardware=hw;v.minValue=0;v.maxValue=100;v.continuous=YES;
    v.toolTip=hw?@"音箱本机音量 · 滚轮每格 1%，上下拖动可连续调节":@"上下拖动或滚轮调节 · 按住 ⇧ 拖动可微调";
    [body addSubview:v];return v;
}
-(void)buildWindow{
    win=[[NSWindow alloc] initWithContentRect:R(0,0,W,H) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    win.title=@"LSX Deck";win.releasedWhenClosed=NO;win.delegate=self;
    body=[[Chassis alloc] initWithFrame:R(0,0,W,H)];body.wantsLayer=YES;
    body.appearance=[NSAppearance appearanceNamed:NSAppearanceNameAqua];win.contentView=body;
    screen=[[DeckScreen alloc]initWithFrame:R(89,12,256,38)];[body addSubview:screen];
    power=[self button:SwitchKind::power rect:R(396,13,54,35) label:@"总开关" action:@selector(master:) tag:0];
    bars=[[BridgeView alloc] initWithFrame:R(15,59,436,63)];
    bars.toolTip=@"左边是实际发送的左右声道峰值。右边按缓冲与设备延时估算同一信号的播出时间，不使用麦克风。";
    bars->tuner.target=self;bars->tuner.action=@selector(tune:);
    [body addSubview:bars];
    // Routing and paging sit above the three strips. The right-hand fader is
    // reserved for hardware volume, well away from the per-channel controls.
    all=[[AllSoundsSwitch alloc]initWithFrame:R(14,123,202,37)];
    all.bordered=NO;all.buttonType=NSButtonTypeMomentaryPushIn;all.target=self;all.action=@selector(all:);
    all.toolTip=@"向左关闭，向右开启整机发送。单独分配给耳机或其他本机输出的应用保持原去向。";
    [body addSubview:all];
    earlier=[self button:SwitchKind::key rect:R(239,126,30,31) label:@"‹" action:@selector(turn:) tag:-1];
    earlier.accessibilityLabel=@"上一页";paging=caption(body,@"1/1",R(269,134,36,18),11,YES);
    later=[self button:SwitchKind::key rect:R(305,126,30,31) label:@"›" action:@selector(turn:) tag:1];
    later.accessibilityLabel=@"下一页";
    for(int i=0;i<3;i++){
        auto &p=ch[i];int x=14+108*i;
        p.choose=[self button:SwitchKind::menu rect:R(x+6,179,96,30) label:@"选择应用" action:@selector(sourceMenu:) tag:i];
        p.knob=[self level:R(x+14,210,64,63) label:@"通道音量" tag:i action:@selector(trim:) rotary:YES hardware:NO];
        p.vu=[[ChannelLamp alloc]initWithFrame:R(x+84,214,9,56)];[body addSubview:p.vu];
        p.percent=caption(body,@"100%",R(x+6,273,96,16),12.5,YES);
        p.patch=[self button:SwitchKind::patch rect:R(x+6,289,96,29) label:@"去向" action:@selector(destMenu:) tag:i];
        p.rocker=[self button:SwitchKind::rocker rect:R(x+10,320,88,34) label:@"通道开关" action:@selector(toggle:) tag:i];
        p.spare=[self button:SwitchKind::spare rect:R(x+5,179,98,175) label:@"加通道" action:@selector(addChannel:) tag:i];
    }
    auto &master=out[1];
    master.lcd=[[Display alloc] initWithFrame:R(352,152,90,38)];[body addSubview:master.lcd];
    master.fader=[self level:R(359,192,81,164) label:@"音箱音量" tag:1 action:@selector(slide:) rotary:NO hardware:YES];
    // Transport lines up with CH 01–03. Separate rating from plain navigation.
    // The negative action sits directly under Next, the only direction it goes.
    playerTitle=[[SourceTitle alloc] initWithFrame:NSZeroRect];
    playerTitle.title=@"播放控制";playerTitle.target=self;playerTitle.action=@selector(choosePlayer:);
    playerTitle.frame=R(129,397,94,15);playerTitle.bordered=NO;playerTitle.alignment=NSTextAlignmentCenter;
    playerTitle.font=[NSFont systemFontOfSize:11.5 weight:NSFontWeightBold];
    [body addSubview:playerTitle];
    allowPlayer=[self button:SwitchKind::key rect:R(135,412,82,16) label:@"允许控制" action:@selector(authorizePlayer:) tag:0];
    allowPlayer.hidden=YES;
    playerState=caption(body,@"等待音源",R(129,412,94,15),10.0);
    playerState.alignment=NSTextAlignmentCenter;playerState.textColor=ink(kIce);
    for(int i=0;i<Transport::keyCount;i++){
        const NSRect positions[]={
            R(18,362,100,34), R(126,362,100,34), R(234,362,100,34),
            R(18,396,100,33), R(234,396,100,33)
        };
        auto *t=[[TapeKey alloc]initWithFrame:positions[i]];
        tape[i]=t;t.bordered=NO;t.title=@"";t.buttonType=NSButtonTypeMomentaryPushIn;t.tag=i;
        t.target=self;t.action=@selector(transport:);
        [t player:@"播放控制" active:NO liked:NO enabled:NO hint:@"请先打开音乐通道"];[body addSubview:t];
    }
    auto &timing=out[0];
    timing.lcd=[[Display alloc] initWithFrame:R(375,363,77,25)];timing.lcd->milliseconds=YES;[body addSubview:timing.lcd];
    timing.fader=[self level:R(344,390,108,39) label:@"无线缓冲" tag:0 action:@selector(slide:) rotary:NO hardware:NO];
    timing.fader->stepped=YES;timing.fader.maxValue=2;
    skinButton=[self button:SwitchKind::menu rect:R(15,437,86,29) label:@"皮肤" action:@selector(skinPicker:) tag:0];
    hint=caption(body,@"",R(103,443,235,18),11);
    monitorButton=[self button:SwitchKind::monitor rect:R(344,437,107,29) label:@"同步监看 ↗" action:@selector(monitor:) tag:0];
    monitorButton.toolTip=@"打开 LSX Monitor，延后预览画面来对齐无线声音";
    [self repaintFinish];
    [win center];
#ifndef MIXER_PROOF
    [win setFrameAutosaveName:@"LSXDeckMixer2"];
#endif
}

-(Strip*)strip:(NSInteger)slot {
    NSInteger n=page*3+slot;
    if(full){if(n==0)return systemStrip;n--;}
    return n>=0&&(NSUInteger)n<strips.count?strips[n]:nil;
}
-(Strip*)find:(NSString*)bid{
    for(Strip *s in strips)if([s->bid isEqual:bid])return s;
    return nil;
}
-(Strip*)ensure:(NSString*)bid{
    Strip *s=[self find:bid];if(!s){s=[[Strip alloc]initWithKey:bid];[strips addObject:s];}
    page=([strips indexOfObject:s]+(full?1:0))/3;return s;
}
-(void)loadSettings{
    auto *prefs=NSUserDefaults.standardUserDefaults;
    deckSkin=skinFrom([prefs stringForKey:@"skin-v1"]);
    NSInteger d=[prefs integerForKey:@"lead-v1"];
    delay=BufferPresets::restore(d);
    offset=BufferPresets::fine(delay,[prefs integerForKey:@"lead-trim-v1"]);
    if(d!=delay)[prefs setInteger:delay forKey:@"lead-v1"];
    systemStrip=[[Strip alloc]initWithKey:@"*"];systemStrip->name=@"整机";systemStrip->icon=symbol(@"macbook");
    BOOL migrating=![prefs objectForKey:@"system-trim"];
    double old=[prefs objectForKey:@"volume"]?std::clamp([prefs doubleForKey:@"volume"],0.,1.):1.;
    systemStrip->trim=migrating?lround(100.*old):std::clamp<NSInteger>([prefs integerForKey:@"system-trim"],0,100);
    strips=[NSMutableArray new];
    NSArray *saved=[prefs arrayForKey:@"layout-v2"];
    for(NSDictionary *entry in saved){
        if(![entry isKindOfClass:NSDictionary.class])continue;
        NSString *key=entry[@"app"];
        if(![key isKindOfClass:NSString.class]||!key.length||[key isEqual:@"*"]||[key hasPrefix:@"io.github.lsxdeck.LSX"]||[self find:key])continue;
        Strip *s=[self ensure:key];s->trim=std::clamp<NSInteger>([entry[@"trim"] integerValue],0,100);
        if([entry[@"to"] isKindOfClass:NSString.class])s->dest=entry[@"to"];
        if([entry[@"device"] isKindOfClass:NSString.class])s->to=entry[@"device"];
        if([s->name isEqual:key]&&[entry[@"title"] isKindOfClass:NSString.class])s->name=entry[@"title"];
    }
    if(!saved){[self ensure:cloudID];[self ensure:resolveID];}
    if(migrating){for(Strip *s in strips)if([s air])s->trim=lround(s->trim*old);[self save];}
    page=0;
}
-(void)save{
#ifndef MIXER_PROOF
    NSMutableArray *settings=[NSMutableArray new];
    for(Strip *s in strips)
        [settings addObject:@{@"app":s->bid,@"title":s->name,@"trim":@(s->trim),@"to":s->dest,@"device":s->to?:@""}];
    [NSUserDefaults.standardUserDefaults setObject:settings forKey:@"layout-v2"];
    [NSUserDefaults.standardUserDefaults setInteger:systemStrip->trim forKey:@"system-trim"];
#endif
}
-(void)syncValue:(LevelControl*)knob n:(NSInteger)n {
    if(!knob->dragging&&knob.integerValue!=n){knob.integerValue=n;knob.needsDisplay=YES;}
}
-(void)updateSpeaker{
    if(!remote||!body)return;
    NSInteger n=[remote displayLevel];BOOL can=[remote enabled];
    auto &f=out[1];[f.lcd show:(int)n dimmed:!can];
    f.fader.enabled=can;[self syncValue:f.fader n:std::max<NSInteger>(0,n)];
    menuLess.enabled=can&&n>0;
    menuMore.enabled=can&&n<remote->maximum;
    if(!can||(remote->lastIssue>0&&NSDate.timeIntervalSinceReferenceDate-remote->lastIssue<.12))f.fader->dragging=NO;
    menuValue.stringValue=[NSString stringWithFormat:@"音箱  %@%@",pct(n),remote->muted&&remote->good?@" 静音":@""];
    menuValue.textColor=ink(can?kIce:0x9da39f);
    menuValue.toolTip=remote->message?:([remote->input isEqual:@"standby"]?@"音箱待机，打开通道可唤醒":@"在这里滚动，或用旁边的按钮调节 KEF 本机音量");
}
-(BOOL)on{
    if(full)return YES;
    for(Strip *s in strips)if(s->active)return YES;
    return NO;
}
-(NSString*)summaryLine{
    if(link&&link->closing)return link->error?:@"正在断开…";
    if(link&&(!link->ready||link->recovering||link->fault.length))return link->status;
    if(link){
        NSString *label=full?@"全部声音":link->wanted.count>1?[NSString stringWithFormat:@"%lu 路混音",(unsigned long)link->wanted.count]:compactName(niceTitle(link->source));
        return [label stringByAppendingString:@"  →  LSX II"];
    }
    for(Strip *s in strips)if(s->active)return [NSString stringWithFormat:@"%@  →  %@",compactName(s->name),compactName(s->to)];
    if([remote->input isEqual:@"standby"]&&remote->good)return @"LSX II  ·  待机";
    if(!remote->good)return remote->lastIssue?@"LSX II  ·  离线":@"LSX II  ·  读取中";
    return @"LSX II  ·  就绪";
}
-(void)indicators{
    BOOL running=link&&link->ready;
    NSString *under=@"拨开通道即可发送",*help=@"旋钮、推子和缓冲都支持滚轮";
    NSInteger locals=0;
    for(Strip *s in strips)if(s->active&&![s air])locals++;
    if(running){
        under=link->playing?@"AirPlay 2  ·  ALAC  44.1 kHz":@"AirPlay 2  ·  等待音箱确认";
        if(locals)under=[under stringByAppendingFormat:@"  +  %ld 路本机",(long)locals];
        bool any=false;uint64_t skips=0;
        Bank bank=std::atomic_load(&link->bank);
        if(bank)for(auto &cap:bank->tracks){any|=cap->signalFrames>0;skips+=cap->q.holes+cap->q.trims+cap->q.overruns;}
        if(!any)help=@"等待音频 · 请在选定的应用里播放";
        else if(skips>2)help=delay==BufferPresets::rapid?@"发送有中断，可试耳机档":delay==BufferPresets::normal?@"发送有中断，可试沙漏档":@"发送有中断，请检查本机音频";
        else if(!full)help=[NSString stringWithFormat:@"其余声音  →  %@",fallback?:@"Mac"];
        else help=@"总开关关闭后恢复原输出";
    }else if(link)under=@"AirPlay 2  ·  保留 Mac 默认输出";
    else if(locals)under=[NSString stringWithFormat:@"%ld 路本机分流",(long)locals];
    else if(remote->good&&[remote->input isEqual:@"standby"])under=@"打开 LSX 通道即可唤醒";
    else if(remote->good)under=[NSString stringWithFormat:@"输入  %@  ·  拨开通道开始分流",[remote->input isEqual:@"wifi"]?@"Wi-Fi":[remote->input uppercaseString]];
    if(remote->muted&&remote->good)help=@"音箱已静音";
    if(remote->message.length)help=remote->message;
    if(link&&link->error.length)help=link->error;
    if(notice.length)help=notice;
    if(tapeMessage.length&&NSDate.timeIntervalSinceReferenceDate<tapeMessageUntil)help=tapeMessage;
    NSString *line=[self summaryLine];
    [screen line:line info:under tint:notice.length||remote->message.length||(!running&&link)?kGold:kIce];
    if(win.visible){
        NSString *base=[NSString stringWithFormat:@"基准 %ld ms，微调 %+ld ms，发送缓冲 %ld ms。实际出声还要加上处理时间。",(long)delay,(long)offset,(long)(delay+offset)];
        if(running&&link->stats[@"packets"]){
            uint64_t gaps=0;
            Bank tracks=std::atomic_load(&link->bank);
            if(tracks)for(auto &input:tracks->tracks)gaps+=input->q.holes+input->q.trims+input->q.overruns;
            base=[base stringByAppendingFormat:@"\n已应用 %d ms · 调度补发 %@ 包 · 重连 %u 次",link->actualMs.load(),link->stats[@"recovered"]?:@0,link->retries.attempts];
            base=[base stringByAppendingFormat:@"\n当前连接已发送 %@ 包 · 重传 %@ · 发送晚点 %@\n当前通道队列异常 %llu 次。只统计发送侧。",link->stats[@"packets"],link->stats[@"retries"]?:@0,link->stats[@"late"]?:@0,gaps];
        }
        if(![out[0].lcd.toolTip isEqual:base])out[0].lcd.toolTip=base;
    }
    if(![hint.stringValue isEqual:help]){hint.stringValue=help;hint.toolTip=help;}
    BOOL connected=running&&link->playing;
    NSString *shortLabel=@"LSX";
    if(connected){
        NSString *from=full?@"整机":link->wanted.count>1?[NSString stringWithFormat:@"%lu 路",(unsigned long)link->wanted.count]:compactName(niceTitle(link->source));
        if(from.length>6)from=@"LSX";
        shortLabel=statusCaption.length?statusCaption:from;
    }else if(link)shortLabel=link->closing?@"断开中":@"连接中";
    else if(locals)shortLabel=@"本机分流";
    if(item){
        NSString *title=[@" " stringByAppendingString:shortLabel];
        NSInteger glyph=1+(isAmber()?4:0)+(connected||locals?1:link?2:0);
        if(previousGlyph!=glyph){
            item.button.image=switchGlyph(connected||locals,link&&!connected);
            previousGlyph=glyph;
        }
        if(![item.button.title isEqual:title])item.button.title=title;
        NSString *detail=connected&&trackName.length?trackName:shortLabel;
        item.button.toolTip=[NSString stringWithFormat:@"%@ · %@ · 点开调音台开关",detail,notice?:line];
        item.button.accessibilityLabel=[@"LSX Deck · " stringByAppendingString:detail];
    }
    if(menuPane){
        NSString *header=connected?(trackName?:shortLabel):line;
        NSString *info=connected?[NSString stringWithFormat:@"AirPlay 2   ·   %ld ms",(long)(delay+offset)]:under;
        if(tapeMessage.length&&NSDate.timeIntervalSinceReferenceDate<tapeMessageUntil)info=tapeMessage;
        [menuScreen line:header info:info tint:connected?kIce:kGold];
        BOOL enabled=[self on];[menuRocker show:enabled?@"总开关 已开":@"总开关 已关" active:enabled];
        menuRocker.accessibilityLabel=menuRocker->legend;
        menuRocker.toolTip=enabled?@"停止分流，恢复原输出":@"打开上次关闭的分流";
    }
}
-(void)drawState{
    if(!body)return;
    BOOL enabled=[self on];
    NSInteger used=(NSInteger)strips.count+(full?1:0);
    NSInteger pages=1+used/3; // Always expose one empty channel, even on a full page.
    page=std::clamp<NSInteger>(page,0,pages-1);
    if(body->page!=page){body->page=(int)page;body.needsDisplay=YES;}
    paging.stringValue=[NSString stringWithFormat:@"%ld/%ld",(long)page+1,(long)pages];
    earlier.enabled=page>0;later.enabled=page+1<pages;
    if(systemStrip)systemStrip->active=full;
    for(int i=0;i<3;i++){
        auto &p=ch[i];Strip *s=[self strip:i];
        p.choose.hidden=p.patch.hidden=p.knob.hidden=p.vu.hidden=p.percent.hidden=p.rocker.hidden=!s;
        p.spare.hidden=page*3+i!=used;
        if(!s)continue;
        p.choose->kind=s==systemStrip?SwitchKind::key:SwitchKind::menu;
        p.patch->kind=s==systemStrip?SwitchKind::key:SwitchKind::patch;
        p.choose->badge=s->icon;p.choose.needsDisplay=YES;
        [p.choose show:compactName(s->name) active:NO];p.choose.accessibilityLabel=s->name;
        p.choose.toolTip=s==systemStrip?@"整机无线音量 · 拨杆关闭整机分流":[s->name stringByAppendingString:@" · 点按更换或移除通道"];
        [self syncValue:p.knob n:s->trim];p.percent.stringValue=pct(s->trim);
        p.knob.accessibilityLabel=[s->name stringByAppendingString:@" 通道音量"];
        NSString *route=[s air]?@"LSX II":available[s->dest]?compactName(available[s->dest]):@"未连接";
        [p.patch show:route active:s->active];
        p.patch.toolTip=[s air]?@"AirPlay 2 → LSX II · 点按更换去向":outputName(available[s->dest]?:s->to);
        p.patch.accessibilityLabel=[NSString stringWithFormat:@"%@ 去向 %@",s->name,route];
        NSString *state=[NSString stringWithFormat:@"%@  %@",s->name,s->active?@"已开":@"已关"];
        [p.rocker show:state active:s->active];p.rocker.accessibilityLabel=state;p.rocker.toolTip=[NSString stringWithFormat:@"%@ → %@ · 左关右开",s->name,route];
    }
    [power show:enabled?@"总开关 已开":@"总开关 已关" active:enabled];power.accessibilityLabel=power->legend;
    power.toolTip=enabled?@"停止所有分流，恢复原输出":@"重新开启上次关闭的通道";
    [all reflect:full];
    [self displayLead];
    [self updateSpeaker];[self indicators];
#ifndef MIXER_PROOF
    [self nowPlaying];
#endif
}

-(void)displayLead{
    int pos=BufferPresets::slot(delay);
    [bars->tuner calibrate:delay offset:offset];
    auto &f=out[0];[f.lcd show:(int)(delay+offset) dimmed:NO];[self syncValue:f.fader n:pos];
    NSString *name=pos==0?@"短缓冲":pos==1?@"日常":@"稳定";
    f.fader.accessibilityLabel=[NSString stringWithFormat:@"无线缓冲 %@ %ld 毫秒",name,(long)delay];
    f.fader.toolTip=@"从左到右 · 闪电 305 ms，耳机 380 ms，沙漏 520 ms。点按切换，滚轮一格换一档。";
    f.lcd.toolTip=[NSString stringWithFormat:@"%@ · 发送缓冲 %ld 毫秒，实际出声还要加上处理时间",name,(long)(delay+offset)];
}
-(void)setLeadPosition:(NSInteger)n{
    NSInteger next=BufferPresets::at(n);
    [self syncValue:out[0].fader n:std::clamp<NSInteger>(n,0,2)];
    if(delay==next)return;
    delay=next;offset=0;++tuningChange;[self displayLead];
    if(link&&!link->closing)link->targetMs=(int)delay;
#ifndef MIXER_PROOF
    [NSUserDefaults.standardUserDefaults setInteger:delay forKey:@"lead-v1"];
    [NSUserDefaults.standardUserDefaults setInteger:0 forKey:@"lead-trim-v1"];
    [NSDistributedNotificationCenter.defaultCenter postNotificationName:@"io.github.lsxdeck.LSXDeck.lead" object:[@(delay) stringValue] userInfo:nil deliverImmediately:YES];
#endif
}
-(void)commitTrim{
#ifndef MIXER_PROOF
    [NSUserDefaults.standardUserDefaults setInteger:offset forKey:@"lead-trim-v1"];
#endif
    if(link&&!link->closing)link->targetMs=BufferPresets::effective(delay,offset);
}
-(void)tune:(SyncTuner*)sender{
    offset=BufferPresets::fine(delay,sender.integerValue);
    [self displayLead];[self indicators];
#ifdef MIXER_PROOF
    [self commitTrim];
#else
    // Coalesce a drag into one buffer transition. The monitor stays on the
    // base preset so it doesn't move the picture together with the sound.
    NSUInteger ticket=++tuningChange;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,115*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        if(!self->quitting&&ticket==self->tuningChange)[self commitTrim];
    });
#endif
}
-(void)slide:(LevelControl*)sender{
    if(sender->hardware)[remote setTarget:sender.integerValue];
    else [self setLeadPosition:sender.integerValue];
}
-(void)bump:(NSButton*)sender{
    if([remote enabled])[remote setTarget:[remote displayLevel]+(sender.tag>0?1:-1)];
}
-(void)trim:(LevelControl*)sender{
    Strip *s=[self strip:sender.tag];if(!s)return;
    s->trim=sender.integerValue;ch[sender.tag].percent.stringValue=pct(s->trim);
    float g=s->trim*.01f;
    if(s->local)s->local->localGain=g;
    if(link&&[s air]&&s->active){
        NSMutableDictionary *levels=[link->levels mutableCopy];levels[s->bid]=@(g);link->levels=levels;
        Bank bank=std::atomic_load(&link->bank);if(bank){Feed f=bank->find(s->bid);if(f)f->q.gain=g;}
    }
    [self save];
}
-(void)disableAir{
    full=NO;for(Strip *s in strips)if([s air])s->active=NO;
}
-(void)disconnected{
    NSString *reason=link?link->error:nil;link=nil;
    if(quitting){[NSApp replyToApplicationShouldTerminate:YES];return;}
    if(reason.length){notice=reason;[self disableAir];}
    // A user may already have moved a switch back to ON during teardown.
    [self sync:NO];
    if(reason.length&&!win.visible)[self show:nil];
}
-(void)sync:(BOOL)force{
    if(quitting)return;
#ifdef MIXER_PROOF
    [self drawState];return; // UI tests cannot change any audio route.
#endif
    auto inputs=[NSMutableArray new],skip=[NSMutableArray new];
    auto levels=[NSMutableDictionary new];
    if(full){[inputs addObject:@"*"];levels[@"*"]=@(systemStrip->trim*.01f);}
    auto device=Audio::defaultOutput();
    if(Audio::type(device)==kAudioDeviceTransportTypeAirPlay&&[self on]){
        notice=@"请先将 Mac 默认输出切回内置扬声器或耳机";
        [self disableAir];[inputs removeAllObjects];for(Strip *s in strips)s->active=NO;
    }
    for(Strip *s in strips){
        if(s->local&&(!s->active||[s air]||![s->local->localUID isEqual:s->dest]))[s releaseLocal];
        if(!s->active)continue;
        if([s air]){
            if(!full){[inputs addObject:s->bid];levels[s->bid]=@(s->trim*.01f);}
            continue;
        }
        if(!s->local){
            // A local route must not overlap its previous AirPlay track.
            if(link&&link->ready&&[link->wanted containsObject:s->bid]){
                Bank previous=std::atomic_load(&link->bank);
                Feed f=previous?previous->find(s->bid):Feed{};if(f)f->stop();
            }
            auto f=std::make_shared<Audio::Capture>();f->localGain=s->trim*.01f;
            NSString *problem=f->open(s->bid,s->dest);
            if(problem){s->active=NO;notice=problem;continue;}
            s->local=f;
        }
        [skip addObject:s->bid];
    }
    if(!inputs.count){
        if(link)[link stop];
    }else if(link){
        if(!link->closing&&(force||![link->wanted isEqual:inputs]||![link->excluded isEqual:skip]||![link->levels isEqual:levels])){
            [link configure:inputs skip:skip levels:levels force:force&&link->ready];
        }
    }else{
        oldOutput=Audio::uid(device);
        link=[[LSXLink alloc] initWithSource:inputs.firstObject skip:skip.firstObject delay:BufferPresets::effective(delay,offset) gain:1.f];
        __weak Deck *weak=self;
        link->changed=^{Deck *d=weak;if(d){[d drawState];if(d->link&&d->link->ready)[d->remote refresh];}};
        link->completed=^{Deck *d=weak;if(d)[d disconnected];};
        [link configure:inputs skip:skip levels:levels force:NO];
        if(![link launch]){[self disconnected];return;}
    }
    [self save];[self drawState];
}
-(void)stopAll:(id)sender{
    if([self on]){
        NSMutableSet *list=[NSMutableSet new];returnAll=full;
        for(Strip *s in strips)if(s->active)[list addObject:s->bid];resumeIDs=list;
    }
    notice=nil;full=NO;
    for(Strip *s in strips){s->active=NO;[s releaseLocal];}
    if(link)[link stop];[self drawState];
}
-(void)master:(id)sender{
    if([self on]){[self stopAll:nil];return;}
    notice=nil;full=returnAll;
    for(Strip *s in strips)s->active=[resumeIDs containsObject:s->bid]&&(!full||![s air]);
    if(![self on]){
        Strip *first=[self find:cloudID]?:strips.firstObject?:[self ensure:cloudID];
        first->active=YES;page=[strips indexOfObject:first]/3;
    }
    [self sync:NO];
}
-(void)toggle:(NSButton*)sender{
    Strip *s=[self strip:sender.tag];if(!s)return;
    if(s==systemStrip){[self all:nil];return;}
    notice=nil;s->active=!s->active;
    if([s air])full=NO;
    [self sync:NO];
}
-(void)all:(id)sender{
    notice=nil;
    if(full)full=NO;else{[self disableAir];full=YES;page=0;}
    [self sync:NO];
}
-(void)solo:(NSMenuItem*)sender{
    notice=nil;[self disableAir];
    Strip *s=[self ensure:sender.representedObject];s->dest=wireless;s->active=YES;
    [self sync:NO];if(notice.length)[self show:nil];
}
-(void)direct:(NSMenuItem*)sender{
    notice=nil;
    NSArray *pair=sender.representedObject;
    Strip *s=[self ensure:pair.firstObject];s->dest=pair.lastObject;s->to=available[s->dest];s->active=YES;
    [self sync:NO];if(notice.length)[self show:nil];
}
-(void)turn:(NSButton*)sender{page+=sender.tag;[self drawState];}
-(void)pick:(NSMenuItem*)sender{
    NSArray *p=sender.representedObject;NSString *key=p.firstObject;
    Strip *old=p.count>1?[self find:p[1]]:nil;
    if([self find:key]){[self ensure:key];[self drawState];return;}
    if(old){
        NSUInteger at=[strips indexOfObject:old];
        Strip *replacement=[[Strip alloc] initWithKey:key];replacement->dest=old->dest;replacement->to=old->to;replacement->trim=old->trim;
        [old releaseLocal];strips[at]=replacement;page=(at+(full?1:0))/3;
    }else [self ensure:key];
    notice=nil;[self sync:NO];
}
-(void)drop:(NSMenuItem*)sender{
    Strip *s=[self find:sender.representedObject];if(!s)return;
    [s releaseLocal];[strips removeObject:s];notice=nil;[self sync:NO];
}
-(void)chooseOutput:(NSMenuItem*)sender{
    NSArray *p=sender.representedObject;Strip *s=[self find:p.firstObject];if(!s)return;
    notice=nil;s->dest=p.lastObject;s->to=available[s->dest];
    if(s->active&&[s air])full=NO;
    [self sync:NO];
}
-(void)pop:(NSMenu*)m from:(NSButton*)b{
    [m popUpMenuPositioningItem:nil atLocation:NSMakePoint(0,NSHeight(b.bounds)+1) inView:b];
}
-(void)choices:(NSButton*)sender replacing:(Strip*)old{
    NSMenu *m=[NSMenu new];m.autoenablesItems=NO;
    if(old){
        [self add:m title:[@"移除 " stringByAppendingString:old->name] icon:@"minus.circle" action:@selector(drop:) value:old->bid];
        [m addItem:NSMenuItem.separatorItem];
    }
    [self add:m title:old?@"更换应用 · 默认关闭新通道":@"选择应用 · 添加后拨开通道" icon:nil action:nil value:nil];
    for(NSString *key in apps()){
        Strip *found=[self find:key];
        NSString *title=shorten(niceTitle(key));
        if(found&&found!=old)title=[title stringByAppendingFormat:@"   ·  CH %02lu",(unsigned long)[strips indexOfObject:found]+1];
        auto *i=[self add:m title:title icon:nil action:@selector(pick:) value:old?@[key,old->bid]:@[key]];
        if(found)i.state=NSControlStateValueOn;
        if(old&&found)i.enabled=NO;
    }
    [self pop:m from:sender];
}
-(void)sourceMenu:(NSButton*)sender{Strip *s=[self strip:sender.tag];if(s!=systemStrip)[self choices:sender replacing:s];}
-(void)addChannel:(NSButton*)sender{[self choices:sender replacing:nil];}
-(void)destMenu:(NSButton*)sender{
    Strip *s=[self strip:sender.tag];if(!s||s==systemStrip)return;available=Audio::outputs();
    NSMenu *m=[NSMenu new];m.autoenablesItems=NO;
    auto *a=[self add:m title:@"LSX II  ·  AirPlay 2" icon:@"airplayaudio" action:@selector(chooseOutput:) value:@[s->bid,wireless]];
    if([s air])a.state=NSControlStateValueOn;
    [m addItem:NSMenuItem.separatorItem];
    for(NSString *key in [available keysSortedByValueUsingSelector:@selector(localizedStandardCompare:)]){
        auto *i=[self add:m title:outputName(available[key]) icon:nil action:@selector(chooseOutput:) value:@[s->bid,key]];
        if([s->dest isEqual:key])i.state=NSControlStateValueOn;
    }
    [self pop:m from:sender];
}
-(void)repaintFinish{
    skinButton.toolTip=[NSString stringWithFormat:@"当前皮肤 · %@，点按切换",skinTitle(deckSkin)];
    skinButton.accessibilityLabel=[NSString stringWithFormat:@"皮肤 · %@",skinTitle(deckSkin)];
    for(NSView *v in body.subviews){
        if([v isKindOfClass:NSTextField.class])((NSTextField*)v).textColor=ink(kText);
        v.needsDisplay=YES;
    }
    hint.textColor=ink(0x384242);playerState.textColor=ink(kIce);body.needsDisplay=YES;
    for(NSView *v in bars.subviews)v.needsDisplay=YES;
    menuPane.needsDisplay=YES;
    for(NSView *v in menuPane.subviews)v.needsDisplay=YES;
    if(remote&&item){[self updateSpeaker];[self indicators];}
}
-(void)changeSkin:(NSMenuItem*)sender{
    DeckSkin next=skinFrom(sender.representedObject);
    if(next==deckSkin)return;
    deckSkin=next;
#ifndef MIXER_PROOF
    [NSUserDefaults.standardUserDefaults setObject:skinKey(next) forKey:@"skin-v1"];
    [NSDistributedNotificationCenter.defaultCenter postNotificationName:@"io.github.lsxdeck.LSXDeck.skin" object:skinKey(next) userInfo:nil deliverImmediately:YES];
#endif
    [self repaintFinish];
}
-(NSMenu*)skinChoices{
    NSMenu *m=[NSMenu new];m.autoenablesItems=NO;
    for(DeckSkin style:{DeckSkin::Classic,DeckSkin::Amber}){
        NSMenuItem *entry=[self add:m title:skinTitle(style) icon:nil action:@selector(changeSkin:) value:skinKey(style)];
        entry.state=style==deckSkin?NSControlStateValueOn:NSControlStateValueOff;
        entry.image=samples(style);
    }
    return m;
}
-(void)skinPicker:(NSButton*)sender{[self pop:[self skinChoices] from:sender];}
-(void)monitor:(id)sender{
    NSString *identifier=@"io.github.lsxdeck.LSXMonitor";
    NSString *path=[NSBundle.mainBundle.bundlePath.stringByDeletingLastPathComponent stringByAppendingPathComponent:@"LSX Monitor.app"];
    if(![[NSBundle bundleWithPath:path].bundleIdentifier isEqual:identifier])path=[@"~/Applications/LSX Monitor.app" stringByExpandingTildeInPath];
    if(![[NSBundle bundleWithPath:path].bundleIdentifier isEqual:identifier]){
        notice=@"未找到 LSX Monitor.app";[self show:nil];return;
    }
    auto *cfg=[NSWorkspaceOpenConfiguration configuration];cfg.activates=YES;cfg.createsNewApplicationInstance=NO;
    [NSWorkspace.sharedWorkspace openApplicationAtURL:[NSURL fileURLWithPath:path] configuration:cfg completionHandler:^(NSRunningApplication *,NSError *err){
        if(err)dispatch_async(dispatch_get_main_queue(),^{self->notice=@"未能打开同步监看";[self show:nil];});
    }];
}
-(void)buildPane{
    menuPane=[[RackHeader alloc]initWithFrame:R(0,0,262,100)];
    menuPane.appearance=[NSAppearance appearanceNamed:NSAppearanceNameAqua];
    menuScreen=[[DeckScreen alloc]initWithFrame:R(10,9,186,38)];[menuPane addSubview:menuScreen];
    menuRocker=[[DeviceButton alloc] initWithFrame:R(201,8,54,40)];
    menuRocker.bordered=NO;menuRocker.buttonType=NSButtonTypeMomentaryPushIn;menuRocker->kind=SwitchKind::power;
    menuRocker.target=self;menuRocker.action=@selector(master:);[menuPane addSubview:menuRocker];
    menuValue=[[MenuReadout alloc] initWithFrame:R(13,67,134,22)];
    menuValue.bordered=NO;menuValue.selectable=NO;menuValue.editable=NO;menuValue.drawsBackground=NO;
    menuValue.stringValue=@"音箱   —";menuValue.font=[NSFont monospacedDigitSystemFontOfSize:14 weight:NSFontWeightBold];
    [menuPane addSubview:menuValue];__weak Deck *weak=self;
    menuValue->increment=^(int delta){Deck *d=weak;if(d&&[d->remote enabled])[d->remote setTarget:[d->remote displayLevel]+delta];};
    menuValue.alignment=NSTextAlignmentCenter;
    for(int j=0;j<2;j++){
        auto *b=[[DeviceButton alloc]initWithFrame:R(157+49*j,59,48,35)];
        b.tag=j?2:-2;b.bordered=NO;b.buttonType=NSButtonTypeMomentaryPushIn;b->kind=SwitchKind::key;
        [b show:j?@"＋":@"−" active:NO];b.target=self;b.action=@selector(bump:);
        b.accessibilityLabel=j?@"音箱音量加 1%":@"音箱音量减 1%";
        [menuPane addSubview:b];if(j)menuMore=b;else menuLess=b;
    }
    [self displayPlayer:transportInfo];[self updateSpeaker];[self indicators];
}
-(void)menuWillOpen:(NSMenu*)m{if(m==menu){menuOpen=YES;[self nowPlaying];[remote refresh];}}
-(void)menuDidClose:(NSMenu*)m{if(m==menu)menuOpen=NO;}
-(void)menuNeedsUpdate:(NSMenu*)m{
    if(m!=menu)return;[m removeAllItems];
    if(!menuPane)[self buildPane];[self indicators];[self updateSpeaker];
    NSMenuItem *panel=[NSMenuItem new];panel.view=menuPane;panel.enabled=YES;[m addItem:panel];
    if(notice.length)[self add:m title:notice icon:nil action:nil value:nil];
    [m addItem:NSMenuItem.separatorItem];
    [self add:m title:@"打开调音台" icon:@"slider.horizontal.3" action:@selector(show:) value:nil];
    [self add:m title:@"打开同步监看" icon:@"rectangle.on.rectangle" action:@selector(monitor:) value:nil];
    auto *appearance=[self add:m title:@"皮肤" icon:@"paintpalette" action:nil value:nil];
    appearance.enabled=YES;appearance.submenu=[self skinChoices];
    [m addItem:NSMenuItem.separatorItem];
    auto *music=[self add:m title:@"仅网易云音乐" icon:@"music.note" action:@selector(solo:) value:cloudID];
    if(link&&link->wanted.count==1&&[link->source isEqual:cloudID]&&!link->closing)music.state=NSControlStateValueOn;
    auto *global=[self add:m title:@"全部声音" icon:@"macbook" action:@selector(all:) value:nil];
    if(full)global.state=NSControlStateValueOn;
    auto *appsItem=[self add:m title:@"单独转送其他应用" icon:@"app.dashed" action:nil value:nil];
    appsItem.enabled=YES;NSMenu *sources=[NSMenu new];sources.autoenablesItems=NO;appsItem.submenu=sources;
    NSArray *keys=apps();
    for(NSString *key in keys){
        if([key isEqual:cloudID])continue;
        auto *i=[self add:sources title:shorten(niceTitle(key)) icon:nil action:@selector(solo:) value:key];
        if(link&&[link->wanted containsObject:key])i.state=NSControlStateValueOn;
    }
    auto *extra=[self add:m title:@"耳机或其他输出" icon:@"headphones" action:nil value:nil];
    extra.enabled=YES;NSMenu *devices=[NSMenu new];devices.autoenablesItems=NO;extra.submenu=devices;
    available=Audio::outputs();
    for(NSString *dev in [available keysSortedByValueUsingSelector:@selector(localizedStandardCompare:)]){
        auto *dest=[self add:devices title:outputName(available[dev]) icon:nil action:nil value:nil];dest.enabled=YES;
        NSMenu *sub=[NSMenu new];sub.autoenablesItems=NO;dest.submenu=sub;
        for(NSString *key in keys){
            auto *i=[self add:sub title:shorten(niceTitle(key)) icon:nil action:@selector(direct:) value:@[key,dev]];
            Strip *s=[self find:key];if(s&&s->active&&[s->dest isEqual:dev])i.state=NSControlStateValueOn;
        }
    }
    [m addItem:NSMenuItem.separatorItem];
    [self add:m title:@"停止分流，恢复原输出" icon:@"stop.circle" action:@selector(stopAll:) value:nil].enabled=[self on];
    [self add:m title:@"退出 LSX Deck" icon:nil action:@selector(quit:) value:nil].keyEquivalent=@"q";
}
#include "PlayerPanel.inc"
-(void)show:(id)sender{
    if(!win)return;
    available=Audio::outputs();[self drawState];[remote refresh];
    [NSApp activateIgnoringOtherApps:YES];[win makeKeyAndOrderFront:nil];[self nowPlaying];
}
-(BOOL)applicationShouldHandleReopen:(NSApplication*)app hasVisibleWindows:(BOOL)visible{[self show:nil];return YES;}
-(void)quit:(id)sender{[NSApp terminate:nil];}
-(NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)app{
    quitting=YES;[tick invalidate];[songReader stop];[remote stop];
    for(Strip *s in strips)[s releaseLocal];
    if(link&&!link->ended){
        [link stop];
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,12*NSEC_PER_SEC),dispatch_get_main_queue(),^{if(self->link)[NSApp replyToApplicationShouldTerminate:YES];});
        return NSTerminateLater;
    }
    return NSTerminateNow;
}
-(void)sleep:(id)sender{
    [songReader stop];[self stopAll:nil];[remote stop];
}
-(void)startRemote{
    remote=[SpeakerRemote new];__weak Deck *weak=self;
    remote->changed=^{Deck *d=weak;if(d){[d updateSpeaker];[d indicators];}};
}
-(void)wake:(id)sender{[self startRemote];[self drawState];if(win.visible)[remote refresh];}


-(BOOL)stalled:(const Feed&)f{
    if(!f)return NO;
    uint64_t frames=f->frames.load();
    if(frames!=f->progress.frames)return f->progress.stalled(frames,true);
    BOOL expected=NO;
    for(NSDictionary *p in Audio::processes()){
        if(![p[@"on"] boolValue]||[p[@"pid"] intValue]==getpid())continue;
        if(f->global||Audio::childOf(p[@"main"],f->bundle)||Audio::childOf(p[@"bundle"],f->bundle)){
            expected=YES;break;
        }
    }
    return f->progress.stalled(frames,expected);
}
-(void)watchRoutes{
    auto dev=Audio::defaultOutput();fallback=Audio::name(dev);
    if([self on]&&Audio::type(dev)==kAudioDeviceTransportTypeAirPlay){
        [self stopAll:nil];notice=@"系统已选 AirPlay，分流已停";[self drawState];return;
    }
    BOOL resync=NO,changed=NO;
    if(link&&link->ready){
        [link watchSender];
        Bank bank=std::atomic_load(&link->bank);
        if(!link->recovering&&bank)for(auto &f:bank->tracks)if([self stalled:f]){
            [link refreshCapture];break;
        }
        NSString *uid=Audio::uid(dev);
        if(uid.length&&![oldOutput isEqual:uid]){oldOutput=uid;resync=YES;}
    }
    NSDictionary *devices=Audio::outputs();
    if(![available isEqual:devices]){available=devices;changed=YES;}
    BOOL lost=NO;
    for(Strip *s in strips)if(s->active&&![s air]&&(!available[s->dest]||[self stalled:s->local])){
        s->active=NO;[s releaseLocal];lost=YES;notice=@"分流设备已断开，该通道已恢复原输出";
    }
    if(lost&&full){full=NO;notice=@"设备已断开，整机转送已停，避免误播";}
    if(lost||resync)[self sync:resync];
    else if(changed)[self drawState];else [self indicators];
}
-(void)pulse{
    if(quitting)return;
    BOOL visible=win.visible&&!win.miniaturized;
    double now=NSDate.timeIntervalSinceReferenceDate;
    if((visible||menuOpen)&&now>remote->nextRead)[remote refresh];
    if(now>=nextCheck){
        nextCheck=now+1.;
        if(visible||link||[self on]||menuOpen)[self watchRoutes];
        if(visible||menuOpen)[self updateSpeaker];
        if(visible||link||menuOpen||transportSource)[self nowPlaying];
        double interval=visible?1./30.:.25;
        if(fabs(tick.timeInterval-interval)>.0001){
            [tick invalidate];
            tick=[NSTimer timerWithTimeInterval:interval target:self selector:@selector(pulse) userInfo:nil repeats:YES];
            [NSRunLoop.mainRunLoop addTimer:tick forMode:NSRunLoopCommonModes];
        }
    }
    if(!visible)return;
    StereoReadout send,heard;
    Bank bank;
    if(link&&link->ready){
        bank=std::atomic_load(&link->bank);
        send=link->bridge.read(0);
        if(link->playing&&(!remote->good||([remote->input isEqual:@"wifi"]&&!remote->muted&&remote->current>0)))
            heard=link->forecast.read(0);
    }
    [bars send:send heard:heard];
    for(int i=0;i<3;i++){
        Strip *s=[self strip:i];float pk=0;
        if(s&&s->active){
            Feed f=s->local?s->local:bank?bank->find(s->bid):Feed{};
            if(f)pk=f->stripPeak.exchange(0)*.0001f*s->trim*.01f;
        }
        [ch[i].vu show:pk];
    }
}
#ifdef MIXER_PROOF
#include "../checks/Proof.inc"
#endif
-(void)applicationDidFinishLaunching:(NSNotification*)n{
    signal(SIGPIPE,SIG_IGN);
    NSArray<NSString*> *args=NSProcessInfo.processInfo.arguments;
#ifdef MIXER_PROOF
    [self prove];exit(0);
#endif
    if(args.count==4&&[args[1] hasPrefix:@"--check"]){
        check=[Verifier new];[check run:args[2] type:args[1] latency:[args[3] intValue]];return;
    }
    for(NSRunningApplication *c in [NSRunningApplication runningApplicationsWithBundleIdentifier:NSBundle.mainBundle.bundleIdentifier]){
        if(c.processIdentifier==getpid()||c.terminated)continue;
        [NSDistributedNotificationCenter.defaultCenter postNotificationName:@"io.github.lsxdeck.LSXDeck.show" object:nil];
        [NSApp terminate:nil];return;
    }
    [NSDistributedNotificationCenter.defaultCenter addObserver:self selector:@selector(show:) name:@"io.github.lsxdeck.LSXDeck.show" object:nil];
    [self loadSettings];[self startRemote];
    item=[NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    item.button.imagePosition=NSImageLeft;menu=[NSMenu new];menu.delegate=self;menu.autoenablesItems=NO;item.menu=menu;
    available=Audio::outputs();fallback=Audio::name(Audio::defaultOutput());
    [self buildWindow];[self drawState];
    tick=[NSTimer timerWithTimeInterval:1./30. target:self selector:@selector(pulse) userInfo:nil repeats:YES];
    [NSRunLoop.mainRunLoop addTimer:tick forMode:NSRunLoopCommonModes];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(sleep:) name:NSWorkspaceWillSleepNotification object:nil];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(wake:) name:NSWorkspaceDidWakeNotification object:nil];
    if(![args containsObject:@"--menu"])[self show:nil];
}
@end

int main(){@autoreleasepool{
    NSApplication *app=NSApplication.sharedApplication;
    [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
    __attribute__((objc_precise_lifetime)) Deck *d=[Deck new];app.delegate=d;[app run];(void)d;return 0;
}}
