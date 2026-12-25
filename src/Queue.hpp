#pragma once
#include <atomic>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <vector>
#include <arpa/inet.h>

// One real-time producer, one consumer. No locks, allocation or IO on the HAL thread.
// Cache lines are separate, and release/acquire protects the actual sample slots.
struct Pair { float l,r; };
struct LiveQueue {
    static constexpr int CAP=65536, K=96, phases=1024, H=K/2;
    alignas(64) std::atomic<int64_t> front{0};
    alignas(64) std::atomic<int64_t> rear{0};
    alignas(64) std::array<Pair,CAP> data{};
    std::vector<float> kernel;
    std::atomic<unsigned> overruns{0}, holes{0}, trims{0}, inBlock{0}, backlog{0};
    std::atomic<int> meter{0};
    std::atomic<float> gain{.70f};
    double source=48000.,dest=44100.,cursor=0.,errorAvg=0.,prevGain=0;
    bool started=false;
    int target=0,burst=0;
    void prepare(double hz,double out=44100.){
        source=hz;dest=out;cursor=H;started=false;
        rear=0;front=0;inBlock=0;holes=0;trims=0;overruns=0;
        prevGain=0;errorAvg=0;
        kernel.resize(K*phases);
        double cutoff=std::min(1.,dest/source)*.944;
        for(int p=0;p<phases;p++){
            double sum=0;
            for(int k=0;k<K;k++){
                double x=(k-H+1)-double(p)/phases;
                double w=.42+.50*cos(M_PI*x/H)+.08*cos(2*M_PI*x/H);
                double f=fabs(x)<1.e-9?cutoff:sin(M_PI*cutoff*x)/(M_PI*x);
                sum+=(kernel[p*K+k]=w*f);
            }
            for(int k=0;k<K;k++)kernel[p*K+k]/=sum;
        }
    }
    void put(const float *left,const float *right,unsigned n,unsigned stride=2){
        if(n==0||n>8192||!left||!right||!stride)return;
        auto w=rear.load(std::memory_order_relaxed),r=front.load(std::memory_order_acquire);
        if(w-r+n>CAP){overruns++;return;}
        for(unsigned i=0;i<n;i++){
            auto l=left[stride*i],v=right[stride*i];
            data[(w+i)&(CAP-1)]={std::isfinite(l)?l:0,std::isfinite(v)?v:0};
        }
        if(n>inBlock.load(std::memory_order_relaxed))inBlock.store(n,std::memory_order_relaxed);
        rear.store(w+n,std::memory_order_release);
    }
    // Called only by the consumer, after its previous pipe has exited.
    void discardBuffered(){
        auto w=rear.load(std::memory_order_acquire);
        cursor=w+H;started=false;errorAvg=0;prevGain=0;meter=0;backlog=0;
        holes=0;overruns=0;trims=0;
        front.store(w,std::memory_order_release);
    }
    bool pull(Pair *dst,int count,int debtMs=0){
        auto w=rear.load(std::memory_order_acquire);
        int block=(int)inBlock.load(std::memory_order_relaxed);
        double ratio=source/dest;
        int need=(int)ceil(count*ratio)+H+3;
        int keep=std::max((int)(source*.0045),block+(int)(source*.0025));
        target=need+keep;
        double ready=w-cursor;
        if(!started){
            if(ready<target){std::fill_n(dst,count,Pair{});meter=0;return false;}
            started=true;cursor=w-target;ready=target;prevGain=0;
        }
        if(ready<need){
            started=false;holes++;prevGain=0;
            std::fill_n(dst,count,Pair{});meter=0;return false;
        }
        // While the sender is catching up, the extra queued samples belong
        // to scheduled packets. Do not discard them as clock drift.
        double debt=source*std::clamp(debtMs,0,180)/1000.;
        if(ready>target+source*.024+debt){
            cursor=w-target;ready=target;trims++;prevGain=0;errorAvg=0;
        }
        // Gentle clock servo compensates oscillator differences. The displayed queue
        // duration is kept separate from measured loudspeaker delay.
        if(debtMs<=0)errorAvg=errorAvg*.994+(ready-target)*.006;
        ratio*=1.+std::clamp(errorAvg/(source*4.),-.00055,.00055);
        backlog.store((unsigned)std::lround(1000*ready/source));
        double newGain=std::clamp<double>(gain.load(std::memory_order_relaxed),0,1);
        float peak=0;
        for(int j=0;j<count;j++){
            auto base=(int64_t)cursor;
            auto *coeff=kernel.data()+std::min(phases-1,(int)((cursor-base)*phases))*K;
            float l=0,r=0;
            for(int k=0;k<K;k++){
                auto sample=data[(base-H+1+k)&(CAP-1)];
                l+=sample.l*coeff[k];r+=sample.r*coeff[k];
            }
            float g=prevGain+(newGain-prevGain)*(j+1)/count;
            l=std::clamp(l*g,-1.f,1.f);r=std::clamp(r*g,-1.f,1.f);
            dst[j]={l,r};
            peak=std::max(peak,std::max(std::abs(l),std::abs(r)));
            cursor+=ratio;
        }
        prevGain=newGain;
        if(!std::isfinite(peak))peak=0;
        meter.store((int)std::lround(peak*10000),std::memory_order_relaxed);
        front.store((int64_t)cursor-H,std::memory_order_release);
        return true;
    }
    void packet(uint16_t *buf){
        Pair tmp[352];
        pull(tmp,352);
        for(int i=0;i<352;i++){
            buf[i*2]=htons((uint16_t)(int16_t)lrintf(tmp[i].l*32767));
            buf[i*2+1]=htons((uint16_t)(int16_t)lrintf(tmp[i].r*32767));
        }
    }
};
