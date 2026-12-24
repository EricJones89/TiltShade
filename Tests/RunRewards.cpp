#define SHADE_DESIGN_SIM
#include "../Source/TiltShade/RunRewards.h"
#include "../Source/TiltShade/RunClock.h"
#include <cassert>
#include <cstdio>
using namespace Shade;

struct Route { Point points[72]; int placement[MaxTowerTypes], settings[MaxTowerTypes]; };
constexpr Route routes[]={
#include "Routes.inl"
};
struct Branch { int at,count; Point points[2]; };
constexpr Branch pickupRoutes[][3]={
#include "RewardRoutes.inl"
};
static_assert(sizeof(pickupRoutes)/sizeof(pickupRoutes[0])==LevelCount);

Maze setup(int level){
    Maze g;
    g.level=level;
    for(int k=0;k<g.board().count;k++){
        const int p=routes[level].placement[k],a=routes[level].settings[k];
        if(p<0) continue;
        g.selected=k;g.place(p);
        if(g.type(k)==Tower::Watchman) g.spin=a?-1:1;
        if(g.type(k)==Tower::Twins) g.offset=a;
        if(g.type(k)==Tower::Floodlight) g.floodAim=a*2;
    }
    assert(g.ready());
    g.reset(true);
    return g;
}
void update(Maze& g,RunRewards& r,Point tilt){
    constexpr float dt=1.f/120;
    g.step(tilt,dt); r.tick(g,dt);
}
bool move(Maze& g,RunRewards& r,Point target){
    for(int n=0;n<360 && g.phase==Phase::Run;n++){
        const Point d=target-g.ball;
        if(d.length()<8 && g.velocity.length()<40)return true;
        const Point force=d*.05f-g.velocity*.013f;
        update(g,r,force*(1/std::max(1.f,force.length())));
    }
    return g.phase==Phase::Won;
}
struct Result { float hp,time; int score,collected,near,secret; unsigned medals; };
Result play(Maze& game,RunRewards& rewards,bool collect){
    const int level=game.level;
    rewards.reset(game);
    const auto& route=routes[level].points;
    assert(rewards.cellCount==CampaignRewards[level].count);
    for(int k=0;k<rewards.cellCount;k++) {
        assert(rewards.cells[k].revealed!=rewards.cells[k].secret);
        assert(!rewards.cells[k].taken);
        const Point pos=rewards.cells[k].pos;
        const auto& branch=pickupRoutes[level][k];
        assert(branch.count>0 && (branch.points[branch.count-1]-pos).length()<.1f);
        for(int j=0;j<branch.count;j++){
            const int cell=int(branch.points[j].x/100)+12*int(branch.points[j].y/100);
            assert((RewardRouteMask[level][cell/64]>>(cell%64))&1u);
        }
        for(Box wall:game.board().walls)
            if(wall.w) assert((!Box{wall.x-20,wall.y-20,wall.w+40,wall.h+40}.contains(pos)));
        for(int j=0;j<game.board().padCount();j++) assert((pos-game.board().pads[j]).length()>=27);
    }
    for(int i=0;i<72 && route[i].x>0 && game.phase==Phase::Run;i++){
        assert(move(game,rewards,route[i]));
        if(!collect)continue;
        for(const auto& branch:pickupRoutes[level]) if(branch.at==i){
            for(int k=0;k<branch.count;k++) assert(move(game,rewards,branch.points[k]));
            for(int k=branch.count-2;k>=0;k--) assert(move(game,rewards,branch.points[k]));
            assert(move(game,rewards,route[i]));
        }
    }
    assert(game.phase==Phase::Won);
    assert(!game.usedRamp&&!game.usedPipe);
    const unsigned medals=rewards.medalMask(game);
    assert(bool(medals&RunRewards::HealthMedal)==(game.health>=100));
    assert(bool(medals&RunRewards::CollectorMedal)==collect);
    if(collect) assert(rewards.collected==rewards.cellCount);
    else assert(rewards.collected==0 && (medals&RunRewards::SpeedMedal));
    const int savedScore=rewards.score;
    rewards.tick(game,1.f/120);
    assert(rewards.score==savedScore);
    return {game.health,game.time,rewards.score,rewards.collected,rewards.nearMisses,int(rewards.secretFound),medals};
}
int main(){
    int allCells=0, secretRooms=0, nearMisses=0,advancedCells=0;
    Result mooringBase{},mooringCollect{},slipwayBase{},slipwayCollect{};
    for(int level=0;level<LevelCount;level++){
        Maze ordinary=setup(level),detour=ordinary;
        RunRewards r1,r2;
        const Result a=play(ordinary,r1,false),b=play(detour,r2,true);
        assert(a.score>0 && b.score>a.score);
        assert(b.hp>15 && b.time>a.time+.1f);
        allCells+=b.collected;secretRooms+=b.secret;nearMisses+=b.near;
        if(level==5){mooringBase=a;mooringCollect=b;}
        if(level==7){slipwayBase=a;slipwayCollect=b;}
        if(CampaignRewards[level].secretMask)assert(b.secret);
        r2.reset(detour);
        assert(r2.score==0&&r2.collected==0&&r2.tricks==0&&r2.nearMisses==0
            && r2.shadowStreak==0 && !r2.secretFound);
        // The default game now enables advanced environment mechanics. A
        // medal target and every pickup branch must still be reachable in
        // that exact mode, with no purchased or optional gear.
        Maze advanced=setup(level);
        advanced.configureMechanics(true,false,false);
        advanced.reset(true);
        Maze advancedDetour=advanced;
        RunRewards advancedNormalRewards,advancedDetourRewards;
        const auto advancedBase=play(advanced,advancedNormalRewards,false);
        const auto advancedFull=play(advancedDetour,advancedDetourRewards,true);
        assert(advancedBase.hp>15 && advancedFull.hp>15);
        assert(advancedBase.medals&RunRewards::SpeedMedal);
        assert(advancedFull.medals&RunRewards::CollectorMedal);
        advancedCells+=advancedFull.collected;
    }
    assert(allCells>=100&&secretRooms>=40&&advancedCells==allCells);
    assert(mooringCollect.hp==mooringBase.hp);
    assert(slipwayBase.hp-slipwayCollect.hp>=10 && slipwayCollect.hp>20);
    // Confirm a viable alternative Slipway placement makes the optional cell
    // safer, without forcing gear. Enumerate the actual small placement space.
    bool alternative=false;
    float alternateBaseHp=0,alternateDetourHp=0;
    for(bool advancedMode:{false,true}) {
        alternative=false;
        for(int first=0;first<5 && !alternative;first++) for(int second=first+1;second<5 && !alternative;second++){
            for(int p=0;p<3&&!alternative;p++) for(int q=0;q<3&&!alternative;q++){
                if(p==q) continue;
                for(int spin:{-1,1}) for(int flood=0;flood<8;flood+=2) for(int offset=0;offset<4;offset++){
                    if(alternative)break;
                    Maze g;g.level=7;g.pad[first]=p;g.pad[second]=q;g.floodAim=flood;g.spin=spin;g.offset=offset;
                    g.configureMechanics(advancedMode,false,false);g.reset(true);
                    Maze baseline=g;
                    RunRewards r;r.reset(g);
                    const auto& route=routes[7].points;
                    for(int i=0;i<72&&route[i].x>0&&g.phase==Phase::Run;i++){
                        if(!move(g,r,route[i]))break;
                        if(i==pickupRoutes[7][0].at){
                            for(Point pos:pickupRoutes[7][0].points) if(!move(g,r,pos))break;
                            if(!move(g,r,pickupRoutes[7][0].points[0]))break;
                            if(!move(g,r,route[i]))break;
                        }
                    }
                    if(g.phase==Phase::Won && r.collected==1 && g.health>slipwayCollect.hp+20){
                        RunRewards baseRewards;baseRewards.reset(baseline);
                        for(Point pos:route) {
                            if(pos.x<=0 || baseline.phase!=Phase::Run || !move(baseline,baseRewards,pos))break;
                        }
                        if(baseline.phase==Phase::Won && baseline.health>15 && baseline.health-g.health<slipwayBase.hp-slipwayCollect.hp-10){
                            alternative=true;alternateBaseHp=baseline.health;alternateDetourHp=g.health;
                        }
                    }
                }
            }
        }
        assert(alternative);
    }

    // Open synthetic board isolates beam geometry and the skill counters.
    Level open{{Tower::Sentinel},{}, "Rewards test",1,{{300,300}},0,1,0};
    Maze m;
    m.designBoard=&open;
    m.pad[0]=0;
    m.reset(true);
    RunRewards rewards;
    rewards.reset(m);
    assert(rewards.cellCount>0 && rewards.speedTarget>0);
    m.ball={408,353};m.velocity={-245,0};
    rewards.reset(m);
    for(int i=0;i<100;i++)update(m,rewards,{-1,0});
    assert(m.health>=100 && rewards.nearMisses==1);
    const int priorMisses=rewards.nearMisses;
    m.ball={408,353};m.velocity={-245,0};
    for(int i=0;i<100;i++)update(m,rewards,{-1,0});
    assert(rewards.nearMisses==priorMisses); // same small patch cannot farm awards
    m.pad[0]=-1;
    m.ball=Start;m.velocity={};m.time=0;
    rewards.reset(m);
    for(int i=0;i<100;i++)update(m,rewards,{});
    assert(rewards.score==0 && rewards.shadowStreak==0);
    for(int i=0;i<395;i++)update(m,rewards,{1,0});
    assert(rewards.shadowStreak>3 && rewards.multiplier()>=2 && rewards.score>0);
    // Waiting eventually breaks the streak and awards no passive points.
    for(int i=0;i<180;i++)update(m,rewards,{});
    assert(rewards.shadowStreak==0 && rewards.multiplier()==1);
    const int idleScore=rewards.score;
    for(int i=0;i<1200;i++)update(m,rewards,{});
    assert(rewards.score==idleScore);
    // Taking damage cancels the current streak and cannot reward a near miss.
    m.pad[0]=0;m.ball={340,300};m.velocity={50,0};
    const int num=rewards.nearMisses;
    for(int i=0;i<30;i++)update(m,rewards,{1,0});
    assert(m.health<100 && rewards.shadowStreak==0 && rewards.nearMisses==num);
    // Crossing the same ramp repeatedly cannot farm trick points. The high
    // speed flight awards a real trick when the marble lands cleanly.
    m.pad[0]=-1;m.phase=Phase::Build;
    assert(m.placeAddon({550,450},true,{3,3,true}));
    m.phase=Phase::Run;m.time=0;m.health=100;
    m.ball=m.rampSite.center()-m.rampSite.axis()*23.5f;
    m.velocity=m.rampSite.axis()*300;
    rewards.reset(m);
    for(int i=0;i<110;i++)update(m,rewards,m.rampSite.axis());
    assert(rewards.tricks==1 && m.usedRamp);
    m.ball=m.rampSite.center()-m.rampSite.axis()*23.5f;
    m.velocity=m.rampSite.axis()*300;
    for(int i=0;i<110;i++) update(m,rewards,m.rampSite.axis());
    assert(rewards.tricks==1);
    // Rewards are clocked by physics, not render refresh or redraw frequency.
    const auto clocked=[&](int hz){
        Maze g;g.designBoard=&open;g.phase=Phase::Run;
        RunRewards r;r.reset(g);RunClock clock;
        for(Point force:{Point{1,0},Point{0,1},Point{-1,0},Point{0,-1}})
            for(int frame=0;frame<hz;frame++)clock.advance(g,force,1.f/hz,[&](const Maze& sim,float dt){r.tick(sim,dt);});
        return r;
    };
    const auto at30=clocked(30),at60=clocked(60),at120=clocked(120);
    assert(at30.score==at60.score && at30.score==at120.score);
    assert(at30.collected==at60.collected && at30.collected==at120.collected);
    assert(std::abs(at30.bestShadowStreak-at120.bestShadowStreak)<.01f);
    printf("Classic + advanced: 120 base and 120 full-collection clears, %d cells, %d secret caches, %d near misses; Mooring %.1fs detour %.0f HP, Slipway %.1fs detour %.0f HP (alternate %.0f -> %.0f HP).\n",
        allCells,secretRooms,nearMisses,mooringCollect.time-mooringBase.time,mooringCollect.hp,
        slipwayCollect.time-slipwayBase.time,slipwayCollect.hp,alternateBaseHp,alternateDetourHp);
}
