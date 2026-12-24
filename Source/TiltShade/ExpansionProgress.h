#pragma once
#include "SupplyProgress.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace Shade {
enum class ExpansionGear { Ramp, Pipe, Blackout, Rebound };
struct MasteryRecord {
    std::uint32_t bestScore=0;
    std::uint32_t bestMilliseconds=0;
    std::uint16_t bestHealthTenths=0;
    int bestCollectibles=0;
    unsigned medals=0;
    bool cleared=false;
};
struct ChallengeRecord {
    std::int64_t period=-1;
    std::uint32_t bestScore=0;
    std::uint32_t bestMilliseconds=0;
    std::uint16_t bestHealthTenths=0;
    int bestCollectibles=0;
    unsigned medals=0;
    int bestMilestone=0;
};

// Separate, bounded expansion profile: installing the update preserves all
// existing campaign saves. Reward credits for finite achievements, not for
// arbitrary replays or raw scores. The game never sells real-money currency.
struct ExpansionProgress {
    static constexpr int Stages=60, SkinCount=5, TrailCount=5, VariantCount=3, MaxCollectibles=64;
    static constexpr int MaxSpecial=999, MaxCredits=1000000;
    static constexpr std::int64_t MaxPeriod=3652500;
    static constexpr std::uint32_t MaxScore=1000000000u, MaxMilliseconds=86400000u;
    static constexpr unsigned HealthMedal=1, SpeedMedal=2, CollectibleMedal=4, AllMedals=7;
    static constexpr std::size_t StageBytes=4+4+2+1+1+1, ChallengeBytes=4+4+4+2+1+1+1;
    static constexpr std::size_t SavedSize=4+8+4+4+2+2+1+1+4+2*Stages*StageBytes+2*ChallengeBytes+4;
    using Bytes=std::array<std::uint8_t,SavedSize>;

    std::uint64_t revision=0;
    int credits=0, earned=0;
    int blackouts=1, rebounds=1;
    int skin=0, trail=0;
    int rampStyle=0, pipeStyle=0;
    unsigned rampVariants=1, pipeVariants=1; // stock models are always owned
    std::array<MasteryRecord,Stages> records{}, hardRecords{};
    ChallengeRecord daily{}, weekly{};

