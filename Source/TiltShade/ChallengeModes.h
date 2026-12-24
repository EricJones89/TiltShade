#pragma once
#include "Maze.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <utility>

namespace Shade {
// Challenge seeds are stable across platforms, compiler versions, and game
// launches. They're not authentication or an online anti-cheat mechanism.
inline std::uint32_t challengeMix(std::uint32_t bits) {
    bits ^= bits >> 16; bits *= 0x7feb352du;
    bits ^= bits >> 15; bits *= 0x846ca68bu;
    return bits ^ (bits >> 16);
}
inline std::uint32_t challengeChecksum(const std::uint8_t* data,std::size_t size) {
    std::uint32_t sum=2166136261u;
    for(std::size_t n=0;n<size;n++) sum=(sum^data[n])*16777619u;
    return sum;
}
constexpr std::uint32_t ChallengeMaxMilliseconds=600000; // ten minute mazes

// Compact offline share code: stage, deterministic variation, optional target
// time, harder rules flag, and corruption checksum. No remote account needed.
// The checksum detects damaged codes; it does not authenticate a score.
struct ChallengeCode {
    int stage=0;
    std::uint32_t seed=0,targetMilliseconds=0;
    bool hard=false,rescue=false;
    static std::string encode(int stageNumber,std::uint32_t seedValue,
                              std::uint32_t targetMS,bool hardRules=false,bool rescueRules=false) {
        if(stageNumber<0 || stageNumber>=LevelCount || targetMS>ChallengeMaxMilliseconds || (hardRules && rescueRules)) return {};
        std::array<std::uint8_t,14> data{};
        std::size_t cursor=0;
        auto put=[&](std::uint32_t v,int bytes){
            for(int n=0;n<bytes;n++) data[cursor++]=static_cast<std::uint8_t>(v>>(8*n));
        };
        put(static_cast<std::uint32_t>(stageNumber),1);put(hardRules?1u:rescueRules?2u:0u,1);
        put(seedValue,4);put(targetMS,4);put(challengeChecksum(data.data(),cursor),4);
        const char hex[]="0123456789ABCDEF";
        std::string code="TS1-";
        for(std::uint8_t b:data) {code.push_back(hex[b>>4]);code.push_back(hex[b&15]);}
        return code;
    }
    static bool decode(const std::string& code,ChallengeCode& out) {
        if(code.size()!=32 || (code[0]!='T' && code[0]!='t') || (code[1]!='S' && code[1]!='s') || code[2]!='1' || code[3]!='-') return false;
        auto digit=[](char v){
            if(v>='0' && v<='9') return int(v-'0');
            if(v>='A' && v<='F') return int(v-'A'+10);
            if(v>='a' && v<='f') return int(v-'a'+10);
            return -1;
        };
        std::array<std::uint8_t,14> data{};
        for(std::size_t n=0;n<data.size();n++){
            const int hi=digit(code[4+n*2]), lo=digit(code[5+n*2]);
            if(hi<0 || lo<0) return false;
            data[n]=static_cast<std::uint8_t>(hi*16+lo);
        }
        std::size_t cursor=0;
        auto get=[&](int bytes){
            std::uint32_t v=0;
            for(int n=0;n<bytes;n++) v|=std::uint32_t(data[cursor++])<<(n*8);
            return v;
        };
        ChallengeCode parsed;
        parsed.stage=int(get(1));const auto flags=get(1);
        parsed.seed=get(4);parsed.targetMilliseconds=get(4);
        if(get(4)!=challengeChecksum(data.data(),10) || parsed.stage>=LevelCount
            || flags>2 || parsed.targetMilliseconds>ChallengeMaxMilliseconds) return false;
        parsed.hard=flags==1;parsed.rescue=flags==2;out=parsed;return true;
    }
};

enum class ChallengeKind { Campaign,Daily,Weekly,Hard,Shared,Rescue };
enum class ChallengeResult { Invalid,Continue,Complete,Failed };

struct ChallengeSession {
    ChallengeKind kind=ChallengeKind::Campaign;
    std::array<int,5> stages{{0,0,0,0,0}};
    int index=0,count=1;
    std::uint32_t seed=0,period=0,targetMilliseconds=0,lastStageMilliseconds=0;
    float health=100,totalSeconds=0;
    bool hardRules=false,rescueRules=false,finished=false,success=false;

