// Exercise the production NSTask, pipes, pull loop and dispatch timers. The
// child is this test executable, not an AirPlay driver. No system taps.
#include "../src/Bus.hpp"
#include <cassert>
#include <cstdio>
#define LSX_STARTUP_TEST 1
#define LSX_PIPE_TEST 1
#define MIXER_PROOF 1
static NSString *simulateOpen(const Feed &f,NSString *key){
    f->bundle=key;f->q.prepare(48000);return nil;
}
#include "../src/Route.hpp"

static int pretend(int argc,char **argv){
    setbuf(stdout,nullptr);
    assert(argc==7||argc==10);
    bool resuming=argc==10;
    assert(!strcmp(argv[6],"--steps"));
    assert(!resuming||!strcmp(argv[7],"--resume"));
    if(resuming)assert(!strcmp(argv[8],"--woke-at")&&!strcmp(argv[9],"34"));
    int lead=atoi(argv[5]);
    assert(lead==(resuming?375:380));
    puts("{\"event\":\"connected\",\"woke_at\":34}");
    puts("{\"event\":\"ready\"}");
    for(int n=0;n<1800;n++){
        printf("?%d\n",lead);
        uint16_t wire[705];
        if(fread(wire,sizeof(wire),1,stdin)!=1)return 0;
        lead=ntohs(wire[0]);
        assert(BufferPresets::allowed(lead));
        if(!resuming&&lead==375)return 23; // Unexpected EOF with no message.
        if(resuming&&n==0)for(int i=1;i<=704;++i)assert(wire[i]==0);
        usleep(7000);
    }
    return 24;
}
template <class T> static void pump(T predicate){
    auto until=[NSDate dateWithTimeIntervalSinceNow:7.];
    while(!predicate()&&until.timeIntervalSinceNow>0)
        [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.005]];
    assert(predicate());
}
int main(int argc,char **argv){@autoreleasepool{
    if(argc>1)return pretend(argc,argv);
    signal(SIGPIPE,SIG_IGN);
    auto s=[[LSXLink alloc]initWithSource:@"fixture" skip:nil delay:380 gain:1];
    __block int finished=0;
    s->completed=^{finished++;};
    assert([s launch]);
    pump([&]{return s->ready&&s->pulls>=5;});
    auto bank=s->bank;
    auto f=s->feed;
    pid_t original=s->child.processIdentifier;
    s->targetMs=375;
    pump([&]{return s->recovering&&!s->child;});
    assert(!finished&&s->ready&&!s->error&&bank==s->bank);
    // Queue simulated old input during the outage. The replacement child
    // must start silent, with the same input and the new latency retained.
    float frame[2000];std::fill_n(frame,2000,.4f);
    for(int i=0;i<4;i++)f->q.put(frame,frame,2000,1);
    assert(f->q.front==0&&f->q.rear==8000);
    uint64_t previous=s->pulls;
    pump([&]{return !s->recovering&&s->playing&&s->pulls>=previous+5;});
    assert(s->child.processIdentifier!=original&&s->actualMs==375&&s->bank==bank&&s->feed==f);
    assert(f->q.front==8000&&s->signalled==0&&s->retries.attempts==1);
    for(int i=0;i<12;++i)f->q.put(frame,frame,512,1);
    pump([&]{return s->signalled>=2;});
    [s stop];pump([&]{return s->ended;});
    assert(finished==1&&!s->child&&!s->bank&&!s->activity&&!s->error);
    puts("PASS real child EOF -> new PID, preserved tap and trim, discarded stale queue, resumed signal, single clean stop");
}}
