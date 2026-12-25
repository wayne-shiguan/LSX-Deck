#pragma once
#import <Cocoa/Cocoa.h>
#include <functional>
namespace Transport {
enum Source:unsigned {None=0, Cloud=1, Apple=2};
enum Action:int {Inspect=-1, Previous=0, Toggle=1, Next=2, Love=3, Reject=4};
static constexpr int keyCount=Reject+1;
static bool playbackKey(Action a){return a==Previous||a==Toggle||a==Next;}
static NSString *bundle(unsigned source){
    return source==Cloud?@"com.netease.163music":source==Apple?@"com.apple.Music":nil;
}
static NSString *label(unsigned source){
    return source==Cloud?@"网易云音乐":source==Apple?@"Apple Music":@"播放控制";
}
struct Routes {
    unsigned candidates=0, active=0;
    unsigned choose(unsigned pinned=0,unsigned recent=0) const {
        if(candidates==None)return None;
        auto live=active&candidates;
        if(live==Cloud||live==Apple)return live;
        if(candidates==Cloud||candidates==Apple)return candidates;
        if((pinned==Apple||pinned==Cloud)&&(candidates&pinned))return pinned;
        if(!live&&(recent==Apple||recent==Cloud)&&(candidates&recent))return recent;
        return None;
    }
};
static bool includes(bool ready,bool all,bool sent,bool local,bool running,bool audible){
    return ready&&running&&!local&&(all||sent)&&audible;
}
struct Snapshot {
    int state=-1;         // 0 paused, 1 playing, -1 not known
    int liked=-1, negative=-1;
    bool access=false, toggle=false, heart=false, reject=false, previous=false, next=false, combined=false;
    NSData *identity=nil; // opaque Music object ID, memory only
    NSString *title=nil;  // for display only, never used to target a command
    bool available(Action a)const{
        if(!access)return false;
        switch(a){
        case Previous:return previous;
        case Toggle:return toggle;
        case Next:return next;
        case Love:return heart&&(liked==0||liked==1);
        case Reject:return state==1&&liked==0&&reject&&(combined||next);
        case Inspect:return true;
        }
        return false;
    }
};
enum class Entry {Other,Play,Pause,Toggle,Like,Liked,SavedLabel,Previous,Next,Negative,NegativeAndSkip,AlreadyNegative};
static Entry command(NSString *s){
    if(![s isKindOfClass:NSString.class]||!s.length)return Entry::Other;
    if([@[@"播放",@"Play"] containsObject:s])return Entry::Play;
    if([@[@"暂停",@"Pause"] containsObject:s])return Entry::Pause;
    if([@[@"播放/暂停",@"播放／暂停",@"Play/Pause"] containsObject:s])return Entry::Toggle;
    if([@[@"喜欢歌曲",@"喜欢这首歌",@"喜欢当前歌曲",@"Like Song",@"Like This Song"] containsObject:s])return Entry::Like;
    if([@[@"取消喜欢",@"取消喜欢歌曲",@"取消喜欢这首歌",@"取消喜欢当前歌曲",@"取消喜欢此歌曲",@"Unlike Song",@"Unlike This Song"] containsObject:s])return Entry::Liked;
    if([s isEqual:@"已喜欢"])return Entry::SavedLabel;
    if([@[@"上一个",@"上一首",@"Previous",@"Previous Track"] containsObject:s])return Entry::Previous;
    if([@[@"下一个",@"下一首",@"Next",@"Next Track"] containsObject:s])return Entry::Next;
    // Never interpret delete, remove, unfavorite or plain "unlike" as negative feedback.
    if([@[@"不感兴趣并下一首",@"不喜欢并下一首",@"不感兴趣并跳过",@"不喜欢并跳过",@"不再播放并跳过",@"Dislike and Skip"] containsObject:s])return Entry::NegativeAndSkip;
    if([@[@"不感兴趣",@"不喜欢这首歌",@"不喜欢此歌曲",@"不喜欢",@"减少推荐",@"减少推荐这首歌",@"不再推荐这首歌",@"Suggest Less",@"Dislike Song"] containsObject:s])return Entry::Negative;
    if([@[@"取消不喜欢",@"撤销减少推荐",@"取消不感兴趣",@"Undo Suggest Less"] containsObject:s])return Entry::AlreadyNegative;
    return Entry::Other;
}
static int slot(Entry kind){
    switch(kind){
        case Entry::Play:case Entry::Pause:case Entry::Toggle:return Toggle;
        case Entry::Like:case Entry::Liked:case Entry::SavedLabel:return Love;
        case Entry::Negative:case Entry::NegativeAndSkip:case Entry::AlreadyNegative:return Reject;
        case Entry::Previous:return Previous;
        case Entry::Next:return Next;
        default:return -1;
    }
}
static void observe(Snapshot &s,Entry e,bool enabled,bool marked){
    switch(e){
        case Entry::Play:case Entry::Pause:case Entry::Toggle:
            s.state=e==Entry::Play?0:e==Entry::Pause?1:-1;s.toggle=enabled;break;
        case Entry::Like:case Entry::Liked:
            s.liked=(e==Entry::Liked||marked)?1:0;s.heart=enabled;break;
        case Entry::SavedLabel:s.liked=1;s.heart=false;break;
        case Entry::Negative:case Entry::NegativeAndSkip:case Entry::AlreadyNegative:
            s.negative=(e==Entry::AlreadyNegative||marked)?1:0;
            s.reject=enabled&&s.negative==0;s.combined=e==Entry::NegativeAndSkip;break;
        case Entry::Previous:s.previous=enabled;break;
        case Entry::Next:s.next=enabled;break;
        default:break;
    }
}
static bool sameTrack(const Snapshot &a,const Snapshot &b){
    return a.identity.length&&b.identity.length&&[a.identity isEqualToData:b.identity];
}
using Guard=std::function<bool()>;
static NSString *const changed=@"播放来源有变，请重新确认";
static NSString *const unconfirmed=@"播放器未确认，未重复操作";
static NSString *const unsupported=@"该曲目不支持此操作";
static NSString *const favorite=@"已收藏，继续当前曲目";
static NSString *const unfavorite=@"已取消收藏，继续当前曲目";
static NSString *const ratingChanged=@"收藏状态已变，请再确认";
static NSString *const awaitingHeart=@"已发送，等待播放器确认";
static NSString *const skipped=@"已减少推荐并切歌";
static NSString *const noSkip=@"已减少推荐，未重复切歌";
static NSString *const noReceipt=@"已发送反馈，未确认，未切歌";
// NetEase exposes menu items, not a track ID. Never send an extra Next for
// a combined command, a failed readback or a newly paused source.
template <typename Press>
static NSString *applyMenuFeedback(const Snapshot &before,const Snapshot &after,
                                     const Guard &guard,Press press){
    if(before.combined)return @"已发送不喜欢和跳过";
    if(after.negative!=1)return noReceipt;
    if(!after.access||!after.next||after.liked!=0||after.state!=1||!guard())return noSkip;
    return press(Next)?skipped:@"反馈已保存，切歌未确认";
}
// The second phase only runs after native acknowledgement. A missing or
// changed identity must never cause two Next events or apply to another app.
template <typename Reader,typename Setter,typename Advance>
static NSString *rateMusic(Action a,const Snapshot &displayed,const Snapshot &before,
                           const Guard &guard,Reader read,Setter set,Advance advance){
    if(!sameTrack(displayed,before)||!guard())return changed;
    if(a==Love&&(!displayed.available(Love)||displayed.liked!=before.liked))return ratingChanged;
    if((a!=Love&&a!=Reject)||!before.available(a))return unsupported;
    if(!set(a))return unconfirmed;
    auto after=read();
    if(!sameTrack(before,after))return @"曲目已更换，未继续操作";
    if(a==Love)return after.liked==1-before.liked?(after.liked==1?favorite:unfavorite):awaitingHeart;
    if(after.negative!=1)return noReceipt;
    if(!guard()||after.state!=1||!after.next||after.liked!=0)return noSkip;
    return advance()?skipped:@"已减少推荐，切歌未确认";
}
} // namespace Transport
