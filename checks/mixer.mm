#include "../src/Face.hpp"
#include <cassert>
static Feed tone(NSString *key,float l,float r,float gain){
    auto f=std::make_shared<Audio::Capture>();
    f->bundle=key;f->q.prepare(44100);f->q.gain=gain;
    float left[256],right[256];std::fill_n(left,256,l);std::fill_n(right,256,r);
    for(int i=0;i<10;i++)f->q.put(left,right,256,1);
    return f;
}
static float value(uint16_t v){return (int16_t)ntohs(v)/32767.f;}
int main(){@autoreleasepool{
    Mixer m;auto b=std::make_shared<MixInputs>();
    uint16_t out[704];b->tracks={tone(@"a",.8f,0,.5f),tone(@"b",0,-.3f,1)};
    m.master=.5f;auto lr=m.packet(b,out);
    assert(fabs(lr.l-.2f)<1.e-5&&fabs(lr.r-.15f)<1.e-5);
    assert(fabs(value(out[702])-.2f)<.0001&&fabs(value(out[703])+.15f)<.0001);
    assert(b->find(@"a")&&!b->find(@"z"));
    b->tracks={tone(@"a",.9f,-.4f,1),tone(@"b",.9f,-.4f,1)};
    m.master=1;lr=m.packet(b,out);
    assert(lr.l<=1&&lr.l>.99&&fabs(lr.r-.444)<.002);
    for(int i=0;i<352;i++){assert(value(out[2*i])>=0&&value(out[2*i+1])<=0);}
    m.master=0;b->tracks={tone(@"a",1,-1,1)};
    m.packet(b,out);assert(out[702]==0&&out[703]==0);
    b->tracks.clear();lr=m.packet(b,out);assert(!lr.l&&!lr.r);
    puts("PASS stereo mix, 2 independent trims, master, overload protection, silence");
    // Preserve ordered audio when the host wakes late, then explicitly
    // discard all pre-reconnect data so old sound cannot escape on resume.
    auto stream=tone(@"catchup",.25f,.25f,1);
    Pair frames[352];auto &q=stream->q;
    assert(q.pull(frames,352));double cursor=q.cursor;
    float values[352];std::fill_n(values,352,.25f);
    for(int i=0;i<14;i++)q.put(values,values,352,1);
    for(int i=0;i<14;i++){
        assert(q.pull(frames,352,(13-i)*8));
        assert(std::abs(frames[351].l-.25)<.0001);
    }
    assert(!q.holes&&!q.trims&&fabs(q.cursor-cursor-14*352)<1.);
    for(int i=0;i<240;i++)q.put(values,values,352,1);
    assert(q.overruns>0);q.discardBuffered();
    assert(!q.pull(frames,352)&&frames[351].l==0&&q.overruns==0);
    std::fill_n(values,352,-.35f);
    for(int i=0;i<4;i++)q.put(values,values,352,1);
    assert(q.pull(frames,352)&&std::abs(frames[351].l+.35)<.0001);
    puts("PASS 14 buffered blocks caught up without trimming, pre-reconnect frames discarded");
    Bridge bridge;
    bridge.push({.5,.3},100);bridge.push({.2,.8},110);bridge.push({.42,.4},449);
    assert(bridge.read(339,448).r<.31f);auto r=bridge.read(339,449);
    assert(fabs(r.l-.5)<.0001&&fabs(r.r-.8)<.0001);
    assert(fabs(bridge.read(0,450).r-.4)<.0001);assert(bridge.read(339,700).l==0);
    Bridge wrap;wrap.push({.9,1.},0xffffffff-99);assert(wrap.read(340,240).r==1.f);
    for(int i=0;i<500;i++)wrap.push({0,0},241+i*8);
    assert(wrap.read(340,4240).l==0);
    puts("PASS delayed stereo bridge, 32-bit wrap, overwrite");
    Wheel wheel;
    assert(wheel.step(100,0,1,false,false,false,true)==1);
    assert(wheel.step(-10,0,2,false,false,false,true)==-1);
    assert(wheel.step(1,0,3,false,true,false,true)==-1);
    assert(wheel.step(-60,0,4,true,false,true,true)==0);
    assert(wheel.step(1,4,5,true,false,false,false)==0);
    assert(wheel.step(8,1,6,true,false,false,true)==0);
    assert(wheel.step(6,1,6.02,true,false,false,true)==1);
    assert(wheel.step(80,1,6.03,true,false,false,true)==0);
    assert(wheel.step(-14,1,6.1,true,false,false,true)==-1);
    assert(wheel.step(8,1,7,true,false,false,false)==1);
    puts("PASS mouse single detent, direction, precise touchpad, inertia, horizontal, reversal, rate limit");
}}