    static int countMedals(unsigned flags) {
        return int((flags&HealthMedal)!=0)+int((flags&SpeedMedal)!=0)+int((flags&CollectibleMedal)!=0);
    }
    int totalMedals() const {
        int total=0;
        for(const auto& r:records) total+=countMedals(r.medals);
        for(const auto& r:hardRecords) total+=countMedals(r.medals);
        return total;
    }
    int totalCreditsEarned() const { return earned; }
    int totalClears(bool hard=false) const {
        int total=0;
        for(const auto& r:hard?hardRecords:records) total+=int(r.cleared);
        return total;
    }
    int grant(int amount) {
        // Clamp both counters, preserving earned >= available, including
        // when the profile reaches its deliberately large lifetime cap.
        const int accepted=std::clamp(amount,0,std::min(MaxCredits-earned,MaxCredits-credits));
        earned+=accepted;
        credits+=accepted;
        return accepted;
    }
    static bool validRun(float hp,float seconds,int collected,int total,std::int64_t score,float par) {
        return std::isfinite(hp) && hp>0.f && hp<=100.f && std::isfinite(seconds) &&
            seconds>0.f && seconds<=MaxMilliseconds/1000.f &&
            std::isfinite(par) && par>=0.f && collected>=0 && total>=collected &&
            total<=MaxCollectibles && score>=0 && score<=MaxScore;
    }
    static unsigned runMedals(float hp,float seconds,int collected,int total,float par) {
        return (hp>=100.f?HealthMedal:0u) |
            (par>0.f && seconds<=par?SpeedMedal:0u) |
            (total>0 && collected==total?CollectibleMedal:0u);
    }
    static std::uint16_t healthTenths(float hp) {
        const int tenths=std::clamp(int(std::floor(hp*10.f)),1,1000);
        return static_cast<std::uint16_t>(hp<100.f?std::min(tenths,999):tenths);
    }
    static std::uint32_t milliseconds(float seconds) {
        return static_cast<std::uint32_t>(std::clamp(
            std::llround(double(seconds)*1000.0),1LL,static_cast<long long>(MaxMilliseconds)));
    }
    // May be called only at a successful finish. Returns additional credits
    // granted this run. A repeated clear still updates its personal best.
    int recordRun(int level,bool hard,float hp,float seconds,int collected,int total,
                  std::int64_t score,float parSeconds=0.f) {
        if(level<0 || level>=Stages || !validRun(hp,seconds,collected,total,score,parSeconds)) return 0;
        auto& r=(hard?hardRecords:records)[level];
        const unsigned flags=runMedals(hp,seconds,collected,total,parSeconds);
        const int award=(!r.cleared?(hard?25:15):0)+countMedals(flags&~r.medals)*(hard?8:5);
        r.cleared=true;
        r.medals|=flags;
        r.bestScore=std::max(r.bestScore,static_cast<std::uint32_t>(score));
        r.bestCollectibles=std::max(r.bestCollectibles,collected);
        r.bestHealthTenths=std::max(r.bestHealthTenths,healthTenths(hp));
        const auto elapsed=milliseconds(seconds);
        if(!r.bestMilliseconds || elapsed<r.bestMilliseconds) r.bestMilliseconds=elapsed;
        return grant(award);
    }
    // UTC day/week sequence number, not a formatted date. Old periods may
    // not reset challenge rewards or overwrite the current best by clock rollback.
    int recordDaily(std::int64_t day,std::int64_t score,float hp,float seconds,
                    int collected,int total,float parSeconds=0.f) {
        if(day<0 || day>MaxPeriod || day<daily.period ||
            !validRun(hp,seconds,collected,total,score,parSeconds)) return 0;
        if(day>daily.period) { daily={}; daily.period=day; }
        const int award=daily.bestMilestone==0?15:0;
        daily.bestMilestone=1;
        daily.bestScore=std::max(daily.bestScore,static_cast<std::uint32_t>(score));
        daily.bestCollectibles=std::max(daily.bestCollectibles,collected);
        daily.bestHealthTenths=std::max(daily.bestHealthTenths,healthTenths(hp));
        daily.medals|=runMedals(hp,seconds,collected,total,parSeconds);
        const auto elapsed=milliseconds(seconds);
        if(!daily.bestMilliseconds || elapsed<daily.bestMilliseconds) daily.bestMilliseconds=elapsed;
        return grant(award);
    }
    int recordWeekly(std::int64_t week,std::int64_t score,int clearedStages) {
        if(week<0 || week>MaxPeriod || week<weekly.period ||
            score<0 || score>MaxScore || clearedStages<1 || clearedStages>5) return 0;
        if(week>weekly.period) { weekly={}; weekly.period=week; }
        const int previous=weekly.bestMilestone;
        weekly.bestMilestone=std::max(previous,clearedStages);
        weekly.bestScore=std::max(weekly.bestScore,static_cast<std::uint32_t>(score));
        return grant((weekly.bestMilestone-previous)*8+(previous<5 && clearedStages==5?12:0));
    }

    static int price(ExpansionGear gear) {
        switch(gear) {
            case ExpansionGear::Ramp: return 20;
            case ExpansionGear::Pipe: return 25;
            case ExpansionGear::Blackout: return 35;
            case ExpansionGear::Rebound: return 30;
        }
        return 0;
    }
    static const char* gearName(ExpansionGear gear) {
        switch(gear) {
            case ExpansionGear::Ramp: return "RAMP";
            case ExpansionGear::Pipe: return "PIPE";
            case ExpansionGear::Blackout: return "BLACKOUT";
            case ExpansionGear::Rebound: return "REBOUND";
        }
        return "";
    }
    int quantity(const SupplyProgress& supplies,ExpansionGear gear) const {
        switch(gear) {
            case ExpansionGear::Ramp: return supplies.ramps;
            case ExpansionGear::Pipe: return supplies.pipes;
            case ExpansionGear::Blackout: return blackouts;
            case ExpansionGear::Rebound: return rebounds;
        }
        return 0;
    }
    bool buy(SupplyProgress& supplies,ExpansionGear gear) {
        const int cost=price(gear);
        if(cost<=0 || credits<cost || quantity(supplies,gear)<0) return false;
        int* stock=nullptr;
        switch(gear) {
            case ExpansionGear::Ramp: stock=&supplies.ramps; break;
            case ExpansionGear::Pipe: stock=&supplies.pipes; break;
            case ExpansionGear::Blackout: stock=&blackouts; break;
            case ExpansionGear::Rebound: stock=&rebounds; break;
        }
        if(!stock || *stock>=MaxSpecial) return false;
        ++*stock;
        credits-=cost;
        return true;
    }
    // Consume only after the game verifies this optional item was actually
    // used and a run won (same principle as campaign ramps and pipes).
    bool consume(ExpansionGear gear) {
        int* stock=gear==ExpansionGear::Blackout?&blackouts:gear==ExpansionGear::Rebound?&rebounds:nullptr;
        if(!stock || *stock<=0) return false;
        --*stock;
        return true;
    }

