// Compiled inside Deck. UI state lives on the main thread. Permission prompts
// only come from the dedicated opt-in button. Keep slow IPC out of audio I/O.
-(Transport::Routes)routedPlayers{
    using namespace Transport;
    Routes found;
    if(!link||!link->ready||!link->playing||link->closing||quitting)return found;
    if(remote->good&&remote->input.length&&![remote->input isEqual:@"wifi"])return found;
    auto outputs=Audio::processes();
    for(unsigned source:{Cloud,Apple}){
        NSString *bid=bundle(source);Strip *strip=[self find:bid];
        bool local=(strip&&strip->active&&![strip air])||[link->excluded containsObject:bid];
        bool sent=strip&&strip->active&&[strip air]&&[link->wanted containsObject:bid];
        bool audible=full?systemStrip->trim>0:strip&&strip->trim>0;
        if(!includes(true,full,sent,local,player(source)!=nil,audible))continue;
        found.candidates|=source;
        if(sending(source,outputs))found.active|=source;
    }
    return found;
}
-(void)displayPlayer:(const Transport::Snapshot&)snapshot{
    using namespace Transport;
    transportInfo=snapshot;
    bool several=playerRoutes.candidates==(Cloud|Apple);
    bool live=transportSource!=None;
    NSString *name=live?label(transportSource):(several?@"选择播放器":@"播放控制");
    NSString *title=several?[name stringByAppendingString:@"  ▾"]:name;
    if(![playerTitle.title isEqual:title])playerTitle.title=title;
    playerTitle.toolTip=several?@"多路同时播放时，点此选择要控制的应用":@"自动跟随实际送到音箱的音乐播放器";
    playerTitle.accessibilityLabel=title;
    allowPlayer.hidden=!live||snapshot.access||tapeBusy;
    allowPlayer.toolTip=transportSource==Apple?@"仅请求自动化控制本机「音乐」App":@"允许 LSX Deck 读取和操作网易云的「控制」菜单";
    playerState.hidden=!allowPlayer.hidden;
    BOOL playing=snapshot.state==1;
    NSString *status=tapeBusy?@"处理中…":!live?(several?@"多路音源":@"等待音源"):
        snapshot.state<0?@"等待曲目":playing?@"播放中":@"已暂停";
    if(![playerState.stringValue isEqual:status])playerState.stringValue=status;
    NSString *reason=!live?(several?@"请点左侧播放器名称选择一路":@"请先将网易云音乐或 Apple Music 送到音箱"):
        !snapshot.access?@"可点「允许控制」，不影响音频分流":nil;
    for(int i=0;i<keyCount;i++){
        Action a=(Action)i;
        BOOL can=live&&!tapeBusy&&snapshot.available(a);
        NSString *tip=reason;
        if(!tip){
            if(a==Reject)tip=can?@"减少推荐并切到下一首，不删除文件或移出歌单":
                snapshot.liked==1?@"已收藏的歌不会被标记为不喜欢":@"当前歌曲或播放模式未提供可确认的不喜欢操作";
            if(a==Previous)tip=@"上一首，不改变收藏或推荐";
            if(a==Next)tip=@"下一首，不改变收藏或推荐";
            if(a==Toggle)tip=playing?@"暂停当前播放器":@"播放当前播放器";
            if(a==Love)tip=snapshot.liked==1?@"已经收藏，不会取消":can?@"只收藏当前歌曲，不切歌":@"无法确认这首歌的收藏状态";
        }
        [tape[i] player:name active:playing liked:snapshot.liked==1 enabled:can hint:tip];
    }
}
-(void)feedback:(NSString*)s{
    tapeMessage=s;tapeMessageUntil=NSDate.timeIntervalSinceReferenceDate+5;
    [self indicators];
}
-(void)pickPlayer:(NSMenuItem*)entry{
    if(tapeBusy)return;
    selectedSource=[entry.representedObject unsignedIntValue];recentSource=0;
    ++playerGeneration;[self nowPlaying];
}
-(void)choosePlayer:(NSButton*)sender{
    using namespace Transport;
    if(tapeBusy)return;
    auto availableNow=[self routedPlayers];
    if(availableNow.candidates!=(Cloud|Apple)){
        [self feedback:@"自动跟随音箱正在播放的应用"];return;
    }
    NSMenu *list=[NSMenu new];list.autoenablesItems=NO;
    for(unsigned key:{None,Cloud,Apple}){
        auto *row=[self add:list title:key==None?@"自动选择":label(key) icon:nil action:@selector(pickPlayer:) value:@(key)];
        row.state=selectedSource==key?NSControlStateValueOn:NSControlStateValueOff;
    }
    [self pop:list from:sender];
}
-(BOOL)stillTarget:(unsigned)source app:(NSRunningApplication*)app session:(LSXLink*)session{
    if(!source||quitting||!app||app.terminated||app.processIdentifier!=sourcePID||session!=link||transportSource!=source)return NO;
    auto now=[self routedPlayers];
    return now.choose(selectedSource,recentSource)==source;
}
-(void)authorizePlayer:(id)sender{
#ifndef MIXER_PROOF
    using namespace Transport;
    if(tapeBusy||!transportSource)return;
    auto source=transportSource;
    NSRunningApplication *app=player(source);
    if(![self stillTarget:source app:app session:link]){[self nowPlaying];return;}
    tapeBusy=YES;++playerGeneration;[self displayPlayer:transportInfo];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        bool accepted=requestAccess(app,source);
        dispatch_async(dispatch_get_main_queue(),^{
            self->tapeBusy=NO;
            if(self->quitting)return;
            if(!accepted)[self feedback:source==Cloud?@"请在辅助功能中允许 LSX Deck":@"请在自动化中允许控制「音乐」"];
            [self nowPlaying];
        });
    });