    static constexpr int MaxWeeklyStages=5;
    bool active() const {return kind!=ChallengeKind::Campaign;}
    bool gearFree() const {return active();}
    int stage() const {return stages[std::clamp(index,0,std::clamp(count,1,MaxWeeklyStages)-1)];}
    bool canPlay() const {return active() && !finished;}
    bool hasTarget() const {return targetMilliseconds!=0;}
    std::uint32_t elapsedMilliseconds() const {
        if(!std::isfinite(totalSeconds) || totalSeconds<0) return 0;
        return static_cast<std::uint32_t>(std::lround(std::min(totalSeconds*1000.f,float(ChallengeMaxMilliseconds*MaxWeeklyStages))));
    }

    static std::uint32_t day(std::int64_t utcSeconds){
        // Restrict input to the range supported by Unreal's FDateTime.
        return static_cast<std::uint32_t>(std::clamp<std::int64_t>(utcSeconds,0,253402300799LL)/86400);
    }
    static std::uint32_t week(std::int64_t utcSeconds){return (day(utcSeconds)+3u)/7u;} // begins Monday UTC
    void campaign(){*this=ChallengeSession{};}
    void daily(std::int64_t utcSeconds) {
        campaign(); kind=ChallengeKind::Daily;period=day(utcSeconds);
        seed=challengeMix(period^0xd1a17c63u);stages[0]=int(seed%LevelCount);
    }
    void weekly(std::int64_t utcSeconds) {
        campaign();kind=ChallengeKind::Weekly;period=week(utcSeconds);count=MaxWeeklyStages;
        seed=challengeMix(period^0x7a11ba29u);
        // Every member of these disjoint difficulty bands has a reference
        // zero-gear clear of at least 85 HP under the campaign geometry.
        // One pick from each band costs at most 75 HP with those routes.
        constexpr int lateA[]={40,41,42,43,44,45,46,48,51,52,56,59};
        std::uint32_t draw=seed;
        for(int band=0;band<4;band++){
            draw=challengeMix(draw+0x9e3779b9u);
            // All first four chapter bands meet the 85 HP bound.
            stages[band]=band*10+int(draw%10u);
        }
        draw=challengeMix(draw+0x9e3779b9u);
        stages[4]=lateA[draw%(sizeof(lateA)/sizeof(lateA[0]))];
    }
    void hard(int stageNumber,std::int64_t /*utcSeconds*/=0) {
        campaign();kind=ChallengeKind::Hard;hardRules=true;
        stages[0]=std::clamp(stageNumber,0,LevelCount-1);
        period=static_cast<std::uint32_t>(stages[0]+1);
        seed=challengeMix(period^0xb17a63d9u);
    }
    void rescue(int stageNumber) {
        campaign();kind=ChallengeKind::Rescue;rescueRules=true;
        stages[0]=std::clamp(stageNumber,0,LevelCount-1);
        period=static_cast<std::uint32_t>(stages[0]+1);
        seed=challengeMix(period^0x5ac284e3u);
        // Rescue detours and their activation plates use authored, tested
        // deterministic layouts. The offsets are selected from candidate
        // seeds by actual zero-gear full-physics clears, not visual guesses.
        constexpr std::uint8_t rescueRemix[LevelCount]={
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 2, 1, 0, 0, 2,
            0, 0, 1, 0, 0, 0, 0, 1, 12, 0,
            0, 0, 0, 1, 0, 0, 0, 0, 0, 53,
            0, 0, 0, 4, 0, 1, 0, 13, 0, 0,
            166, 0, 13, 2, 0, 8, 55, 0, 10, 0,
        };
        const std::uint32_t attempt=rescueRemix[stages[0]];
        if(attempt) seed=challengeMix(seed+attempt*0x9e3779b9u);
    }
    bool shared(const std::string& codeValue) {
        ChallengeCode decoded;
        if(!ChallengeCode::decode(codeValue,decoded)) return false;
        // Advanced layouts are deliberately pinned to verified playable
        // seeds. Don't import hand-edited remix codes that were never
        // validated as playable. Standard share codes use baseline geometry.
        if(decoded.hard || decoded.rescue){
            ChallengeSession verified;
            if(decoded.hard) verified.hard(decoded.stage); else verified.rescue(decoded.stage);
            if(verified.seed!=decoded.seed) return false;
        }
        campaign();kind=ChallengeKind::Shared;
        stages[0]=decoded.stage;seed=decoded.seed;hardRules=decoded.hard;rescueRules=decoded.rescue;targetMilliseconds=decoded.targetMilliseconds;
        return true;
    }
    std::string code() const {
        if(!active()) return {};
        return ChallengeCode::encode(stage(),seed,success && lastStageMilliseconds?lastStageMilliseconds:targetMilliseconds,hardRules,rescueRules);
    }
    void prepare(Maze& game) const {
        if(!active()) return;
        game=Maze{};
        game.level=stage();
        applyRules(game);
        game.disableOptionalGear();
        game.health=health;
    }
    void beginRun(Maze& game) const {
        if(!canPlay() || game.level!=stage() || game.customBoard || game.challengeSeed!=seed) return;
        // No purchased, replenished, or optional gear in challenge standings.
        // Re-enforce at run time in case the HUD or a stale drag bypasses UI.
        game.disableOptionalGear();
        game.reset(true);
        game.health=health;
    }
    ChallengeResult finishStage(const Maze& game) {
        if(!canPlay() || game.level!=stage() || game.customBoard || game.allowOptionalGear || game.challengeSeed!=seed
            || game.hardMode!=hardRules || game.rescueMode!=rescueRules
            || (game.phase!=Phase::Won && game.phase!=Phase::Lost)
            || (game.phase==Phase::Won && (!game.ready() || !std::isfinite(game.ball.x) || !std::isfinite(game.ball.y)
                || (game.ball-Goal).length()>26.1f || (rescueRules && !game.rescueCollected)))
            || !std::isfinite(game.health) || !std::isfinite(game.time) || game.health<0 || game.health>health+.01f
            || game.time<=0 || game.time*1000.f>float(ChallengeMaxMilliseconds) || game.usedRamp || game.usedPipe
            || game.ramp>=0 || game.pipe>=0 || game.usedRebound || game.usedBlackout || game.reboundPlaced) return ChallengeResult::Invalid;
        totalSeconds+=game.time; health=std::min(health,game.health);
        lastStageMilliseconds=static_cast<std::uint32_t>(std::clamp(std::lround(game.time*1000.f),1L,static_cast<long>(ChallengeMaxMilliseconds)));
        if(game.phase==Phase::Lost || health<=0 || (hasTarget() && lastStageMilliseconds>targetMilliseconds)) {
            finished=true;success=false;return ChallengeResult::Failed;
        }
        if(index+1<count) {++index;lastStageMilliseconds=0;return ChallengeResult::Continue;}
        finished=true;success=true;return ChallengeResult::Complete;
    }
    void restart(Maze& game) {
        if(!active()) return;
        index=0;health=100;totalSeconds=0;lastStageMilliseconds=0;finished=success=false;
        prepare(game);
    }
private:
    void applyRules(Maze& game) const {
        // Keep daily and weekly challenges on validated baseline boards.
        // Hard/rescue remixes are configured once when entering the board.
        game.challengeSeed=seed;
        game.configureMechanics(hardRules || rescueRules,hardRules,rescueRules);
    }
};

// Time-aligned trajectory for the fastest completed run on one campaign
// board. The HUD may keep one per level in independent save slots. Render
// the ghost only for its recorded level/ruleset and never feed it to physics.
struct GhostTrack {
    static constexpr std::uint32_t IntervalMs=100;
    static constexpr std::uint32_t MaxDurationMs=ChallengeMaxMilliseconds;
    static constexpr std::size_t MaxSamples=MaxDurationMs/IntervalMs+1;
    static constexpr std::size_t HeaderBytes=11;
    struct Sample {
        std::uint16_t x,y; // tenth-world-unit position, exact within .05
        Point point() const {return {x*.1f,y*.1f};}
    };
    int level=-1;
    std::uint32_t durationMilliseconds=0;
    std::vector<Sample> samples;

