// Compiled solely in the offscreen layout test. No network, audio or saved settings.
-(void)photo:(NSString*)name{
    [body layoutSubtreeIfNeeded];[body displayIfNeeded];
    NSBitmapImageRep *pixels=[body bitmapImageRepForCachingDisplayInRect:body.bounds];
    [body cacheDisplayInRect:body.bounds toBitmapImageRep:pixels];
    NSData *png=[pixels representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    if(![png writeToFile:[@"build/" stringByAppendingString:name] atomically:YES])abort();
}
-(void)menuPhoto:(NSString*)name{
    if(!menuPane)[self buildPane];[self updateSpeaker];[self indicators];
    NSWindow *holder=[[NSWindow alloc]initWithContentRect:R(0,0,282,149) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    auto *v=holder.contentView;v.wantsLayer=YES;v.layer.backgroundColor=rgb(0xf2f2f2).CGColor;
    NSImageView *badge=[NSImageView imageViewWithImage:switchGlyph(YES,NO)];
    badge.frame=R(76,116,34,18);[v addSubview:badge];
    caption(v,@"网易云已连",R(110,114,86,21),13);
    menuPane.frameOrigin=NSMakePoint(10,7);[v addSubview:menuPane];
    [v layoutSubtreeIfNeeded];[v displayIfNeeded];
    auto *pixels=[v bitmapImageRepForCachingDisplayInRect:v.bounds];[v cacheDisplayInRect:v.bounds toBitmapImageRep:pixels];
    [[pixels representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[@"build/" stringByAppendingString:name] atomically:YES];
    [menuPane removeFromSuperview];
}
-(void)prove{
    [self startRemote];remote->good=YES;remote->current=34;remote->maximum=100;remote->message=nil;
    remote->lastSeen=NSDate.timeIntervalSinceReferenceDate;remote->input=@"wifi";
    strips=[NSMutableArray new];[self ensure:cloudID];[self ensure:resolveID];systemStrip=[[Strip alloc]initWithKey:@"*"];systemStrip->name=@"整机";delay=380;
    available=@{@"test":@"显示器"};fallback=@"Mac 扬声器";
    [self buildWindow];[self drawState];[self photo:@"idle.png"];
    Strip *music=[self find:cloudID];music->active=YES;
    assert([tape[0].title isEqual:@"上一首"]&&[tape[1].title isEqual:@"播放"]&&[tape[2].title isEqual:@"下一首"]);
    assert(Transport::match(-1,@"上一个")&&Transport::match(1,@"下一个")&&Transport::match(0,@"暂停")&&Transport::match(0,@"播放"));
    assert(!Transport::match(0,@"下一首")&&!Transport::match(-1,@"下一个")&&!Transport::match(1,@"播放")&&!Transport::match(1,nil));
    assert(!Transport::playing(@[@{@"on":@1,@"main":resolveID},@{@"on":@0,@"main":cloudID}]));
    assert(Transport::playing(@[@{@"on":@1,@"main":cloudID}]));
    assert(Transport::stateForTitle(@"播放")==0&&Transport::stateForTitle(@"暂停")==1);
    assert(Transport::stateForTitle(nil)==-1&&Transport::stateForTitle(@"其它")==-1);
    assert(Transport::indexOf(@"上一个")==0&&Transport::indexOf(@"暂停")==1&&Transport::indexOf(@"下一个")==2);
    assert(Transport::indexOf(@"喜欢歌曲")==-1&&Transport::indexOf(nil)==-1);
    [self reflectPlayer:YES active:YES];
    assert(tape[1]->playing&&[tape[1].title isEqual:@"暂停"]);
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
    press(buf,35,NSEventTypeLeftMouseDown);assert(delay==380);
    press(buf,195,NSEventTypeLeftMouseDragged);assert(delay==380);
    press(buf,195,NSEventTypeLeftMouseUp);assert(delay==520);
    keypress(buf,36);assert(delay==305);
    [self photo:@"lightning.png"];
    press(buf,101,NSEventTypeLeftMouseDown);
    press(buf,-7,NSEventTypeLeftMouseUp);assert(delay==305);
    keypress(buf,110);assert(delay==380);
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
    [self reflectPlayer:YES active:NO];
    assert(!tape[1]->playing&&[tape[1].title isEqual:@"播放"]);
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
    assert([menu itemWithTitle:@"皮肤"].submenu.numberOfItems==2);
    assert([menu itemWithTitle:@"仅网易云音乐"]!=nil);
    assert([menu itemAtIndex:0].view==menuPane);
    fprintf(stderr,"PASS slider/trim/menu scroll, disabled standby, momentum, AX steps, external change, monitor menu.\n");
    fprintf(stderr,"Panel %.0fx%.0f, %lu strips, no audio, no network.\n",NSWidth(body.bounds),NSHeight(body.bounds),(unsigned long)strips.count);
}
