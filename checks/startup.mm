// Hardware-free tests for permission waits. No audio taps or speakers are opened.
#include "../src/Bus.hpp"
#include <cassert>
#include <cstdio>
static std::atomic<int> calls{0};
static NSString *simulateOpen(const Feed &f,NSString *key){
    assert(!NSThread.isMainThread);
    calls++;f->bundle=key;
    [NSThread sleepForTimeInterval:.045];
    return [key isEqual:@"denied"]?@"denied":nil;
}
#define LSX_STARTUP_TEST 1
#include "../src/Route.hpp"
static LSXLink *start(NSString *key){
    auto *link=[[LSXLink alloc] initWithSource:key skip:nil delay:380 gain:1.f];
    [link event:@{@"event":@"ready"}];
    assert(link->opening&&!link->ready);
    return link;
}
int main(){@autoreleasepool{
    auto *a=start(@"a"), *b=start(@"b"), *c=start(@"cancel"), *d=start(@"denied");
    [a event:@{@"event":@"ready"}]; // duplicate must be ignored
    [a configure:@[@"a"] skip:@[] levels:@{@"a":@.3f} force:NO];
    [b configure:@[@"new"] skip:@[@"local"] levels:@{@"new":@.7f} force:NO];
    [c stop];
    NSDate *limit=[NSDate dateWithTimeIntervalSinceNow:3];
    while((a->opening||b->opening||c->opening||d->opening)&&limit.timeIntervalSinceNow>0)
        [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.005]];
    assert(a->ready&&!a->opening&&a->bank->tracks.size()==1&&a->feed->q.gain.load()==.3f);
    assert(b->ready&&b->bank->find(@"new")&&!b->bank->find(@"b"));
    assert([b->openedExclusions isEqual:@[@"local"]]&&b->feed->q.gain.load()==.7f);
    assert(!c->ready&&!c->opening&&c->closing&&!c->bank);
    assert(!d->ready&&!d->opening&&d->closing&&[d->error isEqual:@"denied"]);
    assert(calls==4||calls==5);
    [a stop];[b stop];
    assert(!a->bank&&!b->bank);
    puts("PASS asynchronous start, duplicate ready, trim change, target switch, cancellation, denial");
}}
