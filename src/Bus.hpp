#pragma once
#include "Capture.hpp"
#include <chrono>
using Feed=std::shared_ptr<Audio::Capture>;
struct MixInputs{
    std::vector<Feed> tracks;
    Feed find(NSString *bundle){
        for(const auto &f:tracks)if([f->bundle isEqualToString:bundle])return f;
        return {};
    }
};
using Bank=std::shared_ptr<MixInputs>;
struct StereoReadout{
    float l=0,r=0;
    void include(StereoReadout v){l=std::max(l,v.l);r=std::max(r,v.r);}
};
static uint32_t deckTime(){
    using namespace std::chrono;
    return (uint32_t)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
// An eight-millisecond packet has two peak values. Only those two numbers and a timestamp
// remain in this ring for the meter bridge. It is never a buffer of microphone data.
struct Bridge {
    std::array<std::atomic<uint64_t>,192> packets;
    std::atomic<uint64_t> pos{0};
    Bridge(){for(auto &p:packets)p.store(0);}
    void push(StereoReadout peak,uint32_t at=deckTime()){
        auto i=pos.load(std::memory_order_relaxed);
        uint64_t sample=((uint64_t)at<<32)|((uint64_t)std::lround(peak.l*65535)<<16)|(uint64_t)std::lround(peak.r*65535);
        packets[i%packets.size()].store(sample,std::memory_order_release);pos.store(i+1,std::memory_order_release);
    }
    StereoReadout read(uint32_t delay,uint32_t at=deckTime(),uint32_t span=48){
        StereoReadout peak;
        auto n=pos.load(std::memory_order_acquire);
        for(size_t j=0;j<std::min<uint64_t>(n,packets.size());j++){
            auto word=packets[(n-1-j)%packets.size()].load(std::memory_order_acquire);
            int32_t age=(int32_t)(at-(uint32_t)(word>>32));
            if(age>(int)(delay+span))break;
            if(age<(int)delay)continue;
            peak.include({float((word>>16)&65535)/65535.f,float(word&65535)/65535.f});
        }
        return peak;
    }
};
struct Mixer {
    std::atomic<float> master{1.f};
    float previous=0.f,ceiling=1.f;
    // The sole consumer is the AirPlay pull thread. Mixing uses a common stereo
    // limiter on peaks only. One quiet app never causes another one's level to double.
    StereoReadout packet(const Bank &active,uint16_t *dst,bool fadeOut=false,int debtMs=0){
        Pair mix[352]{},track[352];
        for(auto &feed:active->tracks){
            if(!feed->q.pull(track,352,debtMs))continue;
            for(int i=0;i<352;i++){
                mix[i].l+=track[i].l;mix[i].r+=track[i].r;
            }
        }
        float next=fadeOut?0.f:std::clamp(master.load(),0.f,1.f);
        StereoReadout pk;
        for(int i=0;i<352;i++){
            float gain=previous+(next-previous)*float(i+1)/352;
            float l=mix[i].l*gain,r=mix[i].r*gain;
            float maximum=std::max(fabsf(l),fabsf(r));
            ceiling=std::min(ceiling+(1.f-ceiling)*.00025f,maximum>1.f?.9995f/maximum:1.f);
            l=std::clamp(l*ceiling,-1.f,1.f);r=std::clamp(r*ceiling,-1.f,1.f);
            pk.include({fabsf(l),fabsf(r)});
            dst[2*i]=htons((uint16_t)(int16_t)lrintf(l*32767));
            dst[2*i+1]=htons((uint16_t)(int16_t)lrintf(r*32767));
        }
        previous=next;return pk;
    }
};
