#include "../src/Queue.hpp"
#include <cassert>
#include <cstdio>
#include <memory>
static double trial(double rate,double hertz,int block,double ppm,int seconds){
    auto q=std::make_unique<LiveQueue>();
    q->prepare(rate);
    q->gain=1;
    double actual=rate*(1+ppm*.000001),power=0,m=0;
    int64_t w=0;
    unsigned count=0;
    std::vector<float> data(block*2);
    Pair rendered[352];
    for(int j=0;j<seconds*44100/352;j++){
        while(w+block<=j*(352./44100)*actual){
            for(int x=0;x<block;x++){
                data[2*x]=.6f*sin(2*M_PI*hertz*(double)(w+x)/rate);
                data[2*x+1]=0;
            }
            q->put(data.data(),data.data()+1,block);w+=block;
        }
        if(q->pull(rendered,352)&&j>10)for(auto sample:rendered){
            power+=sample.l*sample.l;
            assert(std::isfinite(sample.l)&&std::abs(sample.r)<1.e-12);
            m=std::max(m,double(std::abs(sample.l)));
            count++;
        }
    }
    double rms=20*log10(sqrt(power/std::max(1u,count))*sqrt(2.)/.6+1.e-12);
    printf("%.0f Hz · %.0f Hz · %d · %g ppm · %.2f dB · lost %u over %u trim %u · queue %u ms\n",rate,hertz,block,ppm,rms,q->holes.load(),q->overruns.load(),q->trims.load(),q->backlog.load());
    assert(q->holes==0&&q->overruns==0&&q->trims==0&&count>10000);
    return rms;
}
int main(){
    for(int hz:{44100,48000,96000})for(int n:{128,512,1024})assert(std::abs(trial(hz,997,n,0.,5))<.01);
    for(double dev:{-80.,80.})assert(std::abs(trial(48000,1210,256,dev,75))<.01);
    assert(trial(48000,23800,512,0.,3)<-60);
    assert(std::abs(trial(48000,19000,256,0.,3))<.06);
    puts("PASS");
}
