// Compiled only by transport_sandbox.py. Interface stubs replace all IPC.
#import <Cocoa/Cocoa.h>
#import <ApplicationServices/ApplicationServices.h>
#include <cassert>
#include <vector>
#include <cstdio>
@interface LocalPlayerDouble:NSObject
@property(nonatomic,copy) NSString *bundleIdentifier;
@property(nonatomic,assign,getter=isTerminated) BOOL terminated;
@end
@implementation LocalPlayerDouble
@end
static bool permittedByDouble=true;
static id menuTree;
static bool menuEvent(int);
using Descriptor=NSAppleEventDescriptor;
static Descriptor *replyToEvent(OSType,OSType,Descriptor*,Descriptor*);
#include "Transport.hpp"
using namespace Transport;

static int trackID=123;
static bool loved=false,negative=false,playing=true,autoSkip=false,refuse=false;
static std::vector<OSType> logbook;
static Descriptor *replyToEvent(OSType family,OSType verb,Descriptor *obj,Descriptor *value){
    auto *reply=[Descriptor appleEventWithEventClass:kCoreEventClass eventID:kAEOpenApplication
        targetDescriptor:[Descriptor nullDescriptor] returnID:kAutoGenerateReturnID transactionID:kAnyTransactionID];
    assert(reply);
    if(family=='hook'){
        assert(!obj&&!value);
        assert(verb=='Next'||verb=='Prev'||verb=='PlPs');
        logbook.push_back(verb);
        if(verb=='PlPs')playing=!playing;
        else trackID+=verb=='Next'?1:-1;
        return reply;
    }
    assert(obj&&obj.descriptorType==typeObjectSpecifier&&family==kAECoreSuite);
    auto rec=[obj coerceToDescriptorType:typeAERecord];
    auto code=[rec descriptorForKeyword:keyAEKeyData].typeCodeValue;
    assert([rec descriptorForKeyword:keyAEDesiredClass].typeCodeValue==typeProperty);
    assert([rec descriptorForKeyword:keyAEKeyForm].enumCodeValue==formPropertyID);
    auto owner=[rec descriptorForKeyword:keyAEContainer];
    if(verb==kAESetData){
        assert(owner.descriptorType==typeObjectSpecifier);
        assert(code=='pLov'||(code=='pHat'&&value.booleanValue));
        logbook.push_back(code);
        if(refuse)return nil;
        if(code=='pLov')loved=value.booleanValue;
        if(code=='pHat'){negative=true;if(autoSkip)trackID++;}
        return reply;
    }
    assert(verb==kAEGetData&&value==nil);
    Descriptor *answer=nil;
    if(code=='pTrk')answer=MusicClient::property('pTrk');
    else if(code=='pnam')answer=[Descriptor descriptorWithString:@"Studio Theme"];
    else if(code=='pPlS')answer=[Descriptor descriptorWithEnumCode:playing?'kPSP':'kPSp'];
    else if(code=='pPIS')answer=[Descriptor descriptorWithString:[NSString stringWithFormat:@"%016X",trackID]];
    else if(code=='pDID')answer=[Descriptor descriptorWithInt32:trackID];
    else if(code=='pLov')answer=[Descriptor descriptorWithBoolean:loved];
    else if(code=='pHat')answer=[Descriptor descriptorWithBoolean:negative];
    assert(answer);
    [reply setParamDescriptor:answer forKeyword:keyDirectObject];
    return reply;
}

