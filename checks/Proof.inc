// Compiled solely in the offscreen layout test. No network, audio or saved settings.
// Export the app's own view in sRGB without display-specific ICC or EXIF
// data. The simulated panel can be shared without identifying the monitor.
-(NSData*)previewPNG:(NSBitmapImageRep*)pixels{
    NSBitmapImageRep *rgbPixels=[pixels bitmapImageRepByConvertingToColorSpace:NSColorSpace.sRGBColorSpace
                                                               renderingIntent:NSColorRenderingIntentDefault];
    NSData *encoded=[rgbPixels representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    if(encoded.length<8)abort();
    const auto *bytes=(const unsigned char *)encoded.bytes;
    NSMutableData *pngBytes=[NSMutableData dataWithBytes:bytes length:8];
    for(NSUInteger i=8;i<encoded.length;){
        if(encoded.length-i<12)abort();
        uint32_t length;memcpy(&length,bytes+i,4);
        const NSUInteger size=(NSUInteger)ntohl(length)+12;
        if(size>encoded.length-i)abort();
        const auto *kind=bytes+i+4;
        if(!(kind[0]&32)||!memcmp(kind,"sRGB",4)||!memcmp(kind,"tRNS",4)||!memcmp(kind,"pHYs",4))
            [pngBytes appendBytes:bytes+i length:size];
        i+=size;
    }
    return pngBytes;
}
-(void)photo:(NSString*)name{
    [body layoutSubtreeIfNeeded];[body displayIfNeeded];
    NSBitmapImageRep *pixels=[body bitmapImageRepForCachingDisplayInRect:body.bounds];
    [body cacheDisplayInRect:body.bounds toBitmapImageRep:pixels];
    NSData *png=[self previewPNG:pixels];
    if(![png writeToFile:[@"build/" stringByAppendingString:name] atomically:YES])abort();
}
-(void)menuPhoto:(NSString*)name{
    if(!menuPane)[self buildPane];[self updateSpeaker];[self indicators];
    NSWindow *holder=[[NSWindow alloc]initWithContentRect:R(0,0,282,218) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    holder.appearance=[NSAppearance appearanceNamed:NSAppearanceNameAqua];
    auto *v=holder.contentView;v.wantsLayer=YES;v.layer.backgroundColor=rgb(0xf2f2f2).CGColor;
    NSImageView *badge=[NSImageView imageViewWithImage:switchGlyph(YES,NO)];
    badge.frame=R(155,185,34,18);[v addSubview:badge];
    caption(v,statusCaption?:@"LSX",R(188,183,74,21),13);
    barHost.frame=R(13,182,126,24);[v addSubview:barHost];
    menuPane.frameOrigin=NSMakePoint(10,7);[v addSubview:menuPane];
    [v layoutSubtreeIfNeeded];[v displayIfNeeded];
    auto *pixels=[v bitmapImageRepForCachingDisplayInRect:v.bounds];[v cacheDisplayInRect:v.bounds toBitmapImageRep:pixels];
    [[self previewPNG:pixels] writeToFile:[@"build/" stringByAppendingString:name] atomically:YES];
    [menuPane removeFromSuperview];[barHost removeFromSuperview];
}
-(void)prove{
    [self startRemote];remote->good=YES;remote->current=34;remote->maximum=100;remote->message=nil;
    remote->lastSeen=NSDate.timeIntervalSinceReferenceDate;remote->input=@"wifi";
    strips=[NSMutableArray new];[self ensure:cloudID];[self ensure:resolveID];systemStrip=[[Strip alloc]initWithKey:@"*"];systemStrip->name=@"整机";delay=380;
    available=@{@"test":@"显示器"};fallback=@"Mac 扬声器";
    [self buildWindow];[self drawState];[self photo:@"idle.png"];
    Strip *music=[self find:cloudID];music->active=YES;
    using namespace Transport;
    assert(!tape[Reject].enabled&&!tape[Toggle].enabled&&!tape[Love].enabled);
    assert([tape[Reject].title isEqual:@"不喜欢并下一首"]&&[tape[Toggle].title isEqual:@"播放"]&&[tape[Love].title isEqual:@"收藏"]);
    assert([tape[Previous].title isEqual:@"上一首"]&&[tape[Next].title isEqual:@"下一首"]);
    for(auto &key:tape)assert(!key.enabled);
    assert(!sending(Cloud,@[@{@"on":@1,@"main":resolveID},@{@"on":@0,@"main":cloudID}]));
    assert(sending(Cloud,@[@{@"on":@1,@"main":cloudID}]));
    assert(sending(Apple,@[@{@"on":@1,@"main":@"com.apple.Music"}]));
    assert(MusicClient::property('pTrk').descriptorType==typeObjectSpecifier);
    auto cmd=MusicClient::property('pLov',MusicClient::property('pTrk'));
    assert(cmd&&cmd.descriptorType==typeObjectSpecifier);
    keysInBar=YES;
    Snapshot cloud;cloud.access=true;transportSource=Cloud;playerRoutes.candidates=Cloud;
    Song::Value theme{@"落日航线",@"a",1};[self receiveSong:theme];
    observe(cloud,command(@"暂停"),true,false);
    observe(cloud,command(@"喜欢歌曲"),true,false);
    observe(cloud,command(@"下一个"),true,false);
    observe(cloud,command(@"上一个"),true,false);
    [self displayPlayer:cloud];assert(tape[Love].enabled&&!tape[Reject].enabled);
    assert(tape[Toggle]->playing&&[tape[Toggle].title isEqual:@"暂停"]);
    assert(tape[Previous].enabled&&tape[Next].enabled&&tape[Toggle].enabled);
    for(int i=0;i<keyCount;i++){
        assert(tape[i].tag==i);
    }
    assert(NSMidX(tape[Toggle].frame)==NSMidX(playerTitle.frame));
    assert(NSMidX(tape[Previous].frame)==NSMidX(tape[Love].frame));
    assert(NSMidX(tape[Next].frame)==NSMidX(tape[Reject].frame));
    assert(NSMaxY(tape[Next].frame)<=NSMinY(tape[Reject].frame));
    for(int i=0;i<3;i++)assert(NSMidX(tape[i].frame)==NSMidX(ch[i].rocker.frame));
    assert(NSMinX(out[0].fader.frame)>340&&NSMaxX(tape[Reject].frame)<340);
    for(auto &key:tape)assert(key.target==self&&key.action==@selector(transport:));
    for(NSView *v in body.subviews)if(!v.hidden){
        assert(NSContainsRect(body.bounds,v.frame));
        for(NSView *u in body.subviews)if(u!=v&&!u.hidden)assert(!NSIntersectsRect(u.frame,v.frame));
    }
    fprintf(stderr,"PASS transport titles, playback indicator, bundle targeting, routing layout.\n");
    Strip *edit=[self find:resolveID];edit->trim=68;edit->dest=@"test";edit->to=@"显示器";
    link=[[LSXLink alloc] initWithSource:cloudID skip:nil delay:delay gain:1.f];
    link->ready=YES;link->playing=YES;
    auto channel=std::make_shared<Audio::Capture>();channel->signalFrames=1;channel->bundle=cloudID;
    link->bank=std::make_shared<MixInputs>();link->bank->tracks.push_back(channel);
    [self drawState];[screen line:@"网易云  →  LSX II" info:@"AirPlay 2  ·  ALAC  44.1 kHz" tint:kIce];
    hint.stringValue=@"其余声音  →  Mac 扬声器";
    [bars send:{.58f,.38f} heard:{.32f,.43f}];[ch[0].vu show:.54f];
    [self photo:@"classic.png"];[self menuPhoto:@"menuClassic.png"];
    assert([trackName isEqual:theme.title]&&[playerTitle.title isEqual:theme.title]);
    assert([statusCaption isEqual:trackName]&&[menuScreen->primary isEqual:trackName]);
    assert([playerState.stringValue containsString:@"网易云"]&&[menuPlayerState.stringValue isEqual:@"播放中"]);
    for(NSView *v in menuPane.subviews)if(!v.hidden){
        assert(NSContainsRect(menuPane.bounds,v.frame));
        for(NSView *u in menuPane.subviews)if(u!=v&&!u.hidden)assert(!NSIntersectsRect(u.frame,v.frame));
    }
    assert(NSMidX(menuTape[Toggle].frame)==NSMidX(menuPlayerTitle.frame));
    assert(NSMidX(menuTape[Previous].frame)==NSMidX(menuTape[Love].frame));
    assert(NSMidX(menuTape[Next].frame)==NSMidX(menuTape[Reject].frame));
    auto checkMirrors=[&](){
        for(int i=0;i<keyCount;i++){
            assert(barTape[i].image&&NSContainsRect(barHost.bounds,barTape[i].frame));
            for(int j=i+1;j<keyCount;j++)assert(!NSIntersectsRect(barTape[i].frame,barTape[j].frame));
            for(NSButton *b in @[menuTape[i],barTape[i]]){
                assert(b.tag==i&&b.target==self&&b.action==@selector(transport:));
                assert(b.enabled==tape[i].enabled);
                assert([b.toolTip isEqual:tape[i].toolTip]);
                assert([b.accessibilityLabel isEqual:tape[i].accessibilityLabel]);
            }
        }
    };
    checkMirrors();
    assert(!barTape[Reject].enabled&&!menuTape[Reject].enabled);
    Snapshot paused=cloud;paused.state=0;[self displayPlayer:paused];checkMirrors();
    assert([playerTitle.title isEqual:theme.title]&&[menuPlayerState.stringValue isEqual:@"已暂停"]);
    assert([barTape[Toggle].accessibilityLabel containsString:@"播放"]);
    [self displayPlayer:cloud];
    Snapshot heart=cloud;observe(heart,command(@"取消喜欢"),true,false);
    [self displayPlayer:heart];assert(!tape[Love].enabled&&tape[Love]->liked&&!tape[Reject].enabled);
    assert(tape[Previous].enabled&&tape[Next].enabled);
    [self photo:@"saved.png"];checkMirrors();
    assert(!barTape[Love].enabled&&!menuTape[Love].enabled&&menuTape[Love]->liked);
    Song::Value longTitle{@"航线与月光 👩‍🚀 夜色里的海岸公路 · Midnight Over The Coast",@"b",1};
    [self receiveSong:longTitle];
    assert([statusCaption hasSuffix:@"…"]&&[playerTitle.toolTip containsString:longTitle.title]);
    assert(!tape[Love]->liked&&!menuTape[Love]->liked&&!barTape[Love].enabled);
    assert([statusCaption sizeWithAttributes:@{NSFontAttributeName:[NSFont menuBarFontOfSize:0]}].width<=126);
    assert([menuScreen->primary isEqual:longTitle.title]);[self photo:@"long-title.png"];
    [self receiveSong:Song::Value{}];assert(!trackName&&!statusCaption.length&&[playerTitle.title isEqual:@"网易云音乐"]);
    [self receiveSong:theme];
    Snapshot untrusted;
    [self displayPlayer:untrusted];assert(!allowPlayer.hidden&&!tape[Love].enabled&&!tape[Toggle].enabled);
    for(auto &key:tape)assert(!key.enabled);
    assert(!menuAllow.hidden&&[playerTitle.title isEqual:theme.title]);checkMirrors();
    [self photo:@"permission.png"];
    transportSource=Apple;playerRoutes.candidates=Apple;
    streamedSong=Song::Value{};
    Snapshot apple=cloud;apple.reject=true;apple.negative=0;apple.title=@"Studio Theme";
    [self displayPlayer:apple];assert(tape[Reject].enabled&&tape[Love].enabled);
    assert([playerTitle.title isEqual:apple.title]&&[menuScreen->primary isEqual:apple.title]);checkMirrors();
    for(int i=0;i<keyCount;i++)for(NSButton *b in @[tape[i],menuTape[i],barTape[i]]){
        capturedKey=-1;[b performClick:nil];assert(capturedKey==i);
    }
    fprintf(stderr,"PASS 15 button bindings / title changes and fallbacks / heart reset / menu geometry.\n");
    [self photo:@"apple-controls.png"];
    transportSource=None;playerRoutes.candidates=Cloud|Apple;
    [self displayPlayer:untrusted];assert(!tape[Reject].enabled&&!tape[Toggle].enabled&&!tape[Love].enabled);
    assert(!trackName&&!statusCaption.length);
    [self photo:@"choose.png"];
    transportSource=Cloud;playerRoutes.candidates=Cloud;[self receiveSong:theme];[self displayPlayer:cloud];
    auto original=link;auto originVol=remote->current;
    NSMenu *m=[self skinChoices];assert([m itemWithTitle:@"经典双色"].state==NSControlStateValueOn);
    [self changeSkin:[m itemWithTitle:@"琥珀橘"]];assert(isAmber());
    assert([[self skinChoices] itemWithTitle:@"琥珀橘"].state==NSControlStateValueOn);
    [self photo:@"amber.png"];[self menuPhoto:@"menuAmber.png"];
    [self changeSkin:[m itemWithTitle:@"经典双色"]];assert(!isAmber());
    [self photo:@"roundtrip.png"];
    assert(link==original&&link->ready&&link->playing&&music->active&&remote->current==originVol);
    assert([skinKey(skinFrom(@"amber")) isEqual:@"amber"]&&skinFrom(nil)==DeckSkin::Classic);
    [self changeSkin:[m itemWithTitle:@"琥珀橘"]];
    fprintf(stderr,"PASS skin switch, same live sender and readings, saved selection mapping.\n");
    assert(!all->routed&&[paging.stringValue isEqual:@"1/1"]&&!ch[2].spare.hidden);
    for(NSView *view in body.subviews)if([view isKindOfClass:NSButton.class]){
        NSString *name=((NSButton*)view).title;
        assert(![name isEqual:@"−"]&&![name isEqual:@"＋"]&&![name isEqual:@"＋ 通道"]);
    }
    auto localEvent=[&](CGFloat x,NSEventType type){
        NSPoint point=[all convertPoint:NSMakePoint(x,20) toView:nil];
        return [NSEvent mouseEventWithType:type location:point modifierFlags:0 timestamp:101 windowNumber:win.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1.];
    };
    auto clickSide=[&](CGFloat x){
        [all mouseDown:localEvent(x,NSEventTypeLeftMouseDown)];
        [all mouseUp:localEvent(x,NSEventTypeLeftMouseUp)];
    };
    auto press=[&](NSView *v,CGFloat x,NSEventType type){
        NSPoint pt=[v convertPoint:NSMakePoint(x,16) toView:nil];
        NSEvent *event=[NSEvent mouseEventWithType:type location:pt modifierFlags:0 timestamp:102 windowNumber:win.windowNumber context:nil eventNumber:2 clickCount:1 pressure:1.];
        if(type==NSEventTypeLeftMouseDown)[v mouseDown:event];
        if(type==NSEventTypeLeftMouseDragged)[v mouseDragged:event];
        if(type==NSEventTypeLeftMouseUp)[v mouseUp:event];
    };
    auto keypress=[&](NSView *v,CGFloat x){
        press(v,x,NSEventTypeLeftMouseDown);press(v,x,NSEventTypeLeftMouseUp);
    };
    auto buf=out[0].fader;
    press(buf,17,NSEventTypeLeftMouseDown);assert(delay==380);
    press(buf,91,NSEventTypeLeftMouseDragged);assert(delay==380);
    press(buf,91,NSEventTypeLeftMouseUp);assert(delay==520);
    keypress(buf,18);assert(delay==305);
    [self photo:@"lightning.png"];
    [self displayPlayer:heart];[self photo:@"saved-amber.png"];[self displayPlayer:cloud];
    press(buf,54,NSEventTypeLeftMouseDown);
    press(buf,-7,NSEventTypeLeftMouseUp);assert(delay==305);
    keypress(buf,54);assert(delay==380);
    auto arrow=[&](unsigned short code,unichar symbol){
        NSString *keyText=[NSString stringWithCharacters:&symbol length:1];
        auto key=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:NSEventModifierFlagFunction timestamp:104 windowNumber:win.windowNumber context:nil characters:keyText charactersIgnoringModifiers:keyText isARepeat:NO keyCode:code];
        [buf keyDown:key];
    };
    arrow(123,NSLeftArrowFunctionKey);assert(delay==305);
    arrow(123,NSLeftArrowFunctionKey);assert(delay==305);
    arrow(124,NSRightArrowFunctionKey);assert(delay==380);
    arrow(126,NSUpArrowFunctionKey);assert(delay==520);
    arrow(126,NSUpArrowFunctionKey);assert(delay==520);
    arrow(125,NSDownArrowFunctionKey);assert(delay==380);
    assert([[buf accessibilityLabel] containsString:@"380"]);
    assert([[out[0].lcd accessibilityValue] isEqual:@"380 ms"]);
    assert([[out[1].lcd accessibilityValue] isEqual:@"34%"]);
    keypress(ch[0].rocker,70);assert(music->active);
    keypress(ch[0].rocker,15);assert(!music->active);
    keypress(ch[0].rocker,15);assert(!music->active);
    keypress(ch[0].rocker,70);assert(music->active);
    cloud.state=0;[self displayPlayer:cloud];
    assert(!tape[Toggle]->playing&&[tape[Toggle].title isEqual:@"播放"]);
    [self photo:@"paused.png"];
    fprintf(stderr,"PASS 3-way buffer press / drag / cancel / arrows / limits, readouts, channel detent idempotence, play-pause.\n");
    clickSide(78);assert(!full&&music->active);
    clickSide(182);assert(full&&all->routed&&!music->active&&later.enabled);
    link->wanted=@[@"*"];link->source=@"*";[self drawState];[self photo:@"switch-on.png"];
    clickSide(182);assert(full&&all->routed);
    [all mouseDown:localEvent(152,NSEventTypeLeftMouseDown)];
    [all mouseDragged:localEvent(110,NSEventTypeLeftMouseDragged)];assert(full);
    [all mouseUp:localEvent(110,NSEventTypeLeftMouseUp)];assert(!full&&!all->routed);
    [all mouseDown:localEvent(110,NSEventTypeLeftMouseDown)];
    [all mouseDragged:localEvent(154,NSEventTypeLeftMouseDragged)];assert(!full);
    [all mouseUp:localEvent(154,NSEventTypeLeftMouseUp)];assert(full&&all->routed);
    clickSide(78);assert(!full&&!all->routed);
    link=nil;
    [self ensure:@"com.apple.Safari"];[self drawState];assert(page==0&&later.enabled);
    [self turn:later];assert(page==1&&[paging.stringValue isEqual:@"2/2"]&&!ch[0].spare.hidden&&ch[1].spare.hidden&&ch[2].spare.hidden);
    [self photo:@"empty-page.png"];
    [self ensure:@"com.apple.Music"];[self drawState];[self photo:@"more.png"];
    assert(page==1&&ch[0].spare.hidden&&!ch[1].spare.hidden&&ch[2].spare.hidden);
    fprintf(stderr,"PASS panel button removal, whole-audio left/right click, drag both directions, fourth-channel page.\n");
    page=0;remote->input=@"standby";music->active=NO;[self drawState];[self photo:@"standby.png"];
    [self updateSpeaker];
    TestWheelEvent *event=[TestWheelEvent new];event->delta=-200;
    [out[0].fader scrollWheel:(NSEvent*)event];assert(out[0].lcd->level==305&&delay==305);
    event->delta=1;
    [out[0].fader scrollWheel:(NSEvent*)event];assert(delay==380);
    [out[0].fader scrollWheel:(NSEvent*)event];assert(delay==520);
    event->delta=-1;[out[0].fader scrollWheel:(NSEvent*)event];assert(delay==380);
    [ch[0].knob scrollWheel:(NSEvent*)event];assert(music->trim==99);
    [out[1].fader scrollWheel:(NSEvent*)event];assert(remote->desired==-1);
    remote->input=@"wifi";remote->busy=YES;[self updateSpeaker];
    [out[1].fader scrollWheel:(NSEvent*)event];assert(remote->desired==33&&out[1].lcd->level==33);
    event->momentum=YES;[out[1].fader scrollWheel:(NSEvent*)event];assert(remote->desired==33);
    event->delta=1;event->momentum=NO;[menuValue scrollWheel:(NSEvent*)event];assert(remote->desired==34);
    [self bump:menuLess];assert(remote->desired==33);
    [self bump:menuMore];assert(remote->desired==34);
    [out[1].fader accessibilityPerformDecrement];assert(remote->desired==33);
    [out[1].fader accessibilityPerformIncrement];assert(remote->desired==34);
    [remote accept:@{@"src":@"wifi",@"volume":@28,@"max":@100,@"muted":@NO,@"issue":@""} target:-1];
    assert(remote->desired==-1&&out[1].lcd->level==28);
    menu=[NSMenu new];menu.autoenablesItems=NO;[self menuNeedsUpdate:menu];[self menuNeedsUpdate:menu];
    assert([menu itemWithTitle:@"打开同步监看"]!=nil);
    assert([menu itemWithTitle:@"在菜单栏直接显示五键"].state==NSControlStateValueOn);
    [self toggleBarKeys:nil];assert(!keysInBar);
    [self toggleBarKeys:nil];assert(keysInBar);
    assert([menu itemWithTitle:@"皮肤"].submenu.numberOfItems==2);
    assert([menu itemWithTitle:@"仅网易云音乐"]!=nil);
    assert([menu itemAtIndex:0].view==menuPane);
    fprintf(stderr,"PASS slider/trim/menu scroll, disabled standby, momentum, AX steps, external change, monitor menu.\n");
    fprintf(stderr,"Panel %.0fx%.0f, %lu strips, no audio, no network.\n",NSWidth(body.bounds),NSHeight(body.bounds),(unsigned long)strips.count);
}
