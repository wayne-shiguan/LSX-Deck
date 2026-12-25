#pragma once
#include "PlayerPolicy.hpp"
#import <ApplicationServices/ApplicationServices.h>

// The local Music application's published scripting dictionary gives access
// to its current track. Never operate on a UI selection or launch Music.
namespace Transport {
using Desc=NSAppleEventDescriptor;
struct MusicClient {
    NSRunningApplication *app;
    Desc *target;
    explicit MusicClient(NSRunningApplication *app):app(app),target(nil){
        if(app&&!app.terminated&&[app.bundleIdentifier isEqual:bundle(Apple)])
            target=[Desc descriptorWithProcessIdentifier:app.processIdentifier];
    }
    bool permitted(bool prompt)const{
        if(!target||app.terminated)return false;
        Desc *address=[Desc descriptorWithBundleIdentifier:bundle(Apple)];
        return AEDeterminePermissionToAutomateTarget(address.aeDesc,typeWildCard,typeWildCard,prompt)==noErr;
    }
    static Desc *property(OSType key,Desc *owner=nil){
        Desc *rec=[Desc recordDescriptor];
        [rec setDescriptor:[Desc descriptorWithTypeCode:typeProperty] forKeyword:keyAEDesiredClass];
        [rec setDescriptor:[Desc descriptorWithEnumCode:formPropertyID] forKeyword:keyAEKeyForm];
        [rec setDescriptor:[Desc descriptorWithTypeCode:key] forKeyword:keyAEKeyData];
        [rec setDescriptor:owner?:[Desc nullDescriptor] forKeyword:keyAEContainer];
        return [rec coerceToDescriptorType:typeObjectSpecifier];
    }
    Desc *request(OSType family,OSType verb,Desc *object=nil,Desc *value=nil)const{
        if(!target||app.terminated)return nil;
        Desc *e=[Desc appleEventWithEventClass:family eventID:verb targetDescriptor:target returnID:kAutoGenerateReturnID transactionID:kAnyTransactionID];
        if(object)[e setParamDescriptor:object forKeyword:keyDirectObject];
        if(value)[e setParamDescriptor:value forKeyword:keyAEData];
        NSError *issue=nil;
        Desc *reply=[e sendEventWithOptions:NSAppleEventSendWaitForReply|NSAppleEventSendNeverInteract|NSAppleEventSendDontRecord timeout:.8 error:&issue];
        if(issue||[reply paramDescriptorForKeyword:keyErrorNumber].int32Value)return nil;
        return reply;
    }
    Desc *get(OSType code,Desc *item=nil)const{
        Desc *propertyRef=property(code,item);if(!propertyRef)return nil;
        return [request(kAECoreSuite,kAEGetData,propertyRef) paramDescriptorForKeyword:keyDirectObject];
    }
    bool button(OSType verb)const{
        return (verb=='PlPs'||verb=='Next'||verb=='Prev')&&request('hook',verb)!=nil;
    }
    bool flag(Desc *track,Action action,bool value)const{
        if(!track||track.descriptorType!=typeObjectSpecifier||(action!=Love&&action!=Reject))return false;
        Desc *ref=property(action==Love?'pLov':'pHat',track);
        return ref&&request(kAECoreSuite,kAESetData,ref,[Desc descriptorWithBoolean:value])!=nil;
    }
    int boolean(OSType code,Desc *track)const{
        Desc *v=get(code,track);
        if(!v||(v.descriptorType!=typeBoolean&&v.descriptorType!=typeTrue&&v.descriptorType!=typeFalse))return -1;
        return v.booleanValue?1:0;
    }
    Desc *current()const{
        Desc *track=get('pTrk');
        return track.descriptorType==typeObjectSpecifier?track:nil;
    }
    NSData *identity(Desc *track)const{
        if(!track)return nil;
        Desc *persistent=get('pPIS',track);
        NSString *identifier=persistent.stringValue;
        if(identifier.length&&[identifier rangeOfCharacterFromSet:[[NSCharacterSet characterSetWithCharactersInString:@"0 "] invertedSet]].location!=NSNotFound)
            return [identifier dataUsingEncoding:NSUTF8StringEncoding];
        Desc *local=get('pDID',track);
        return local.int32Value>0?local.data:nil;
    }
    Snapshot read(Desc *track)const{
        Snapshot s;s.access=true;
        Desc *state=get('pPlS');
        if(!state)return s;
        s.state=state.enumCodeValue=='kPSP'?1:0;
        s.toggle=true;
        s.previous=s.next=track!=nil;
        if(track)s.title=get('pnam',track).stringValue;
        s.identity=identity(track);
        if(!s.identity.length)return s;
        s.liked=boolean('pLov',track);
        s.negative=boolean('pHat',track);
        s.heart=s.liked>=0;
        s.reject=s.negative==0;
        return s;
    }
    NSString *perform(Snapshot &out,Action action,const Snapshot &displayed,const Guard &guard)const{
        if(!permitted(false))return @"请允许控制「音乐」";
        Desc *song=current();
        out=read(song);
        if(action==Inspect)return nil;
        if(playbackKey(action)){
            if(!out.available(action)||!guard())return changed;
            if(!button(action==Toggle?'PlPs':action==Previous?'Prev':'Next'))return unconfirmed;
            if(action==Toggle)out.state=out.state==1?0:1;
            else {out.heart=out.reject=false;out.liked=out.negative=-1;out.identity=nil;}
            return nil;
        }
        auto original=out;
        return rateMusic(action,displayed,original,guard,[&]{
            // Music may update its rating asynchronously. Only retry reads.
            for(int n=0;n<3;n++){
                [NSThread sleepForTimeInterval:n?.16:.10];
                out=read(current());
                if(!sameTrack(original,out)||(action==Love?out.liked==1-original.liked:out.negative==1))break;
            }
            return out;
        },[&](Action a){
            if(![identity(current()) isEqual:original.identity]||!guard())return false;
            if(a==Love&&boolean('pLov',song)!=original.liked)return false;
            return flag(song,a,a==Reject||original.liked==0);
        },[&]{
            if(![identity(current()) isEqual:original.identity]||!guard())return false;
            return button('Next');
        });
    }
};
} // namespace Transport
