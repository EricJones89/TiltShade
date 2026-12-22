#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>

namespace Shade {
struct SupplyProgress {
    static constexpr int StartStock=3, FreeCap=5, MaxStock=999;
    static constexpr std::int64_t Interval=30*60;
    int ramps=StartStock, pipes=StartStock;
    std::int64_t refillAt=0;
    std::uint64_t cleared=0;
    bool hasCleared(int level) const {
        return level>=0 && level<60 && (cleared & (std::uint64_t{1} << level));
    }
    bool needsRefill() const { return ramps<FreeCap || pipes<FreeCap; }
    static std::int64_t deadline(std::int64_t now) {
        constexpr auto Max=std::numeric_limits<std::int64_t>::max();
        return now>Max-Interval?Max:now+Interval;
    }
    void refresh(std::int64_t now) {
        if(!needsRefill()){ refillAt=0; return; }
        if(now<=0) return;
        if(refillAt<=0){ refillAt=deadline(now); return; }
        // A substantial clock rollback must not strand supplies indefinitely.
        if(refillAt>deadline(now) && refillAt-deadline(now)>Interval){refillAt=deadline(now);return;}
        if(now<refillAt) return;
        const auto elapsed=now-refillAt;
        const int grants=static_cast<int>(std::min<std::int64_t>(FreeCap,1+elapsed/Interval));
        if(ramps<FreeCap) ramps=std::min(FreeCap,ramps+grants);
        if(pipes<FreeCap) pipes=std::min(FreeCap,pipes+grants);
        refillAt=needsRefill()?deadline(now-elapsed%Interval):0;
    }
    std::int64_t nextSupplyIn(std::int64_t now) const {
        return needsRefill() && now>0 && now<refillAt?refillAt-now:0;
    }
    bool finish(int level,bool usedRamp,bool usedPipe,std::int64_t now) {
        refresh(now);
        if(usedRamp && ramps>0) --ramps;
        if(usedPipe && pipes>0) --pipes;
        const bool first=level>=0 && level<60 && !hasCleared(level);
        if(first){
            cleared |= std::uint64_t{1} << level;
            const int chapter=(level+1)%10==0?1:0;
            ramps=std::min(MaxStock,ramps+chapter+(level%2==0?1:0));
            pipes=std::min(MaxStock,pipes+chapter+(level%2==1?1:0));
        }
        refresh(now);
        return first;
    }
};
}

