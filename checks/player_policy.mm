// Entirely synthetic command dictionaries. No app launches, AX calls or media.
#include "../src/SongTitle.hpp"
#include <cassert>
#include <cstdio>
using namespace Transport;
static Snapshot state(char track){
    Snapshot s;s.identity=[NSData dataWithBytes:&track length:1];
    s.access=true;s.toggle=true;s.reject=true;s.next=s.previous=true;s.heart=true;
    s.liked=0;s.negative=0;s.state=1;return s;
}
static void scenario(Action action,Snapshot painted,Snapshot initial,Snapshot after,
                     int stopAt,bool writeOK,bool skipOK,int writes,int skips,NSString *expected){
    int n=0,ratings=0,next=0;
    auto result=rateMusic(action,painted,initial,[&]{return ++n!=stopAt;},[&]{return after;},
        [&](Action a){assert(a==action);ratings++;return writeOK;},[&]{next++;return skipOK;});
    assert([result isEqual:expected]&&ratings==writes&&next==skips);
}
int main(){@autoreleasepool{
    auto payload=[](id t,id owner,id pid=(@77)){
        return @{@"bundleIdentifier":owner,@"title":t,@"processIdentifier":pid,@"playing":@YES,
                 @"contentItemIdentifier":@123};
    };
    auto packet=[](id v,BOOL diff=NO){
        return [NSJSONSerialization dataWithJSONObject:@{@"type":@"data",@"payload":v,@"diff":@(diff)}
                                               options:0 error:nil];
    };
    auto data=packet(payload(@" \t 远方\n    👨‍👩‍👧‍👦\u202e 👋🏾  ",bundle(Cloud)));
    auto first=Song::parse(data,Cloud,77);
    assert([first.title isEqual:@"远方 👨‍👩‍👧‍👦 👋🏾"]&&[first.identifier isEqual:@"123"]&&first.active==1);
    assert(first.matches(Song::parse(data,Cloud,77)));
    assert(!first.matches(Song::parse(packet(payload(@"Other",bundle(Cloud))),Cloud,77)));
    assert(!Song::parse(data,Apple,77).title&&!Song::parse(data,Cloud,76).title);
    assert(!Song::parse(data,None,77).title&&!Song::parse(data,Cloud,0).title);
    assert(!Song::parse(packet(payload(@"Browser",@"com.example.browser")),Cloud,77).title);
    assert(!Song::parse(packet(payload(@"Ignored",bundle(Cloud)),YES),Cloud,77).title);
    assert(!Song::parse(packet(payload(@"No PID",bundle(Cloud),@"77")),Cloud,77).title);
    assert(!Song::parse(packet(payload(NSNull.null,bundle(Cloud))),Cloud,77).title);
    assert(!Song::parse(packet(NSNull.null),Cloud,77).title);
    assert(!Song::parse([NSMutableData dataWithLength:131073],Cloud,77).title);
    assert(!Song::parse([@"broken" dataUsingEncoding:NSUTF8StringEncoding],Cloud,77).title);
    assert(!Song::clean(@" \u200b\n ")&&!Song::clean(@104));
    assert([Song::parse(packet(payload(@"Studio Theme",bundle(Apple))),Apple,77).title isEqual:@"Studio Theme"]);
    puts("PASS titles / exact bundle and PID / malformed, oversized and foreign events / emoji");
    assert(!includes(false,true,true,false,true,true));
    assert(!includes(true,true,true,true,true,true));
    assert(!includes(true,false,false,false,true,true));
    assert(!includes(true,false,true,false,true,false));
    assert(!includes(true,true,false,false,false,true));
    assert(includes(true,true,false,false,true,true));
    assert(includes(true,false,true,false,true,true));
    Routes r{Cloud|Apple,Cloud};
    assert(r.choose()==Cloud&&r.choose(Apple)==Cloud);
    r.active=Apple;assert(r.choose()==Apple);
    r.active=Cloud|Apple;assert(r.choose()==None&&r.choose(None,Apple)==None);
    assert(r.choose(Apple)==Apple&&r.choose(Cloud)==Cloud);
    r.active=None;assert(r.choose(None,Cloud)==Cloud&&r.choose()==None);
    r.candidates=Apple;assert(r.choose(Cloud)==Apple);
    r.candidates=None;assert(r.choose(Apple,Cloud)==None);
    puts("PASS route selection / local exclusion / mixed playback / pause / stale selection");
    Snapshot s;s.access=true;
    assert(slot(command(@"暂停"))==Toggle&&slot(command(@"播放"))==Toggle);
    assert(slot(command(@"喜欢歌曲"))==Love&&slot(command(@"下一个"))==Next);
    assert(slot(command(@"上一个"))==Previous&&slot(command(@"Previous Track"))==Previous);
    for(auto a:{Previous,Next,Toggle})assert(playbackKey(a)&&state('a').available(a));
    for(auto a:{Reject,Love,Inspect})assert(!playbackKey(a));
    assert(keyCount==5&&Previous<Toggle&&Toggle<Next&&Next<Love&&Love<Reject);
    assert(slot(command(@"减少推荐"))==Reject&&slot(command(@"不喜欢"))==Reject);
    for(NSString *str in @[@"删除",@"从资料库删除",@"从歌单移除",@"移到废纸篓",@"取消收藏",@"取消红心",@"Remove",@"Delete",@"不像这首歌",@"上一层",@"Unlike"]){
        assert(command(str)==Entry::Other);
    }
    observe(s,command(@"暂停"),true,false);
    observe(s,command(@"上一个"),true,false);assert(s.available(Previous)&&!s.available(Next));
    observe(s,command(@"喜欢歌曲"),true,false);observe(s,command(@"下一个"),true,false);
    assert(s.available(Love)&&!s.available(Reject));
    observe(s,command(@"减少推荐"),true,false);assert(s.available(Reject));
    observe(s,command(@"取消喜欢"),true,false);assert(s.available(Love)&&!s.available(Reject)&&s.liked==1);
    observe(s,command(@"已喜欢"),true,false);assert(s.liked==1&&!s.available(Love));
    observe(s,command(@"取消喜欢歌曲"),false,false);assert(s.liked==1&&!s.available(Love));
    observe(s,command(@"喜欢歌曲"),true,true);assert(s.liked==1&&s.available(Love));
    observe(s,command(@"喜欢歌曲"),false,false);assert(!s.available(Love));
    observe(s,command(@"取消不感兴趣"),true,false);assert(!s.available(Reject));
    observe(s,command(@"不感兴趣并跳过"),true,false);s.next=false;assert(s.available(Reject)&&s.combined);
    assert([bundle(Apple) isEqual:@"com.apple.Music"]&&[label(Cloud) isEqual:@"网易云音乐"]);
    assert([label(Apple) isEqual:@"Apple Music"]&&[bundle(Cloud) isEqual:@"com.netease.163music"]);
    puts("PASS exact command matching / heart toggle / no deletion / unsupported feedback disabled");
    auto a=state('a'),b=state('b'),heart=a,dislike=a,blocked=a,missing=a;
    heart.liked=1;dislike.negative=1;blocked.reject=false;missing.identity=nil;
    scenario(Love,a,a,heart,0,true,true,1,0,favorite);
    scenario(Love,heart,heart,a,0,true,true,1,0,unfavorite);
    scenario(Love,heart,heart,heart,0,true,true,1,0,awaitingHeart);
    scenario(Love,a,heart,heart,0,true,true,0,0,ratingChanged);
    scenario(Love,heart,a,a,0,true,true,0,0,ratingChanged);
    scenario(Love,heart,b,b,0,true,true,0,0,changed);
    scenario(Reject,a,a,dislike,0,true,true,1,1,skipped);
    scenario(Reject,a,heart,dislike,0,true,true,0,0,unsupported);
    scenario(Reject,a,blocked,dislike,0,true,true,0,0,unsupported);
    scenario(Reject,a,a,b,0,true,true,1,0,@"曲目已更换，未继续操作");
    scenario(Reject,a,a,a,0,true,true,1,0,noReceipt);
    scenario(Reject,a,b,b,0,true,true,0,0,changed);
    scenario(Reject,missing,missing,a,0,true,true,0,0,changed);
    scenario(Reject,a,a,dislike,1,true,true,0,0,changed);
    scenario(Reject,a,a,dislike,2,true,true,1,0,noSkip);
    scenario(Reject,a,a,dislike,0,false,true,1,0,unconfirmed);
    scenario(Reject,a,a,dislike,0,true,false,1,1,@"已减少推荐，切歌未确认");
    auto paused=dislike;paused.state=0;
    scenario(Reject,a,a,paused,0,true,true,1,0,noSkip);
    assert(paused.available(Next)&&paused.available(Previous)&&!paused.available(Reject));
    int events=0;
    auto press=[&](Action what){assert(what==Next);events++;return true;};
    auto ok=[]{return true;};
    auto combined=a;combined.combined=true;
    assert([applyMenuFeedback(combined,dislike,ok,press) isEqual:@"已发送不喜欢和跳过"]);
    assert([applyMenuFeedback(a,dislike,[]{return false;},press) isEqual:noSkip]);
    assert([applyMenuFeedback(a,b,ok,press) isEqual:noReceipt]);
    assert([applyMenuFeedback(a,paused,ok,press) isEqual:noSkip]&&events==0);
    assert([applyMenuFeedback(a,dislike,ok,press) isEqual:skipped]&&events==1);
    puts("PASS 5 native feedback scenarios including combined dislike and skip");
    puts("PASS 18 write / confirmation / single skip / route change / timeout scenarios");
}}
