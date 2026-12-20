#include <cstdio>
#include "../Source/TiltShade/Maze.h"
#include <cassert>
using namespace Shade;
int main(){
    Maze m;
    m.reset(true);
    assert(m.phase==Phase::Build);
    m.place(0); m.place(1); m.place(3);
    assert(m.ready());
    m.ball={145,80}; assert(m.damage()==20);
    m.ball={240,80}; assert(m.damage()==0);
    m.place(0); assert(m.aim==1);
    m.place(1); assert(m.spin==-1);
    m.reset(true);
    m.place(4); assert(m.pad[1]==1);
    for(int i=0;i<120;i++) m.step({1,0},1.f/120);
    assert(m.ball.x<170);
    m.ball=m.board().pads[0]; m.velocity={}; m.health=.05f;
    m.step({},.008f); assert(m.phase==Phase::Lost);
    m.reset(false); m.selected=2; m.place(5);
    m.ball={490,215}; assert(m.damage()==0);
    m.ball={490,240}; assert(m.damage()==20);
    m.reset(true);
    for(Point target: {Point{140,340},Point{235,340},Point{235,65},Point{450,65},
                       Point{450,345},Point{670,345},Goal}){
        for(int i=0;i<600 && m.phase==Phase::Run;i++){
            Point delta=target-m.ball;
            Point control=delta*.05f-m.velocity*.009f;
            m.step(control*(1/std::max(1.f,control.length())),1.f/120);
            if(delta.length()<3 && m.velocity.length()<10) break;
        }
    }
    assert(m.phase==Phase::Won);
    Maze t;
    t.level=2;
    t.place(0);
    for(float x:{40.f,140.f}) {
        t.ball={x,80};
        assert(t.damage()==20);
    }
    t.place(0); assert(t.damage()==0);
    t.selected=1; t.place(1); t.place(6);
    t.ball={750,300};
    assert(t.damage()==35);
    t.time=2; assert(t.damage()==0);
    t.time=5; assert(t.damage()==35);
    t.phase=Phase::Paused; t.step({1,0},.01f);
    assert(t.time==5 && t.ball.x==750);
    for(int i=0;i<5;i++){
        Maze run;
        run.level=i;
        for(auto p:run.board().pads) for(auto wall:Levels[i].walls) if(wall.w) assert(!wall.contains(p));
        run.place(0); run.place(1); run.place(i%2?2:3);
        run.reset(true);
        float first=i%2?48:350,second=i%2?350:50;
        for(Point target:{Point{140,195},Point{140,first},Point{235,first},
                          Point{235,second},Point{440,second},Point{440,first},
                          Point{630,first},Point{630,60},Goal}){
            for(int n=0;n<600 && run.phase==Phase::Run;n++){
                Point d=target-run.ball;
                Point force=d*.05f-run.velocity*.009f;
                run.step(force*(1/std::max(1.f,force.length())),1.f/120);
                if(d.length()<3 && run.velocity.length()<10) break;
            }
        }
        printf("%d %f %f %f\n",i,run.ball.x,run.ball.y,run.health);
        assert(run.phase==Phase::Won);
    }
    static_assert(LevelCount==60);
    constexpr Point routes[][20]={
#include "Routes.inl"
    };
    static_assert(sizeof(routes)/sizeof(routes[0])==LevelCount-5);
    for(int i=5;i<LevelCount;i++){
        Maze setup;
        setup.level=i;
        auto& route=routes[i-5];
        auto& board=setup.board();
        for(int j=0;j<board.count+4;j++){
            Point p=board.pads[j];
            for(auto wall:board.walls) assert(!wall.contains(p));
            for(int k=0;k<j;k++) assert((p-board.pads[k]).length()>70);
            bool onRoute=false;
            for(Point target:route) if((p-target).length()<1) onRoute=true;
            if(!onRoute) setup.place(j);
        }
        assert(setup.ready());
        float best=0;
        do {
            for(int attempt=0;attempt<32 && best<30;attempt++){
                Maze run=setup;
                for(int k=0;k<board.count;k++){
                    int taps=run.type(k)==Tower::Floodlight?attempt/8:attempt;
                    for(int j=0;j<taps;j++) run.place(run.pad[k]);
                }
                run.reset(true);
                for(Point target:route){
                    if(!target.x) break;
                    for(int n=0;n<360 && run.phase==Phase::Run;n++){
                        Point d=target-run.ball;
                        Point force=d*.05f-run.velocity*.009f;
                        run.step(force*(1/std::max(1.f,force.length())),1.f/120);
                        if(d.length()<4 && run.velocity.length()<12) break;
                    }
                }
                if(run.phase==Phase::Won) best=std::max(best,run.health);
            }
        } while(best<20 && std::next_permutation(setup.pad,setup.pad+board.count));
        printf("%d %s %.1f HP\n",i+1,board.name,best);
        assert(best>0);
    }
}
