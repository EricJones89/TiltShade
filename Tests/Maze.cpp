#include <cstdio>
#include "../Source/TiltShade/TowerDrag.h"
#include <cassert>
using namespace Shade;
int main(){
    for(int level=0;level<LevelCount;level++){
        Maze game;
        game.level=level;
        TowerDrag drag;
        const auto& board=game.board();
        for(int i=0;i<board.count;i++){
            drag.begin(game,i,{100,430},true);
            drag.update(game,board.pads[i]);
            assert(drag.target==i && game.pad[i]==-1);
            drag.release(game);
            assert(game.pad[i]==i);
        }
        for(Point invalid:{board.pads[1],Point{-10,-10}}){
            drag.begin(game,0,board.pads[0],false);
            drag.update(game,invalid);
            drag.release(game);
            assert(game.pad[0]==0 && game.pad[1]==1);
        }
        drag.begin(game,0,board.pads[0],false);
        drag.update(game,board.pads[board.count]);
        drag.release(game);
        assert(game.pad[0]==board.count && game.spin==1);
        drag.begin(game,0,board.pads[board.count],false);
        drag.update(game,board.pads[board.count]+Point{3,4});
        drag.release(game);
        assert(board.sentinelHeading>=0 && board.sentinelHeading<8);
        for(int k=0;k<board.count;k++) if(game.type(k)==Tower::Sentinel){
            const float heading=game.angle(k);
            const int original=game.pad[k];
            game.place(original);
            drag.begin(game,k,board.pads[original],false);
            drag.update(game,board.pads[board.count+1]);
            drag.release(game);
            game.time=7;
            assert(game.pad[k]==board.count+1 && game.angle(k)==heading);
            assert(game.iconRotation(k)==board.sentinelHeading*45.f);
        }
        game.phase=Phase::Run;
        drag.begin(game,0,{100,430},true);
        assert(drag.tower==-1);
    }
    Maze icons;
    icons.level=50; // All six tower types in atlas order
    icons.time=1;
    assert(icons.iconFrame(1)==60);
    icons.spin=-1;
    assert(icons.iconFrame(1)==180);
    icons.floodAim=2; icons.offset=3;
    assert(icons.iconRotation(0)==icons.board().sentinelHeading*45.f && icons.iconRotation(3)==90);
    assert(icons.iconRotation(4)==135 && icons.iconRotation(2)==0);
    constexpr int starts[]={0,40,200,240,280,360,460};
    for(int tick=0;tick<800;tick++){
        icons.time=tick/20.f;
        for(int i=0;i<6;i++){
            int frame=icons.iconFrame(i);
            assert(frame>=starts[i] && frame<starts[i+1]);
        }
        assert((icons.iconFrame(5)<400)==icons.lit(5));
    }
    Maze m;
    m.reset(true);
    assert(m.phase==Phase::Build);
    m.place(0); m.place(1); m.place(2);
    assert(m.ready() && m.remaining()==0);
    Supplies stock;
    stock.finish(true,true);
    assert(stock.ramps==3 && stock.pipes==2 && !stock.nextRamp);
    stock.finish(false,false);
    assert(stock.ramps==3 && stock.pipes==3 && stock.nextRamp);
    m.equip(1,true,{0,0,true}); assert(m.ramp==-1);
    m.equip(1,true,stock); m.equip(2,false,stock);
    m.equip(2,false,stock); assert(m.pipe==-1);
    m.reset(true);
    m.equip(0,true,stock); assert(m.ramp==1);
    // Check the actual fixed beam rather than coordinates from an old maze.
    Maze lightCheck;
    lightCheck.place(0);
    const float lockedAngle=lightCheck.angle(0);
    const Point aimDir{std::cos(lockedAngle),std::sin(lockedAngle)};
    const Point lightOrigin=lightCheck.board().pads[0];
    lightCheck.ball=lightOrigin+aimDir*30;
    assert(lightCheck.damage()>0);
    lightCheck.ball=lightOrigin-aimDir*30;
    assert(lightCheck.damage()==0);
    m.ball=lightOrigin+aimDir*30;
    m.health=.05f;
    m.step({},.008f);
    assert(m.phase==Phase::Lost);
    Maze dynamics;
    dynamics.phase=Phase::Run;
    dynamics.step({1,0},.01f);
    assert(dynamics.velocity.x>13.f);
    dynamics.step({-1,0},.01f);
    assert(dynamics.velocity.x<0);
    m.reset(true);
    m.phase=Phase::Paused; m.step({1,0},.01f);
    assert(m.time==0 && m.ball.x==50);
    struct Route { int ramp,pipe; Point points[72]; };
    static_assert(LevelCount==60);
    static_assert(WorldWidth==1200 && WorldHeight==600);
    Maze twins;
    twins.level=2;
    twins.place(0);
    for(float sign:{-1.f,1.f}) {
        twins.ball=twins.board().pads[0]+Point{30*sign,0};
        assert(twins.damage()==20);
    }
    twins.place(0); assert(twins.damage()==0);
    twins.selected=1; twins.place(1); twins.place(2);
    assert(twins.lit(2));
    twins.time=2; assert(!twins.lit(2));
    twins.time=5; assert(twins.lit(2));
    constexpr Route routes[]={
#include "Routes.inl"
    };
    static_assert(sizeof(routes)/sizeof(routes[0])==LevelCount);
    for(int i=0;i<LevelCount;i++){
        Maze setup;
        setup.level=i;
        auto& route=routes[i].points;
        setup.equip(routes[i].ramp,true,stock);
        setup.equip(routes[i].pipe,false,stock);
        auto& board=setup.board();
        int routeLength=0,routeGates=0,wallCount=0;
        while(routeLength<72 && route[routeLength].x>0) ++routeLength;
        assert(routeLength>=23+i/10 && routeLength<=37+i/10);
        assert((route[0]-Start).length()<.01f && (route[routeLength-1]-Goal).length()<.01f);
        for(int j=1;j<routeLength;j++){
            assert(std::abs((route[j]-route[j-1]).length()-100.f)<.01f);
            const Point center=(route[j]+route[j-1])*.5f;
            for(auto socket:board.sites) if((socket.center()-center).length()<.01f) ++routeGates;
        }
        assert(routeGates==3);
        for(auto wall:board.walls) if(wall.w) ++wallCount;
        assert(wallCount>=29+3*(i/10) && wallCount<=64);
        for(int j=0;j<board.count+4;j++){
            Point p=board.pads[j];
            for(auto wall:board.walls) assert(!wall.contains(p));
            for(int k=0;k<j;k++) assert((p-board.pads[k]).length()>70);
            bool onRoute=false;
            for(Point target:route) if((p-target).length()<1) onRoute=true;
            if(!onRoute) setup.place(j);
        }
        assert(setup.ready());
        for(int site:{setup.ramp,setup.pipe}) for(float sign:{-1.f,1.f}) {
            Maze check=setup;
            check.reset(true);
            auto gate=board.sites[site];
            Point direction=gate.axis()*sign;
            check.ball=gate.center()-direction*25;
            check.velocity=direction*150;
            check.step(direction,1.f/120);
            assert(check.crossing==site);
            if(site==setup.pipe) assert(check.pulling());
            float peak=0;
            for(int tick=0;tick<115 && check.crossing>=0;tick++){
                check.step({},1.f/120);
                peak=std::max(peak,check.airHeight());
            }
            assert((peak>45)==(site==setup.ramp));
            if(site==setup.ramp){
                Maze slow=setup; slow.reset(true);
                slow.ball=gate.center()-direction*23.5f; slow.velocity=direction*35;
                slow.step(direction,1.f/120);
                assert(slow.airborne() && slow.launchHeight<peak && slow.crossingSeconds>=.55f && check.crossingSeconds>slow.crossingSeconds);
            }
            assert(check.crossing==-1);
            assert((check.ball-gate.center()-direction*24).length()<.01f);
            check.reset(true);
            assert(check.ramp==setup.ramp && check.pipe==setup.pipe);
        }
        for(bool supplied:{true,false}){
            Maze initial=setup;
            if(!supplied) setup.ramp=setup.pipe=-1;
            float best=0;
            {
                for(int attempt=0;attempt<32 && best<30;attempt++){
                    Maze run=setup;
                    for(int k=0;k<board.count;k++){
                        int taps=run.type(k)==Tower::Floodlight?attempt/8:attempt;
                        for(int j=0;j<taps;j++) run.place(run.pad[k]);
                    }
                    run.reset(true);
                    bool jumped=false, tunneled=false;
                    for(Point target:route){
                        if(!target.x) break;
                        for(int n=0;n<360 && run.phase==Phase::Run;n++){
                            Point d=target-run.ball;
                            Point force=d*.05f-run.velocity*.013f;
                            run.step(force*(1/std::max(1.f,force.length())),1.f/120);
                            jumped|=run.airborne();
                            tunneled|=run.sheltered();
                            if(run.sheltered() && !run.pulling()) assert(run.damage()==0);
                            if(d.length()<4 && run.velocity.length()<12) break;
                        }
                    }
                    if(run.phase==Phase::Won && jumped==supplied && tunneled==supplied && run.usedRamp==supplied && run.usedPipe==supplied) best=std::max(best,run.health);
                }
            }
            printf("%d %s %s %.1f HP\n",i+1,board.name,supplied?"equipped":"empty",best);
            assert(best>0);
            setup=initial;
        }
    }
}
