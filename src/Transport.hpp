#pragma once
#import <ApplicationServices/ApplicationServices.h>

// The mixer never posts a system media key. Only the active, local NetEase
// instance and its Control menu are eligible. Audio forwarding is independent.
namespace Transport {
static NSRunningApplication *player(){
    for(NSRunningApplication *p in [NSRunningApplication runningApplicationsWithBundleIdentifier:cloudID])
        if(!p.terminated&&p.activationPolicy==NSApplicationActivationPolicyRegular)return p;
    return nil;
}
static bool playing(NSArray<NSDictionary*> *outputs){
    for(NSDictionary *row in outputs)
        if([row[@"on"] boolValue]&&(Audio::childOf(row[@"main"],cloudID)||Audio::childOf(row[@"bundle"],cloudID)))return true;
    return false;
}
static bool match(NSInteger tag,NSString *s){
    if(![s isKindOfClass:NSString.class])return false;
    if(tag==0)return [@[@"播放",@"暂停",@"播放/暂停",@"播放／暂停",@"Play",@"Pause",@"Play/Pause"] containsObject:s];
    if(tag<0)return [@[@"上一个",@"上一首",@"Previous",@"Previous Track"] containsObject:s];
    return [@[@"下一个",@"下一首",@"Next",@"Next Track"] containsObject:s];
}
static id attribute(id target,CFStringRef key){
    if(!target||CFGetTypeID((__bridge CFTypeRef)target)!=AXUIElementGetTypeID())return nil;
    CFTypeRef result=nullptr;
    if(AXUIElementCopyAttributeValue((__bridge AXUIElementRef)target,key,&result)!=kAXErrorSuccess)return nil;
    return CFBridgingRelease(result);
}
static NSArray *children(id item){
    id a=attribute(item,kAXChildrenAttribute);
    return [a isKindOfClass:NSArray.class]?a:@[];
}
static id findMenu(id application){
    id bar=attribute(application,kAXMenuBarAttribute);
    for(id menu in children(bar)){
        NSString *name=attribute(menu,kAXTitleAttribute);
        if(name&&[@[@"控制",@"Controls",@"Control",@"Playback"] containsObject:name]){
            for(id child in children(menu))if([attribute(child,kAXRoleAttribute) isEqual:@"AXMenu"])return child;
        }
    }
    return nil;
}
static bool permitted(BOOL ask){
    if(!ask)return AXIsProcessTrusted();
    NSDictionary *opts=@{(__bridge NSString*)kAXTrustedCheckOptionPrompt:@YES};
    return AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)opts);
}
struct Snapshot {
    int state=-1;     // -1 unknown, 0 paused, 1 playing
    int known=0, enabled=0;
};
static int stateForTitle(NSString *s){
    if([s isEqual:@"播放"]||[s isEqual:@"Play"])return 0;
    if([s isEqual:@"暂停"]||[s isEqual:@"Pause"])return 1;
    return -1;
}
static int indexOf(NSString *s){
    for(int i=0;i<3;i++)if(match(i-1,s))return i;
    return -1;
}
// Read the three available commands in one pass. An empty audio stream can
// stay open for seconds after Pause, so prefer the player's own Play/Pause
// menu item. No window, queue, track, account or other application is read.
// Only an explicit mouse/keyboard action supplies a command to execute.
static NSString *inspect(NSRunningApplication *target,Snapshot &snapshot,NSInteger requested=-1){
    if(!target||target.terminated||![target.bundleIdentifier isEqual:cloudID])return @"请先打开网易云音乐";
    if(!permitted(NO))return @"请在辅助功能中允许 LSX Deck";
    id application=CFBridgingRelease(AXUIElementCreateApplication(target.processIdentifier));
    AXUIElementSetMessagingTimeout((__bridge AXUIElementRef)application,.45);
    id menu=findMenu(application);
    if(!menu)return @"未找到网易云的「控制」菜单";
    id selected=nil;
    for(id command in children(menu)){
        NSString *title=attribute(command,kAXTitleAttribute);
        int i=indexOf(title);if(i<0)continue;
        if(![attribute(command,kAXRoleAttribute) isEqual:@"AXMenuItem"])continue;
        if(i==requested&&selected)return @"网易云中有重名指令，未发送";
        if(i==1)snapshot.state=stateForTitle(title);
        NSNumber *enabled=attribute(command,kAXEnabledAttribute);
        if(enabled){
            snapshot.known|=1<<i;
            if(enabled.boolValue)snapshot.enabled|=1<<i;
        }
        if(i==requested)selected=command;
    }
    if(requested==-1)return nil;
    if(!selected||requested<0||requested>2)return @"网易云当前没有这个播放指令";
    if(!(snapshot.enabled&(1<<requested)))return @"网易云暂时不能执行这个操作";
    if(target.terminated)return @"网易云音乐已退出";
    AXUIElementSetMessagingTimeout((__bridge AXUIElementRef)selected,.65);
    // At most one AXPress per physical click. Never repeat on ambiguous timeout.
    auto outcome=AXUIElementPerformAction((__bridge AXUIElementRef)selected,kAXPressAction);
    if(outcome==kAXErrorSuccess){
        if(requested==1&&snapshot.state>=0)snapshot.state=1-snapshot.state;
        return nil;
    }
    if(outcome==kAXErrorAPIDisabled)return @"请在辅助功能中允许 LSX Deck";
    return @"网易云没有确认指令，请检查播放状态";
}
}
