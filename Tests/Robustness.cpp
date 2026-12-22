#include "../Source/TiltShade/RunClock.h"
#include "../Source/TiltShade/TowerDrag.h"
#include "../Source/TiltShade/AddonDrag.h"
#include <cassert>
#include <limits>
#include <random>
#include <cstdio>
using namespace Shade;
static Maze simulate(float framesPerSecond){
    Maze m;
    m.phase=Phase::Run;
    RunClock clock;
    for(int n=0;n<int(framesPerSecond*2);n++) clock.advance(m,{1,.2f},1/framesPerSecond);
    return m;
}
int main(){
    const auto baseline=simulate(120);
    for(float fps:{30.f,60.f,90.f,144.f}){
        const auto run=simulate(fps);
        assert((run.ball-baseline.ball).length()<.05f && (run.velocity-baseline.velocity).length()<.05f);
        assert(std::abs(run.time-baseline.time)<.001f);
    }
    Maze game;game.phase=Phase::Run;RunClock clock;
    clock.advance(game,{1,0},1.f/60);
    Point old=game.ball;float before=game.time;
    clock.advance(game,{1,0},2.f);
    assert(game.phase==Phase::Paused && game.time==before && (old-game.ball).length()==0);
    clock.advance(game,{1,0},.1f);
    assert(game.time==before);
    game.phase=Phase::Run;clock.advance(game,{},1.f/120);
    assert(game.time>before);
    const float nan=std::numeric_limits<float>::quiet_NaN();
    game.step({nan,0},1.f/120);
    assert(std::isfinite(game.ball.x) && std::isfinite(game.velocity.x));
    before=game.time;game.step({},nan);game.step({},-1);
    assert(game.time==before);
    TiltInput input;
    assert(input.sample({.1f,.2f},true,.01f,1).length()==0);
    assert(input.sample({.101f,.201f},true,.01f,1).length()==0);
    for(int i=0;i<60;i++) input.sample({.35f,.2f},true,.01f,1);
    assert(input.filtered.x>.8f && input.filtered.length()<=1.00001f);
    assert(input.sample({nan,0},true,.01f,1).length()==0 && !input.calibrated);
    assert(input.sample({.4f,.2f},true,.01f,1).length()==0);
    assert(input.sample({.5f,.2f},false,.01f,1).length()==0);
    TiltInput gentle,fast;
    gentle.sample({},true,.01f,0);fast.sample({},true,.01f,2);
    for(int i=0;i<30;i++){
        gentle.sample({.1f,0},true,.01f,0);
        fast.sample({.1f,0},true,.01f,2);
    }
    assert(fast.filtered.x>gentle.filtered.x);
    // Stress all board placement, swap and motion paths with reproducible random inputs.
    std::mt19937 rng(20261222);
    int iterations=0;
    const Supplies stock;
    for(int level=0;level<LevelCount;level++){
        Maze maze;maze.level=level;
        for(int n=0;n<2000;n++){
            const int kind=int(rng()%7), k=int(rng()%9)-1,p=int(rng()%9)-1;
            Point drop{float(int(rng()%1500)-150),float(int(rng()%900)-150)};
            if(kind==0) maze.installTower(k,p,true);
            if(kind==1) maze.removeTower(k);
            if(kind==2) maze.placeAddon(drop,true,stock);
            if(kind==3) maze.placeAddon(drop,false,stock);
            if(kind==4) maze.removeAddon(rng()%2);
            if(kind==5) {
                TowerDrag drag;drag.begin(maze,k,{-150,200},true);
                drag.update(maze,drop);drag.release(maze);
            }
            if(kind==6) {
                maze.reset(maze.ready());
                for(int i=0;i<30;i++) maze.step({float(int(rng()%201)-100)/100,
                    float(int(rng()%201)-100)/100},1.f/120);
                assert(std::isfinite(maze.ball.x) && std::isfinite(maze.ball.y));
                assert(maze.ball.x>=0 && maze.ball.x<=WorldWidth && maze.ball.y>=0 && maze.ball.y<=WorldHeight);
                maze.reset(false);
            }
            assert(maze.remaining()>=0);
            for(int i=0;i<maze.board().count;i++) if(maze.pad[i]>=0){
                assert(maze.pad[i]<maze.board().padCount());
                for(int j=0;j<i;j++) assert(maze.pad[i]!=maze.pad[j]);
            }
            Crossing site{};
            assert(!maze.addonCandidate({nan,0},true,site));
            assert(!maze.addonCandidate(Start,true,site) && !maze.addonCandidate(Goal,false,site));
            ++iterations;
        }
    }
    printf("Validated %d randomized game-state operations on all %d boards\n",iterations,LevelCount);
}
