#define SHADE_DESIGN_SIM
#include "../Source/TiltShade/TowerDrag.h"
#include <cassert>
#include <cstdio>
using namespace Shade;
struct Route{Point points[72];int placement[MaxTowerTypes],settings[MaxTowerTypes];};
constexpr Route Routes[]={
#include "Routes.inl"
};
struct Case{int level;int good[MaxTowerTypes],goodAim[MaxTowerTypes],bad[MaxTowerTypes],badAim[MaxTowerTypes];};
constexpr Case Studies[]={
#include "NeedleRoutes.inl"
};
static float run(const Case& study,bool good){
    Maze game;game.level=study.level;
    const auto& board=game.board();
    assert(board.count<=MaxTowerTypes && board.padCount()==board.required+1);
    int needle=-1;
    for(int k=0;k<board.count;k++){
        int pad=good?study.good[k]:study.bad[k],aim=good?study.goodAim[k]:study.badAim[k];
        if(game.type(k)==Tower::Needle) needle=k;
        if(pad<0) continue;
        assert(game.installTower(k,pad));
        if(game.type(k)==Tower::Watchman) game.spin=aim?-1:1;
        if(game.type(k)==Tower::Twins) game.offset=aim;
        if(game.type(k)==Tower::Floodlight) game.floodAim=aim*2;
    }
    assert(needle>=0 && game.pad[needle]>=0 && game.ready());
    const float locked=game.angle(needle);
    game.place(game.pad[needle]);game.time=5;
    assert(game.angle(needle)==locked && game.fixedHeading(needle));
    assert(game.iconRotation(needle)==board.needleHeading*15.f);
    assert(game.iconFrame(needle)>=460 && game.iconFrame(needle)<500);
    game.reset(true);
    for(Point target:Routes[study.level].points){
        if(!target.x) break;
        for(int n=0;n<360 && game.phase==Phase::Run;n++){
            Point d=target-game.ball;
            if(d.length()<8 && game.velocity.length()<40) break;
            Point force=d*.05f-game.velocity*.013f;
            game.step(force*(1/std::max(1.f,force.length())),1.f/120);
        }
    }
    assert(!game.usedRamp && !game.usedPipe);
    if(good) assert(game.phase==Phase::Won);
    return game.phase==Phase::Won?game.health:0;
}
int main(){
    // Synthetic board isolates the exact cone, damage, range and wall occlusion.
    Level board{};
    board.count=3;board.required=2;board.inventory[0]=Tower::Needle;
    board.inventory[1]=Tower::Sentinel;board.inventory[2]=Tower::Beacon;
    board.pads[0]={300,300};board.pads[1]={400,300};board.pads[2]={650,300};
    Maze m;m.designBoard=&board;
    assert(m.installTower(0,0));
    assert(m.width(0)<m.width(1) && m.range(0)>m.range(1));
    assert(std::abs(m.width(0)*180/Pi-14)<.01f && m.range(0)==470);
    const auto atAngle=[&](float degrees,float range){
        const float a=degrees*Pi/180;
        m.ball=board.pads[0]+Point{std::cos(a),std::sin(a)}*range;
        return m.damage();
    };
    assert(atAngle(0,460)==55 && atAngle(6,100)==55 && atAngle(-6,100)==55);
    assert(atAngle(8,100)==0 && atAngle(-8,100)==0 && atAngle(180,100)==0 && atAngle(0,480)==0);
    board.walls[0]={500,240,16,120};
    assert(atAngle(0,250)==0 && atAngle(0,100)==55);
    board.needleHeading=6;m.time=20;
    assert(std::abs(m.angle(0)-Pi/2)<.0001f && m.iconRotation(0)==90);
    m.place(0);assert(std::abs(m.angle(0)-Pi/2)<.0001f);
    // Magnetic drag acquires outside the old 42-unit radius, holds against
    // small jitter, then switches when another valid target is clearly closer.
    Maze snap;snap.designBoard=&board;
    TowerDrag drag;
    drag.begin(snap,0,{-100,200},true);
    drag.update(snap,{245,300});assert(drag.target==0 && snap.pad[0]==-1);
    drag.update(snap,{230,300});assert(drag.target==0);
    drag.update(snap,{220,300});assert(drag.target==-1);
    drag.update(snap,{300,300});assert(drag.target==0);
    drag.update(snap,{354,300});assert(drag.target==0);
    drag.update(snap,{366,300});assert(drag.target==1);
    drag.release(snap);assert(snap.pad[0]==1);
    assert(snap.installTower(1,0));
    drag.begin(snap,2,{-100,200},true);drag.update(snap,{345,300});
    assert(drag.target==0 && drag.replacing==1);
    drag.release(snap);assert(snap.pad[1]==-1 && snap.pad[2]==0 && snap.ready());
    drag.begin(snap,0,board.pads[1],false);drag.update(snap,{650,300});
    assert(drag.target==2);drag.update(snap,{-20,300});assert(drag.target==-1);
    drag.release(snap);assert(snap.pad[0]==1);
    // Every selected campaign map has a full, no-upgrade Needle run and
    // a materially worse placement even with the other light angles optimized.
    int count=0,losing=0;
    for(const auto& study:Studies){
        const float favorable=run(study,true), unfavorable=run(study,false);
        assert(favorable>=25 && favorable-unfavorable>=23);
        ++count;losing+=unfavorable==0;
    }
    assert(count>=20);
    printf("Verified %d Needle placement studies; %d poor foundations failed.\n",count,losing);
}
