#pragma once
#include "SupplyProgress.h"
#include "BuildPlan.h"
#include <array>
#include <cmath>
#include <cstddef>

namespace Shade {
// Persistent player data is independent of Unreal's object layout. Legacy
// supply saves are imported without losing inventory or cleared levels.
struct StageRecord {
    std::uint16_t healthTenths=0;
    std::uint32_t milliseconds=0;
    int stars() const { return healthTenths>=1000?3:healthTenths>=500?2:healthTenths?1:0; }
};
struct CampaignProgress : SupplyProgress {
    static constexpr int Stages=60;
    static constexpr std::uint64_t ClearMask=(std::uint64_t{1}<<Stages)-1;
    static constexpr std::uint64_t MaxTimestamp=253402300799ULL;
    static constexpr std::uint32_t MaxMilliseconds=24u*60u*60u*1000u;
    static constexpr std::size_t PreviousSize=4+8+2+2+8+8+1+1+Stages*6+1+6+3+8+4;
    static constexpr std::size_t SavedSize=PreviousSize+1;
    using Bytes=std::array<std::uint8_t,SavedSize>;
    std::array<StageRecord,Stages> records{};
    std::uint64_t revision=0;
    int lastLevel=0;
    BuildPlan plan;
    int sensitivity=1; // 0 gentle, 1 normal, 2 responsive
    bool recordRun(int level,float hp,float seconds) {
        if(level<0 || level>=Stages || !hasCleared(level) || !std::isfinite(hp)
            || !std::isfinite(seconds) || hp<=0 || seconds<=0) return false;
        auto& r=records[level];
        const auto h=static_cast<std::uint16_t>(std::clamp(static_cast<long>(std::floor(std::min(hp,100.f)*10)),1L,1000L));
        // Do not round a damaged run up to a perfect three stars.
        const auto health=hp<100?std::min<std::uint16_t>(999,h):h;
        const auto ms=static_cast<std::uint32_t>(std::clamp(
            std::llround(std::min(double(seconds)*1000, double(MaxMilliseconds))),1LL,
            static_cast<long long>(MaxMilliseconds)));
        const bool better=!r.milliseconds || ms<r.milliseconds || health>r.healthTenths;
        r.healthTenths=std::max(r.healthTenths,health);
        if(!r.milliseconds || ms<r.milliseconds) r.milliseconds=ms;
        return better;
    }
    int totalStars() const {
        int total=0;
        for(int level=0;level<Stages;level++) if(hasCleared(level))
            total+=std::max(1,records[level].stars());
        return total;
    }
    static std::uint32_t checksum(const std::uint8_t* data,std::size_t n) {
        std::uint32_t sum=2166136261u;
        for(std::size_t i=0;i<n;i++) sum=(sum^data[i])*16777619u;
        return sum;
    }
    Bytes encode(std::uint64_t nextRevision) const {
        Bytes bytes{};
        std::size_t at=0;
        auto put=[&](std::uint64_t value,int count){
            for(int j=0;j<count;j++) bytes[at++]=static_cast<std::uint8_t>(value>>(j*8));
        };
        put('T',1);put('S',1);put('P',1);put(4,1);
        put(nextRevision,8);put(ramps,2);put(pipes,2);put(refillAt,8);
        put(cleared&ClearMask,8);put(lastLevel,1);put(sensitivity,1);
        for(const auto& r:records){put(r.healthTenths,2);put(r.milliseconds,4);}
        put(plan.level+1,1);
        for(int p:plan.pads) put(p+1,1);
        put(plan.spin==1?1:0,1);put(plan.floodAim,1);put(plan.offset,1);
        for(auto position:plan.gear) put(position,2);
        put(checksum(bytes.data(),at),4);
        return bytes;
    }
    static bool decode(const std::uint8_t* data,std::size_t size,CampaignProgress& out) {
        if(!data) return false;
        CampaignProgress candidate;
        std::size_t at=0;
        auto get=[&](int count){
            std::uint64_t value=0;
            for(int j=0;j<count;j++) value|=std::uint64_t(data[at++])<<(j*8);
            return value;
        };
        if((size==6 && data[0]==1) || (size==21 && data[0]==2)) {
            const auto version=get(1);
            candidate.ramps=int(get(2));candidate.pipes=int(get(2));
            if(version==2){
                const auto timer=get(8);
                if(timer>MaxTimestamp) return false;
                candidate.refillAt=static_cast<std::int64_t>(timer);
                candidate.cleared=get(8)&ClearMask;
                // Resume the next uncleared stage rather than discarding progress.
                while(candidate.lastLevel<Stages-1 && candidate.hasCleared(candidate.lastLevel))
                    ++candidate.lastLevel;
            }
        } else {
            if((size!=SavedSize && size!=PreviousSize) || get(1)!='T' || get(1)!='S' || get(1)!='P') return false;
            const auto version=get(1);
            if(!((version==3 && size==PreviousSize) || (version==4 && size==SavedSize))) return false;
            const auto expected=checksum(data,size-4);
            candidate.revision=get(8);
            if(candidate.revision==0 || candidate.revision==std::numeric_limits<std::uint64_t>::max()) return false;
            candidate.ramps=int(get(2));candidate.pipes=int(get(2));
            const auto timer=get(8);
            if(timer>MaxTimestamp) return false;
            candidate.refillAt=static_cast<std::int64_t>(timer);
            candidate.cleared=get(8);candidate.lastLevel=int(get(1));candidate.sensitivity=int(get(1));
            if((candidate.cleared&~ClearMask) || candidate.lastLevel>=Stages || candidate.sensitivity>2) return false;
            for(int level=0;level<Stages;level++){
                auto& r=candidate.records[level];
                r.healthTenths=static_cast<std::uint16_t>(get(2));
                r.milliseconds=static_cast<std::uint32_t>(get(4));
                if(r.healthTenths>1000 || r.milliseconds>MaxMilliseconds
                    || ((r.healthTenths==0)!=(r.milliseconds==0))
                    || (r.healthTenths && !candidate.hasCleared(level))) return false;
            }
            candidate.plan.level=int(get(1))-1;
            for(int k=0;k<(version==3?6:MaxTowerTypes);k++) candidate.plan.pads[k]=int(get(1))-1;
            const auto spin=get(1);
            if(spin>1) return false;
            candidate.plan.spin=spin?1:-1;
            candidate.plan.floodAim=int(get(1));candidate.plan.offset=int(get(1));
            for(auto& position:candidate.plan.gear) position=static_cast<std::uint16_t>(get(2));
            if(!candidate.plan.usable() || get(4)!=expected) return false;
        }
        if(candidate.ramps>MaxStock || candidate.pipes>MaxStock) return false;
        out=candidate;
        return true;
    }
};
}
