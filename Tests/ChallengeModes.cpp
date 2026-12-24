#include "../Source/TiltShade/ChallengeModes.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <queue>

using namespace Shade;
namespace {
struct Route {Point points[72];int placement[MaxTowerTypes],settings[MaxTowerTypes];};
constexpr Route Routes[]={
#include "Routes.inl"
};

void placeReference(Maze& game) {
    const auto& route=Routes[game.level];
    for(int k=0;k<game.board().count;k++){
        const int foundation=route.placement[k],aim=route.settings[k];
        if(foundation<0) continue;
        assert(game.installTower(k,foundation));
        if(game.type(k)==Tower::Watchman) game.spin=aim?-1:1;
        if(game.type(k)==Tower::Twins) game.offset=aim;
        if(game.type(k)==Tower::Floodlight) game.floodAim=aim*2;
    }
    assert(game.ready());
}
void runReference(Maze& game,GhostTrack* track=nullptr) {
    if(track) track->begin(game.level);
    int ticks=0;
    for(Point target:Routes[game.level].points){
        if(!target.x) break;
        for(int n=0;n<360 && game.phase==Phase::Run;n++){
            Point d=target-game.ball;
            if(d.length()<8 && game.velocity.length()<40) break;
            Point force=d*.05f-game.velocity*.013f;
            game.step(force*(1/std::max(1.f,force.length())),1.f/120);
            // Simulate a 40 FPS render callback recording after fixed physics.
            if(track && (++ticks%3==0 || game.phase==Phase::Won)) assert(track->sample(game));
        }
    }
    assert(game.phase==Phase::Won);
    assert(!game.usedRamp && !game.usedPipe);
    if(track) assert(track->finish(game));
}
void checkCode() {
    ChallengeCode decoded;
    for(int level=0;level<LevelCount;level++)
        for(bool hard:{false,true}) {
            const auto code=ChallengeCode::encode(level,0x1a2b3c4du,23456,hard);
            assert(code.size()==32 && ChallengeCode::decode(code,decoded));
            assert(decoded.stage==level && decoded.seed==0x1a2b3c4du && decoded.targetMilliseconds==23456 && decoded.hard==hard);
            for(std::size_t n=4;n<code.size();n++){
                auto corrupt=code;corrupt[n]=code[n]=='0'?'1':'0';
                assert(!ChallengeCode::decode(corrupt,decoded));
            }
            assert(!ChallengeCode::decode(code.substr(0,code.size()-1),decoded));
            assert(!ChallengeCode::decode(code+"0",decoded));
        }
    assert(ChallengeCode::encode(-1,0,1).empty());
    assert(ChallengeCode::encode(LevelCount,0,1).empty());
    assert(ChallengeCode::encode(0,0,ChallengeMaxMilliseconds+1).empty());
    assert(ChallengeCode::encode(1,0,1,true,true).empty());
    const auto rescueCode=ChallengeCode::encode(1,44,0,false,true);
    assert(ChallengeCode::decode(rescueCode,decoded) && decoded.rescue && !decoded.hard);
    assert(!ChallengeCode::decode("TS1-FFFFFFFFFFFFFFFFFFFFFFFFFFFF",decoded));
    // Failed imports must not overwrite the current session.
    ChallengeSession active;active.hard(12);
    assert(!active.shared("invalid") && active.kind==ChallengeKind::Hard && active.stage()==12);
    assert(!active.shared(rescueCode)); // arbitrary edited rescue seed isn't a verified board
    ChallengeSession verified;verified.rescue(1);
    assert(active.shared(verified.code()) && active.kind==ChallengeKind::Shared && active.rescueRules && active.stage()==1);
}
void checkDaily() {
    ChallengeSession a,b;
    a.daily(86400*100);b.daily(86400*100+86399);
    assert(a.stage()==b.stage() && a.seed==b.seed && a.period==100);
    b.daily(86400*101);assert(a.seed!=b.seed && b.period==101);
    // Cover every stage selected by the daily seed mechanism and confirm
    // that every challenge is a real gear-free maze, not a simulated award.
    std::array<bool,LevelCount> seen{};
    int played=0;
    for(int day=0;day<4096 && played<LevelCount;day++){
        a.daily(std::int64_t(day)*86400);
        if(seen[a.stage()]) continue;
        seen[a.stage()]=true;++played;
        Maze game;
        a.prepare(game);
        assert(a.gearFree() && game.level==a.stage() && game.health==100);
        assert(!game.placeAddon({300,350},true,{3,3,true}));
        placeReference(game);a.beginRun(game);
        assert(game.phase==Phase::Run);
        runReference(game);
        assert(a.finishStage(game)==ChallengeResult::Complete && a.finished && a.success);
        assert(a.finishStage(game)==ChallengeResult::Invalid);
        ChallengeCode code;
        assert(ChallengeCode::decode(a.code(),code) && code.stage==game.level && code.targetMilliseconds>0);
    }
    assert(played==LevelCount);
}
void checkWeekly() {
    ChallengeSession a,b;
    a.weekly(86400*4);b.weekly(86400*10+86399);
    assert(a.stages==b.stages && a.period==b.period && a.count==5);
    b.weekly(86400*11);assert(a.period!=b.period);
    // Every stage of several complete gauntlets is played through original
    // physics with the same health bank. No healing between boards.
    for(int week=0;week<24;week++){
        a.weekly(std::int64_t(week)*7*86400+4*86400);
        Maze game;
        float priorHealth=100,priorSeconds=0;
        for(int stageIndex=0;stageIndex<a.count;stageIndex++) {
            a.prepare(game);
            assert(a.index==stageIndex && game.level==a.stages[stageIndex]);
            assert(stageIndex<4 ? game.level/10==stageIndex:game.level>=40);
            assert(game.health==priorHealth);
            placeReference(game);a.beginRun(game);
            assert(game.health==priorHealth);
            runReference(game);
            const auto result=a.finishStage(game);
            assert(result==(stageIndex==a.count-1?ChallengeResult::Complete:ChallengeResult::Continue));
            assert(a.health<=priorHealth && a.health>0 && a.totalSeconds>priorSeconds);
            priorHealth=a.health;priorSeconds=a.totalSeconds;
        }
        assert(a.finished && a.success && a.health>=24.f && a.totalSeconds>0);
        a.restart(game);assert(!a.finished && a.index==0 && a.health==100 && a.totalSeconds==0);
        assert(game.phase==Phase::Build && game.level==a.stages[0]);
    }
    // A death ends the entire gauntlet; Restart starts with stage one and
    // 100 HP, not by replenishing an individual stage.
    Maze losing;
    a.prepare(losing);losing.health=0;losing.time=2;losing.phase=Phase::Lost;
    assert(a.finishStage(losing)==ChallengeResult::Failed && a.finished && !a.success);
    a.restart(losing);assert(a.index==0 && losing.health==100);
}
void checkHard() {
    // Each seeded hard replay keeps a route without optional equipment.
    // The baseline fixtures are actual placement/tilt sequences, not
    // bypasses of the new damage, floor or gate logic.
    for(int level=0;level<LevelCount;level++){
        ChallengeSession session;
        session.hard(level);
        Maze game; session.prepare(game); placeReference(game); session.beginRun(game);
        runReference(game);
        assert(session.finishStage(game)==ChallengeResult::Complete && session.success);
        ChallengeCode info;
        assert(ChallengeCode::decode(session.code(),info) && info.hard && info.stage==level);
        ChallengeSession other;
        assert(other.shared(session.code()) && other.stage()==session.stage() && other.seed==session.seed);
        Maze same;other.prepare(same);
        assert(same.featureCount==game.featureCount && same.hardMode);
        for(int i=0;i<same.featureCount;i++)
            assert(same.features[i].kind==game.features[i].kind
                && (same.features[i].center()-game.features[i].center()).length()<.01f);
    }
}
// Build a conservative cell-centre path through actual thick wall and
// tower-base geometry, with exact off-grid pressure-plate / rescue endpoints.
// Dynamic floor and beam systems are still evaluated by Maze::step.
Point cellAt(int cell){return {50.f+100.f*(cell%12),50.f+100.f*(cell/12)};}
bool clearSegment(const Maze& game,Point from,Point to) {
    Point dir=to-from;const float length=dir.length();
    if(length<.001f) return true;
    dir=dir*(1.f/length);
    for(auto wall:game.board().walls)
        if(wall.w && clipRay(from,dir,length+1.f,inflate(wall,10))<length+.01f) return false;
    for(int installed:game.pad) if(installed>=0){
        const auto pad=game.board().pads[installed];
        const float closest=std::clamp(Maze::dot(pad-from,dir),0.f,length);
        if((from+dir*closest-pad).length()<25) return false;
    }
    return true;
}
std::vector<Point> routeBetween(const Maze& game,Point from,Point to) {
    constexpr int origin=72,destination=73;
    std::array<int,74> parent;parent.fill(-1);
    std::queue<int> open;open.push(origin);parent[origin]=origin;
    auto coord=[&](int node){return node==origin?from:node==destination?to:cellAt(node);};
    while(!open.empty()){
        const int current=open.front();open.pop();
        if(current==destination) break;
        for(int n=0;n<74;n++){
            if(parent[n]>=0) continue;
            const auto a=coord(current),b=coord(n);
            const float length=(a-b).length();
            if(length>142 || (current<72 && n<72 && length>101) || !clearSegment(game,a,b)) continue;
            parent[n]=current;open.push(n);
        }
    }
    std::vector<Point> path;
    if(parent[destination]<0) return path;
    for(int n=destination;n!=origin;n=parent[n]) path.push_back(coord(n));
    std::reverse(path.begin(),path.end());return path;
}
void checkRescue() {
    for(int level=0;level<LevelCount;level++){
        ChallengeSession session;
        session.rescue(level);
        Maze game;session.prepare(game);placeReference(game);
        assert(game.rescueMode);
        int pickup=-1;
        for(int i=0;i<game.featureCount;i++)
            if(game.features[i].kind==FeatureKind::Rescue) pickup=i;
        assert(pickup>=0);
        const auto rescuePos=game.features[pickup].center();
        const int plate=game.features[pickup].link;
        const auto switchPos=plate>=0?game.features[plate].center():Start;
        std::vector<Point> route;
        for(auto endpoints:{std::pair{Start,switchPos},std::pair{switchPos,rescuePos},std::pair{rescuePos,Goal}}){
            auto segment=routeBetween(game,endpoints.first,endpoints.second);
            assert(!segment.empty());
            route.insert(route.end(),segment.begin(),segment.end());
        }
        session.beginRun(game);
        for(Point target:route) for(int n=0;n<600 && game.phase==Phase::Run;n++){
            Point d=target-game.ball;
            if(d.length()<8 && game.velocity.length()<40) break;
            Point force=d*.05f-game.velocity*.013f;
            game.step(force*(1/std::max(1.f,force.length())),1.f/120);
        }
        if(game.phase!=Phase::Won)
            std::fprintf(stderr,"Rescue stage %d failed (hp %.1f, time %.1f, pickup %d)\n",level+1,game.health,game.time,int(game.rescueCollected));
        assert(game.rescueCollected && game.phase==Phase::Won);
        assert(session.finishStage(game)==ChallengeResult::Complete);
        assert(!game.usedRamp && !game.usedPipe && !game.usedRebound && !game.usedBlackout);
        ChallengeCode info;
        assert(ChallengeCode::decode(session.code(),info) && info.rescue && info.stage==level);
    }
}
void checkShared() {
    ChallengeSession session;
    assert(session.shared(ChallengeCode::encode(0,1234,60000)));
    Maze game;session.prepare(game);placeReference(game);session.beginRun(game);runReference(game);
    assert(session.finishStage(game)==ChallengeResult::Complete);
    assert(session.shared(ChallengeCode::encode(0,1234,10)));
    session.prepare(game);placeReference(game);session.beginRun(game);runReference(game);
    assert(session.finishStage(game)==ChallengeResult::Failed);
    session.hard(17);
    session.prepare(game);
    assert(game.level==17 && game.hardMode && game.challengeSeed==session.seed);
    session.rescue(2);session.prepare(game);assert(game.level==2 && game.rescueMode);
}
void checkGhost() {
    Maze game;game.level=5;placeReference(game);game.reset(true);
    GhostTrack ghost;
    runReference(game,&ghost);
    assert(ghost.valid() && ghost.durationMilliseconds>10000 && ghost.level==5);
    Point atStart{},atFinish{},inside{};
    assert(ghost.at(0,atStart) && (atStart-Start).length()<.1f);
    assert(ghost.at(game.time,atFinish) && (atFinish-Goal).length()<26.2f);
    assert(ghost.at(2.123f,inside) && (inside-Start).length()>20);
    assert(!ghost.at(-1,inside) && !ghost.at(game.time+1,inside));
    assert(!ghost.at(std::numeric_limits<float>::quiet_NaN(),inside));
    const auto data=ghost.encode();
    assert(data.size()==GhostTrack::HeaderBytes+ghost.samples.size()*4+4);
    GhostTrack loaded;
    assert(loaded.decode(data.data(),data.size()) && loaded.level==5 && loaded.durationMilliseconds==ghost.durationMilliseconds);
    Point before{},after{};
    for(float t=0;t<game.time;t+=.137f) {
        assert(ghost.at(t,before) && loaded.at(t,after) && (before-after).length()<.001f);
    }
    for(std::size_t n=0;n<data.size();n++){
        auto corrupt=data;corrupt[n]^=1;
        assert(!loaded.decode(corrupt.data(),corrupt.size()));
        assert(loaded.valid());
    }
    assert(!loaded.decode(data.data(),data.size()-1));
    assert(!loaded.decode(nullptr,0));
    GhostTrack abandoned;abandoned.begin(1);
    Maze invalid;invalid.level=1;invalid.phase=Phase::Run;
    invalid.time=1;invalid.ball={1201,0};
    assert(!abandoned.sample(invalid) && !abandoned.valid() && abandoned.encode().empty());
}
}
int main(){
    checkCode();checkDaily();checkWeekly();checkHard();checkRescue();checkShared();checkGhost();
    std::puts("Validated daily 60/60, hard 60/60, rescue 60/60, 24 gear-free five-stage shared-health gauntlets, share codes and a full-race serialized ghost.");
}
