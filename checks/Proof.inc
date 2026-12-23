// Compiled solely in the offscreen layout test. No network, audio or saved settings.
-(void)photo:(NSString*)name{
    [body layoutSubtreeIfNeeded];[body displayIfNeeded];
    NSBitmapImageRep *pixels=[body bitmapImageRepForCachingDisplayInRect:body.bounds];
    [body cacheDisplayInRect:body.bounds toBitmapImageRep:pixels];
    NSData *png=[pixels representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    if(![png writeToFile:[@"build/" stringByAppendingString:name] atomically:YES])abort();
}
-(void)prove{
    [self startRemote];remote->good=YES;remote->current=34;remote->maximum=100;remote->message=nil;
    remote->lastSeen=NSDate.timeIntervalSinceReferenceDate;remote->input=@"wifi";
    strips=[NSMutableArray new];[self ensure:cloudID];[self ensure:resolveID];volume=1;delay=305;
    available=@{@"test":@"显示器"};fallback=@"Mac 扬声器";
    [self buildWindow];[self drawState];[self photo:@"idle.png"];
    [self sendVolume:84];Strip *music=[self find:cloudID];music->active=YES;
    Strip *edit=[self find:resolveID];edit->trim=68;edit->dest=@"test";edit->to=@"显示器";
    link=[[LSXLink alloc] initWithSource:cloudID skip:nil delay:delay gain:volume];
    link->ready=YES;link->playing=YES;
    [self drawState];[screen line:@"网易云  →  LSX II" info:@"AirPlay 2  ·  ALAC  44.1 kHz" tint:kIce];
    hint.stringValue=@"其余声音  →  Mac 扬声器";
    [bars send:{.58f,.38f} heard:{.32f,.43f}];[ch[0].vu show:.54f];
    [self photo:@"panel.png"];
    link=nil;
    [self ensure:@"com.apple.Safari"];[self ensure:@"com.apple.Music"];[self drawState];[self photo:@"more.png"];
    page=0;remote->input=@"standby";music->active=NO;[self drawState];[self photo:@"standby.png"];
    [self buildPane];[self updateSpeaker];
    TestWheelEvent *event=[TestWheelEvent new];event->delta=-200;
    [out[0].fader scrollWheel:(NSEvent*)event];assert(out[0].lcd->level==83);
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
    assert([menu itemWithTitle:@"仅网易云音乐"]!=nil);
    assert([menu itemAtIndex:1].view==menuPane);
    fprintf(stderr,"PASS slider/trim/menu scroll, disabled standby, momentum, AX steps, external change, monitor menu.\n");
    fprintf(stderr,"Panel %.0fx%.0f, %lu strips, no audio, no network.\n",NSWidth(body.bounds),NSHeight(body.bounds),(unsigned long)strips.count);
}