    // Variants are permanent one-time unlocks. A model selection does not
    // spend credits again or generate supplies.
    static const char* variantName(bool ramp,int style) {
        constexpr const char* rampNames[]={"Standard","High Arc","Skimmer"};
        constexpr const char* pipeNames[]={"Standard","Steady","Turbo"};
        if(style<0 || style>=VariantCount) return "";
        return ramp?rampNames[style]:pipeNames[style];
    }
    static int variantPrice(bool ramp,int style) {
        constexpr int rampCosts[]={0,80,55};
        constexpr int pipeCosts[]={0,55,80};
        if(style<0 || style>=VariantCount) return 0;
        return ramp?rampCosts[style]:pipeCosts[style];
    }
    bool variantOwned(bool ramp,int style) const {
        return style>=0 && style<VariantCount && ((ramp?rampVariants:pipeVariants)&(1u<<style));
    }
    bool selectVariant(bool ramp,int style) {
        if(style<0 || style>=VariantCount) return false;
        if(!variantOwned(ramp,style)) {
            const int cost=variantPrice(ramp,style);
            if(cost<=0 || credits<cost) return false;
            credits-=cost;
            (ramp?rampVariants:pipeVariants)|=1u<<style;
        }
        (ramp?rampStyle:pipeStyle)=style;
        return true;
    }

    static const char* skinName(int index) {
        constexpr const char* names[]={"Chrome","Obsidian","Copper","Neon","Aurora"};
        return index>=0 && index<SkinCount?names[index]:"";
    }
    static const char* trailName(int index) {
        constexpr const char* names[]={"None","Silver","Ember","Mint","Prism"};
        return index>=0 && index<TrailCount?names[index]:"";
    }
    static int skinRequirement(int index) {
        constexpr int medals[]={0,3,9,18,35};
        return index>=0 && index<SkinCount?medals[index]:9999;
    }
    static int trailRequirement(int index) {
        constexpr int medals[]={0,1,6,15,28};
        return index>=0 && index<TrailCount?medals[index]:9999;
    }
    bool skinUnlocked(int index) const { return index>=0 && index<SkinCount && totalMedals()>=skinRequirement(index); }
    bool trailUnlocked(int index) const { return index>=0 && index<TrailCount && totalMedals()>=trailRequirement(index); }
    bool selectSkin(int index) { if(!skinUnlocked(index)) return false; skin=index; return true; }
    bool selectTrail(int index) { if(!trailUnlocked(index)) return false; trail=index; return true; }

    static std::uint32_t checksum(const std::uint8_t* data,std::size_t size) {
        std::uint32_t hash=2166136261u;
        for(std::size_t i=0;i<size;i++) hash=(hash^data[i])*16777619u;
        return hash;
    }
    Bytes encode(std::uint64_t nextRevision) const {
        Bytes bytes{};
        std::size_t at=0;
        auto put=[&](std::uint64_t value,int n) {
            for(int i=0;i<n;i++) bytes[at++]=static_cast<std::uint8_t>(value>>(8*i));
        };
        put('T',1); put('S',1); put('X',1); put(1,1);
        put(nextRevision,8);
        put(credits,4); put(earned,4); put(blackouts,2); put(rebounds,2);
        put(skin,1); put(trail,1);
        put(rampStyle,1); put(pipeStyle,1); put(rampVariants,1); put(pipeVariants,1);
        const auto writeStage=[&](const MasteryRecord& r){
            put(r.bestScore,4); put(r.bestMilliseconds,4); put(r.bestHealthTenths,2);
            put(r.bestCollectibles,1); put(r.medals,1); put(r.cleared?1:0,1);
        };
        for(const auto& r:records) writeStage(r);
        for(const auto& r:hardRecords) writeStage(r);
        const auto writeChallenge=[&](const ChallengeRecord& r){
            put(r.period+1,4);
            put(r.bestScore,4); put(r.bestMilliseconds,4); put(r.bestHealthTenths,2);
            put(r.bestCollectibles,1); put(r.medals,1); put(r.bestMilestone,1);
        };
        writeChallenge(daily); writeChallenge(weekly);
        put(checksum(bytes.data(),at),4);
        return bytes;
    }

