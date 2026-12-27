#pragma once
#include <algorithm>
#include <cstdint>

namespace esa_perf {
// Durations are microseconds. Unsigned subtraction tolerates one wrap of the
// kernel's 32-bit clock, which occurs roughly every 71 minutes.
struct Sample {
    unsigned elapsed,logic,events,draw,audio,scale,wait,reads,bytes,io,underflows;
    unsigned work() const {return logic+draw+audio+scale;}
};
struct Window {
    unsigned count=0,max_us=0,max_work=0,over25=0,late=0;
    std::uint64_t elapsed=0,logic=0,events=0,draw=0,audio=0,scale=0,wait=0;
    unsigned reads=0,bytes=0,underflows=0;
    std::uint64_t io=0;
    unsigned bins[129]={};
    void add(const Sample &v,unsigned hz){
        ++count;
        elapsed+=v.elapsed;logic+=v.logic;events+=v.events;draw+=v.draw;
        audio+=v.audio;scale+=v.scale;wait+=v.wait;
        io+=v.io;reads+=v.reads;bytes+=v.bytes;underflows+=v.underflows;
        if(v.elapsed>25000)++over25;
        if(v.work()>1000000/hz)++late;
        max_us=std::max(max_us,v.elapsed);
        max_work=std::max(max_work,v.work());
        ++bins[v.elapsed>=64000?128:(v.elapsed+499)/500];
    }
    unsigned p95()const{
        unsigned target=(count*95+99)/100;
        for(unsigned i=0;i<128;++i){
            if(bins[i]>=target)return i*500;
            target-=bins[i];
        }
        return max_us;
    }
    unsigned avg(std::uint64_t n)const{return count?unsigned(n/count):0;}
    unsigned fps10() const{return elapsed?unsigned((10000000ULL*count+elapsed/2)/elapsed):0;}
};
}