#endif
}
-(void)nowPlaying{
#ifndef MIXER_PROOF
    using namespace Transport;
    if(quitting)return;
    Routes next=[self routedPlayers];
    bool sessionChanged=representedLink!=link;
    if(sessionChanged||next.candidates!=playerRoutes.candidates)selectedSource=recentSource=None;
    if(next.active==Cloud||next.active==Apple){
        recentSource=next.active;
        if(selectedSource!=recentSource)selectedSource=None;
    }
    playerRoutes=next;
    unsigned source=next.choose(selectedSource,recentSource);
    NSRunningApplication *app=player(source);
    if(!app)source=None;
    if(sessionChanged||source!=transportSource||sourcePID!=app.processIdentifier){
        ++playerGeneration;representedLink=link;transportSource=source;sourcePID=app.processIdentifier;
        tapeMessage=nil;
        Snapshot pending;pending.access=source!=None;
        [self displayPlayer:pending];
    }
    if(!source){[self displayPlayer:Snapshot{}];return;}
    if(tapeBusy||readingPlayer||!win.visible||win.miniaturized)return;
    readingPlayer=YES;
    NSUInteger gen=playerGeneration;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{
        @autoreleasepool{
            Snapshot info;
            perform(app,source,info,Inspect,Snapshot{},[]{return false;});
            if(info.state<0&&!info.access)info.state=(next.active&source)?1:0;
            dispatch_async(dispatch_get_main_queue(),^{
                self->readingPlayer=NO;
                if(self->quitting||self->tapeBusy||app.terminated)return;
                if(gen!=self->playerGeneration){[self nowPlaying];return;}
                if(info.access&&self->tapeMessage&&[self->tapeMessage containsString:@"允许"])self->tapeMessage=nil;
                [self displayPlayer:info];
            });
        }
    });
#endif
}
-(void)transport:(TapeKey*)key{
#ifndef MIXER_PROOF
    using namespace Transport;
    if(quitting||tapeBusy||!key.enabled||key.tag<0||key.tag>=keyCount)return;
    unsigned source=transportSource;
    NSRunningApplication *app=player(source);
    LSXLink *session=link;
    if(![self stillTarget:source app:app session:session]){[self nowPlaying];[self feedback:changed];return;}
    Action action=(Action)key.tag;
    Snapshot displayed=transportInfo;
    if(!displayed.available(action))return;
    if(!playbackKey(action)){
        const double now=NSProcessInfo.processInfo.systemUptime;
        if(now-lastRating<1.0)return;
        lastRating=now;
    }
    tapeBusy=YES;NSUInteger gen=++playerGeneration;
    [self feedback:nil];[self displayPlayer:displayed];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        @autoreleasepool{
            Guard guard=[=]()->bool{
                __block BOOL ok=NO;
                dispatch_sync(dispatch_get_main_queue(),^{
                    ok=gen==self->playerGeneration&&[self stillTarget:source app:app session:session];
                });
                return ok;
            };
            Snapshot info;
            NSString *message=perform(app,source,info,action,displayed,guard);
            dispatch_async(dispatch_get_main_queue(),^{
                self->tapeBusy=NO;
                if(self->quitting)return;
                if(gen==self->playerGeneration&&[self stillTarget:source app:app session:session]){
                    [self displayPlayer:info];
                    if(message)[self feedback:message];
                }
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,220*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                    if(!self->quitting)[self nowPlaying];
                });
            });
        }
    });
#endif
}