    static bool decode(const std::uint8_t* data,std::size_t size,ExpansionProgress& out) {
        if(!data || size!=SavedSize) return false;
        std::size_t at=0;
        auto get=[&](int n){
            std::uint64_t value=0;
            for(int i=0;i<n;i++) value|=std::uint64_t(data[at++])<<(8*i);
            return value;
        };
        if(get(1)!='T' || get(1)!='S' || get(1)!='X' || get(1)!=1) return false;
        ExpansionProgress candidate;
        const auto rev=get(8), cash=get(4), lifetime=get(4);
        if(rev==0 || rev==std::numeric_limits<std::uint64_t>::max() || cash>lifetime || lifetime>MaxCredits) return false;
        candidate.revision=rev; candidate.credits=int(cash); candidate.earned=int(lifetime);
        candidate.blackouts=int(get(2)); candidate.rebounds=int(get(2));
        candidate.skin=int(get(1)); candidate.trail=int(get(1));
        candidate.rampStyle=int(get(1)); candidate.pipeStyle=int(get(1));
        candidate.rampVariants=static_cast<unsigned>(get(1)); candidate.pipeVariants=static_cast<unsigned>(get(1));
        if(candidate.blackouts>MaxSpecial || candidate.rebounds>MaxSpecial ||
            candidate.skin>=SkinCount || candidate.trail>=TrailCount ||
            !(candidate.rampVariants&1u) || !(candidate.pipeVariants&1u) ||
            candidate.rampVariants>=(1u<<VariantCount) || candidate.pipeVariants>=(1u<<VariantCount) ||
            !candidate.variantOwned(true,candidate.rampStyle) || !candidate.variantOwned(false,candidate.pipeStyle)) return false;
        const auto validStats=[](std::uint32_t score,std::uint32_t ms,std::uint16_t hp,int collected,unsigned flags){
            return score<=MaxScore && ms<=MaxMilliseconds && hp<=1000 && collected>=0 &&
                collected<=MaxCollectibles && flags<=AllMedals &&
                (!(flags&HealthMedal) || hp==1000) && (!(flags&CollectibleMedal) || collected>0);
        };
        const auto readStage=[&](MasteryRecord& r){
            r.bestScore=static_cast<std::uint32_t>(get(4));
            r.bestMilliseconds=static_cast<std::uint32_t>(get(4));
            r.bestHealthTenths=static_cast<std::uint16_t>(get(2));
            r.bestCollectibles=int(get(1)); r.medals=static_cast<unsigned>(get(1));
            const auto cleared=get(1);
            if(cleared>1 || !validStats(r.bestScore,r.bestMilliseconds,r.bestHealthTenths,r.bestCollectibles,r.medals)) return false;
            r.cleared=cleared!=0;
            return r.cleared?(r.bestMilliseconds>0 && r.bestHealthTenths>0):
                !(r.bestMilliseconds || r.bestHealthTenths || r.bestScore || r.medals || r.bestCollectibles);
        };
        for(auto& r:candidate.records) if(!readStage(r)) return false;
        for(auto& r:candidate.hardRecords) if(!readStage(r)) return false;
        const auto readChallenge=[&](ChallengeRecord& r,bool isWeekly){
            r.period=static_cast<std::int64_t>(get(4))-1;
            r.bestScore=static_cast<std::uint32_t>(get(4));
            r.bestMilliseconds=static_cast<std::uint32_t>(get(4));
            r.bestHealthTenths=static_cast<std::uint16_t>(get(2));
            r.bestCollectibles=int(get(1)); r.medals=static_cast<unsigned>(get(1)); r.bestMilestone=int(get(1));
            if(r.period>MaxPeriod || !validStats(r.bestScore,r.bestMilliseconds,r.bestHealthTenths,r.bestCollectibles,r.medals) ||
                r.bestMilestone>(isWeekly?5:1)) return false;
            if(r.period==-1) return !(r.bestMilestone || r.bestScore || r.bestMilliseconds || r.bestHealthTenths || r.bestCollectibles || r.medals);
            if(!r.bestMilestone) return false;
            return isWeekly?!(r.bestMilliseconds || r.bestHealthTenths || r.bestCollectibles || r.medals):
                r.bestMilliseconds>0 && r.bestHealthTenths>0;
        };
        if(!readChallenge(candidate.daily,false) || !readChallenge(candidate.weekly,true)) return false;
        if(!candidate.skinUnlocked(candidate.skin) || !candidate.trailUnlocked(candidate.trail)) return false;
        const auto expected=checksum(data,size-4);
        if(get(4)!=expected || at!=size) return false;
        out=candidate;
        return true;
    }
};
}
