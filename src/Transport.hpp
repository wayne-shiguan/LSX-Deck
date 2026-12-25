#pragma once
#include "AppleMusic.hpp"
namespace Transport {
static NSRunningApplication *player(unsigned source){
    NSString *bid=bundle(source);if(!bid.length)return nil;
    for(NSRunningApplication *p in [NSRunningApplication runningApplicationsWithBundleIdentifier:bid])
        if(!p.terminated&&p.activationPolicy==NSApplicationActivationPolicyRegular)return p;
    return nil;
}
static bool sending(unsigned source,NSArray<NSDictionary*> *outputs){
    for(NSDictionary *row in outputs)
        if([row[@"on"] boolValue]&&(Audio::childOf(row[@"main"],bundle(source))||Audio::childOf(row[@"bundle"],bundle(source))))return true;
    return false;
}
static id attribute(id target,CFStringRef key){
    if(!target||CFGetTypeID((__bridge CFTypeRef)target)!=AXUIElementGetTypeID())return nil;
    CFTypeRef value=nullptr;
    if(AXUIElementCopyAttributeValue((__bridge AXUIElementRef)target,key,&value)!=kAXErrorSuccess)return nil;
    return CFBridgingRelease(value);
}
static NSArray *children(id item){
    id result=attribute(item,kAXChildrenAttribute);
    return [result isKindOfClass:NSArray.class]?result:@[];
}
static id findMenu(id app){
    for(id v in children(attribute(app,kAXMenuBarAttribute))){
        NSString *name=attribute(v,kAXTitleAttribute);
        if(name&&[@[@"控制",@"Controls",@"Control",@"Playback"] containsObject:name])
            for(id menu in children(v))if([attribute(menu,kAXRoleAttribute) isEqual:@"AXMenu"])return menu;
    }
    return nil;
}
static bool requestAccess(NSRunningApplication *target,unsigned source){
    if(!target||target.terminated||![target.bundleIdentifier isEqual:bundle(source)])return false;
    if(source==Apple)return MusicClient(target).permitted(true);
    if(source!=Cloud)return false;
    NSDictionary *opts=@{(__bridge NSString*)kAXTrustedCheckOptionPrompt:@YES};
    return AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)opts);
}
struct NativeMenu {
    id items[keyCount]{};
    Entry entries[keyCount]{};
    bool duplicate[keyCount]{};
    Snapshot info;
    static bool marked(id item){
        id mark=attribute(item,kAXMenuItemMarkCharAttribute);
        return [mark isKindOfClass:NSString.class]&&[mark length]>0;
    }
    bool load(NSRunningApplication *target){
        if(!target||target.terminated||![target.bundleIdentifier isEqual:bundle(Cloud)]||!AXIsProcessTrusted())return false;
        info.access=true;
        id app=CFBridgingRelease(AXUIElementCreateApplication(target.processIdentifier));
        AXUIElementSetMessagingTimeout((__bridge AXUIElementRef)app,.45);
        id menu=findMenu(app);if(!menu)return false;
        for(id item in children(menu)){
            Entry kind=command(attribute(item,kAXTitleAttribute));
            int i=slot(kind);if(i<0)continue;
            if(![attribute(item,kAXRoleAttribute) isEqual:@"AXMenuItem"])continue;
            if(items[i]){duplicate[i]=true;continue;}
            items[i]=item;entries[i]=kind;
        }
        for(int i=0;i<keyCount;i++)if(items[i]&&!duplicate[i]){
            observe(info,entries[i],[attribute(items[i],kAXEnabledAttribute) boolValue],marked(items[i]));
        }
        if(info.state!=1)info.reject=false; // only advance a playing source
        return true;
    }
    bool press(int i)const{
        if(i<0||i>=keyCount||!items[i]||duplicate[i])return false;
        // The current mark and command must still agree with the shown heart.
        // A repeat with stale state must never reverse an accepted click.
        id item=items[i];
        if(command(attribute(item,kAXTitleAttribute))!=entries[i]||![attribute(item,kAXEnabledAttribute) boolValue])return false;
        if(i==Reject&&marked(item))return false;
        if(i==Love){
            if(entries[i]!=Entry::Like&&entries[i]!=Entry::Liked)return false;
            int current=entries[i]==Entry::Liked||marked(item)?1:0;
            if(current!=info.liked)return false;
        }
        if(i==Reject&&entries[i]!=Entry::Negative&&entries[i]!=Entry::NegativeAndSkip)return false;
        auto ref=(__bridge AXUIElementRef)item;
        AXUIElementSetMessagingTimeout(ref,.7);
        return AXUIElementPerformAction(ref,kAXPressAction)==kAXErrorSuccess;
    }
};
static NSString *perform(NSRunningApplication *target,unsigned source,Snapshot &s,Action action,
                         const Snapshot &displayed,const Guard &guard){
    if(!target||target.terminated||![target.bundleIdentifier isEqual:bundle(source)])return changed;
    if(source==Apple)return MusicClient(target).perform(s,action,displayed,guard);
    if(source!=Cloud)return unsupported;
    NativeMenu menu;bool loaded=menu.load(target);s=menu.info;
    if(!loaded)return s.access?@"网易云暂未提供控制菜单":@"请在辅助功能中允许 LSX Deck";
    if(action==Inspect)return nil;
    if(!guard()||target.terminated)return changed;
    if(action==Love&&(!displayed.available(Love)||s.liked!=displayed.liked))return ratingChanged;
    if(!s.available(action))return unsupported;
    if(!menu.press(action))return unconfirmed;
    if(playbackKey(action)){
        if(action==Toggle&&s.state>=0)s.state=1-s.state;
        if(action!=Toggle){s.heart=s.reject=false;s.liked=s.negative=-1;}
        return nil;
    }
    if(action==Reject&&s.combined)return applyMenuFeedback(menu.info,s,guard,[](Action){return false;});
    for(int i=0;i<4;i++){
        [NSThread sleepForTimeInterval:i?.18:.12];
        if(!guard()||target.terminated)return changed;
        NativeMenu after;
        if(!after.load(target))continue;
        s=after.info;
        if(action==Love){
            if(s.liked==1-displayed.liked)return s.liked==1?favorite:unfavorite;
        }else if(s.negative==1){
            return applyMenuFeedback(menu.info,s,guard,[&](Action a){return after.press(a);});
        }
    }
    return action==Love?awaitingHeart:noReceipt;
}
} // namespace Transport