    void begin(int stageNumber) {
        *this=GhostTrack{};
        if(stageNumber<0 || stageNumber>=LevelCount) return;
        level=stageNumber;recording=true;
        priorPosition=Start;samples.push_back(quantize(Start));
    }
    bool sample(const Maze& game) {
        if(!recording || game.level!=level || (game.phase!=Phase::Run && game.phase!=Phase::Won)) return false;
        if(!std::isfinite(game.time) || game.time<0 || game.time*1000.f>float(MaxDurationMs)
            || !legalPoint(game.ball)) {discard();return false;}
        const auto now=static_cast<std::uint32_t>(std::lround(game.time*1000.f));
        if(now<priorMs) {discard();return false;}
        if(now==priorMs) {priorPosition=game.ball;return true;}
        // Interpolate sample points from consecutive real runner positions;
        // rendering at different frame rates cannot shift the ghost's clock.
        while(nextMs<=now){
            if(samples.size()>=MaxSamples){discard();return false;}
            const float f=float(nextMs-priorMs)/float(now-priorMs);
            samples.push_back(quantize(priorPosition+(game.ball-priorPosition)*f));
            nextMs+=IntervalMs;
        }
        priorMs=now;priorPosition=game.ball;
        return true;
    }
    bool finish(const Maze& game) {
        if(game.phase!=Phase::Won || game.level!=level || !sample(game) || !priorMs
            || (game.ball-Goal).length()>26.1f){discard();return false;}
        durationMilliseconds=priorMs;
        if(durationMilliseconds%IntervalMs!=0) samples.push_back(quantize(game.ball));
        else samples.back()=quantize(game.ball);
        recording=false;
        if(!valid()){discard();return false;}
        return true;
    }
    bool valid() const {
        if(recording || level<0 || level>=LevelCount || durationMilliseconds==0 || durationMilliseconds>MaxDurationMs
            || samples.size()!=std::size_t((durationMilliseconds+IntervalMs-1)/IntervalMs+1)
            || samples.size()>MaxSamples) return false;
        if((samples.front().point()-Start).length()>.1f || (samples.back().point()-Goal).length()>26.2f) return false;
        for(const Sample& p:samples) if(p.x>12000 || p.y>6000) return false;
        return true;
    }
    bool at(float seconds,Point& result) const {
        // Avoid re-validating the full sample list on each render frame.
        if(recording || samples.size()<2 || durationMilliseconds==0 || !std::isfinite(seconds) || seconds<0) return false;
        float ms=seconds*1000.f;
        if(ms>float(durationMilliseconds)+.51f) return false;
        ms=std::min(ms,float(durationMilliseconds));
        const auto n=std::min<std::size_t>(std::size_t(ms/float(IntervalMs)),samples.size()-2);
        const auto lo=std::uint32_t(n)*IntervalMs,hi=std::min(lo+IntervalMs,durationMilliseconds);
        if(hi<=lo) return false;
        const float f=std::clamp((ms-float(lo))/float(hi-lo),0.f,1.f);
        result=samples[n].point()+(samples[n+1].point()-samples[n].point())*f;
        return legalPoint(result);
    }
    std::vector<std::uint8_t> encode() const {
        if(!valid()) return {};
        std::vector<std::uint8_t> bytes;
        bytes.reserve(HeaderBytes+samples.size()*4+4);
        auto put=[&](std::uint32_t v,int countBytes){
            for(int n=0;n<countBytes;n++) bytes.push_back(static_cast<std::uint8_t>(v>>(n*8)));
        };
        put('T',1);put('S',1);put('G',1);put(1,1);
        put(static_cast<std::uint32_t>(level),1);put(durationMilliseconds,4);put(static_cast<std::uint32_t>(samples.size()),2);
        for(const auto& p:samples){put(p.x,2);put(p.y,2);}
        const std::uint32_t checksum=challengeChecksum(bytes.data(),bytes.size());put(checksum,4);
        return bytes;
    }
    bool decode(const std::uint8_t* data,std::size_t size) {
        if(!data || size<HeaderBytes+8+4 || size>HeaderBytes+MaxSamples*4+4
            || data[0]!='T' || data[1]!='S' || data[2]!='G' || data[3]!=1) return false;
        std::size_t cursor=4;
        auto get=[&](int countBytes){
            std::uint32_t v=0;
            for(int n=0;n<countBytes;n++) v|=std::uint32_t(data[cursor++])<<(n*8);
            return v;
        };
        GhostTrack parsed;
        parsed.level=int(get(1));parsed.durationMilliseconds=get(4);const auto countSamples=get(2);
        if(countSamples<2 || countSamples>MaxSamples || size!=HeaderBytes+countSamples*4u+4u) return false;
        parsed.samples.reserve(countSamples);
        for(std::uint32_t n=0;n<countSamples;n++)
            parsed.samples.push_back({static_cast<std::uint16_t>(get(2)),static_cast<std::uint16_t>(get(2))});
        if(get(4)!=challengeChecksum(data,size-4) || !parsed.valid()) return false;
        *this=std::move(parsed);return true;
    }
private:
    bool recording=false;
    std::uint32_t nextMs=IntervalMs,priorMs=0;
    Point priorPosition=Start;
    static bool legalPoint(Point p) {
        return std::isfinite(p.x) && std::isfinite(p.y) && p.x>=0 && p.x<=WorldWidth && p.y>=0 && p.y<=WorldHeight;
    }
    static Sample quantize(Point p){
        return {static_cast<std::uint16_t>(std::clamp(std::lround(p.x*10.f),0L,12000L)),
                static_cast<std::uint16_t>(std::clamp(std::lround(p.y*10.f),0L,6000L))};
    }
    void discard(){*this=GhostTrack{};}
};
}