static NSString *negativeItem=nil;
static bool duplicateItem=false;
static void menu(){
    auto *items=[NSMutableArray new];
    auto *labels=[NSMutableArray arrayWithArray:@[playing?@"暂停":@"播放",@"上一个",@"下一个",
          loved?@"取消喜欢歌曲":@"喜欢歌曲",@"从资料库删除",@"从歌单移除"]];
    if(negativeItem)[labels addObject:negative?@"撤销减少推荐":negativeItem];
    if(duplicateItem)[labels addObject:@"喜欢这首歌"];
    for(NSString *t in labels)
        [items addObject:@{@"AXTitle":t,@"AXRole":@"AXMenuItem",@"AXEnabled":@YES}];
    menuTree=@{@"AXMenuBar":@{@"AXChildren":@[@{@"AXTitle":@"控制",@"AXChildren":@[@{@"AXRole":@"AXMenu",@"AXChildren":items}]}]}};
}
static bool menuEvent(int action){
    logbook.push_back(action);
    if(refuse)return false;
    switch(action){
        case Toggle:playing=!playing;break;
        case Next:trackID++;break;
        case Previous:trackID--;break;
        case Love:loved=!loved;break;
        case Reject:negative=true;if(autoSkip)trackID++;break;
        default:abort();
    }
    menu();return true;
}
int main(){@autoreleasepool{
    for(unsigned kind:{Cloud,Apple}){
        LocalPlayerDouble *p=[LocalPlayerDouble new];p.bundleIdentifier=bundle(kind);
        auto target=(NSRunningApplication*)p;
        auto inspect=[&](){
            Snapshot s;perform(target,kind,s,Inspect,Snapshot{},[]{return true;});
            return s;
        };
        auto click=[&](Action a,Snapshot s,bool same=true){
            Snapshot result;
            perform(target,kind,result,a,s,[same](){return same;});
        };
        auto reset=[](){
            trackID=123;playing=true;loved=negative=autoSkip=refuse=duplicateItem=false;
            negativeItem=@"减少推荐";permittedByDouble=true;logbook.clear();menu();
        };
        reset();
        if(kind==Apple)assert([inspect().title isEqual:@"Studio Theme"]);
        for(Action a:{Previous,Toggle,Next,Love,Reject})assert(inspect().available(a));
        click(Previous,inspect());assert(trackID==122&&logbook.size()==1);
        click(Next,inspect());assert(trackID==123&&logbook.size()==2);
        click(Toggle,inspect());assert(!playing&&!inspect().available(Reject)&&inspect().available(Next));
        click(Toggle,inspect());assert(playing&&logbook.size()==4&&!loved&&!negative);
        reset();
        auto stale=inspect();click(Love,stale);click(Love,stale);click(Reject,stale);
        assert(trackID==123&&loved&&!negative&&logbook.size()==1&&inspect().available(Love));
        auto filled=inspect();click(Love,filled);click(Love,filled);
        assert(!loved&&logbook.size()==2&&playing&&trackID==123&&!negative);
        click(Toggle,inspect());click(Love,inspect());assert(loved&&!playing);
        click(Love,inspect());assert(!loved&&!playing&&trackID==123&&!negative);
        reset();
        click(Reject,inspect());assert(!loved&&negative&&trackID==124&&logbook.size()==2);
        reset();
        autoSkip=true;negativeItem=@"不喜欢并跳过";menu();click(Reject,inspect());
        assert(negative&&trackID==124&&logbook.size()==1);
        reset();
        click(Reject,inspect(),false);assert(logbook.empty());
        refuse=true;click(Reject,inspect());assert(!negative&&trackID==123&&logbook.size()==1);
        reset();
        permittedByDouble=false;click(Next,inspect());click(Love,inspect());assert(logbook.empty());
        reset();
        if(kind==Cloud){
            duplicateItem=true;negativeItem=nil;menu();
            assert(!inspect().available(Love)&&!inspect().available(Reject));
            duplicateItem=false;menu();
            assert(!inspect().available(Reject)&&inspect().available(Love)&&inspect().available(Next));
        }else{
            auto before=inspect();trackID++;click(Reject,before);click(Love,before);assert(logbook.empty());
        }
        printf("PASS %s five control paths, exact menu or event descriptors, one skip, reversible heart while playing and paused, blocked and stale actions\n",
            kind==Cloud?"NetEase double":"Music double");
    }
}}
