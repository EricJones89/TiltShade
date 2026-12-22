// Offline campaign designer: run the game's rolling controller, evaluate every
// distinct loadout and empty foundation on each proposed board, then rank it.
#define SHADE_DESIGN_SIM
#include "../Source/TiltShade/Maze.h"
#include <iostream>
#include <vector>
#include <array>
#include <limits>
#include <functional>
using namespace Shade;
struct Sample { Point ball; float time; };
int main(){
    int stage,id;
    while(std::cin>>stage>>id){
        Level board{};
        int walls,routeCount;
        std::cin>>board.count>>board.required>>board.sentinelHeading>>walls>>routeCount;
        for(int k=0;k<board.count;k++){int kind;std::cin>>kind;board.inventory[k]=Tower(kind);}
        for(int k=0;k<board.padCount();k++) std::cin>>board.pads[k].x>>board.pads[k].y;
        for(int k=0;k<walls;k++) std::cin>>board.walls[k].x>>board.walls[k].y>>board.walls[k].w>>board.walls[k].h;
        std::vector<Point> route(routeCount);
        for(auto& target:route) std::cin>>target.x>>target.y;
        Maze run; run.level=stage; run.designBoard=&board; run.phase=Phase::Run;
        std::vector<Sample> samples; int tick=0;
        // Trace a plausible tilt controller at real physics timestep, with
        // no stopping in exposed streets. Sample every fourth tick for scoring.
        for(Point target:route){
            for(int n=0;n<360 && run.phase==Phase::Run;n++){
                Point d=target-run.ball;
                if(d.length()<8 && run.velocity.length()<40) break;
                Point force=d*.05f-run.velocity*.013f;
                run.step(force*(1/std::max(1.f,force.length())),1.f/120);
                if(++tick%4==0) samples.push_back({run.ball,run.time});
            }
        }
        if(run.phase!=Phase::Won){std::cout<<stage<<" "<<id<<" invalid\n";continue;}
        // Damage is additive. Evaluate each tower at every foundation with
        // all available starting directions, then enumerate combinations.
        float costs[6][6]{};
        int aims[6][6]{};
        Maze probe; probe.level=stage; probe.designBoard=&board;
        for(int k=0;k<board.count;k++){
            int configs=1;
            if(probe.type(k)==Tower::Watchman) configs=2;
            if(probe.type(k)==Tower::Twins || probe.type(k)==Tower::Floodlight) configs=4;
            for(int p=0;p<board.padCount();p++){
                probe.pad[k]=p;
                costs[k][p]=1e6;
                for(int a=0;a<configs;a++){
                    probe.spin=a?-1:1; probe.offset=a; probe.floodAim=a*2;
                    float cost=0;
                    for(auto sample:samples){
                        probe.ball=sample.ball; probe.time=sample.time;
                        cost+=probe.damage()/30.f;
                        if(cost>250) break;
                    }
                    if(cost<costs[k][p]){costs[k][p]=cost;aims[k][p]=a;}
                }
                probe.pad[k]=-1;
            }
        }
        int assignment[6], best[6]{}, worst[6]{};
        float low=1e6, high=0; int wins=0, total=0;
        unsigned winningTypes=0, winningSkipped=0;
        int bestAim[6]{}, worstAim[6]{}, winsByEmpty[6]{};
        float emptyCost[6]; std::fill(emptyCost,emptyCost+6,1e6f);
        int emptyChoice[6][6]{}, emptyAim[6][6]{};
        float towerCost[6]; std::fill(towerCost,towerCost+6,1e6f);
        int towerChoice[6][6]{}, towerAim[6][6]{};
        std::function<void(int,int,unsigned,float)> visit=[&](int k,int used,unsigned mask,float cost){
            if(k==board.count){
                if(used!=board.required) return;
                ++total;
                if(cost<100){++wins; winningSkipped|=((1u<<board.padCount())-1)^mask;
                    for(int i=0;i<board.count;i++) if(assignment[i]>=0){
                        winningTypes|=1u<<i;
                        if(cost<towerCost[i]){
                            towerCost[i]=cost;
                            for(int t=0;t<board.count;t++){
                                towerChoice[i][t]=assignment[t];
                                towerAim[i][t]=assignment[t]<0?0:aims[t][assignment[t]];
                            }
                        }
                    }
                    for(int i=0;i<board.padCount();i++) if(!(mask&(1u<<i))) {
                        ++winsByEmpty[i];
                        if(cost<emptyCost[i]) {
                            emptyCost[i]=cost;
                            for(int t=0;t<board.count;t++){
                                emptyChoice[i][t]=assignment[t];
                                emptyAim[i][t]=assignment[t]<0?0:aims[t][assignment[t]];
                            }
                        }
                    }
                }
                if(cost<low){low=cost;for(int i=0;i<board.count;i++){best[i]=assignment[i];bestAim[i]=assignment[i]<0?0:aims[i][assignment[i]];}}
                if(cost>high){high=cost;for(int i=0;i<board.count;i++){worst[i]=assignment[i];worstAim[i]=assignment[i]<0?0:aims[i][assignment[i]];}}
                return;
            }
            if(used+board.count-k>board.required){assignment[k]=-1;visit(k+1,used,mask,cost);}
            if(used==board.required) return;
            for(int p=0;p<board.padCount();p++)if(!(mask&(1u<<p))){
                assignment[k]=p;visit(k+1,used+1,mask|(1u<<p),cost+costs[k][p]);
            }
        };
        visit(0,0,0,0);
        auto validate=[&](const int pads[],const int settings[],bool optimized){
            Maze game; game.level=stage; game.designBoard=&board;
            for(int k=0;k<board.count;k++) if(pads[k]>=0){
                game.pad[k]=pads[k];
                if(optimized){
                    if(game.type(k)==Tower::Watchman)game.spin=settings[k]?-1:1;
                    if(game.type(k)==Tower::Twins)game.offset=settings[k];
                    if(game.type(k)==Tower::Floodlight)game.floodAim=2*settings[k];
                }
            }
            game.reset(true);
            for(Point target:route){
                for(int n=0;n<360 && game.phase==Phase::Run;n++){
                    Point d=target-game.ball;
                    if(d.length()<8 && game.velocity.length()<40) break;
                    Point force=d*.05f-game.velocity*.013f;
                    game.step(force*(1/std::max(1.f,force.length())),1.f/120);
                }
            }
            return game.phase==Phase::Won?game.health:0.f;
        };
        float bestHP=validate(best,bestAim,true), worstHP=validate(worst,worstAim,true);
        // Confirm a successful full-rate traversal for each distinct
        // potentially viable empty foundation, not merely an exposure score.
        winningSkipped=0;
        for(int p=0;p<board.padCount();p++){
            if(emptyCost[p]<100 && validate(emptyChoice[p],emptyAim[p],true)>0)
                winningSkipped|=1u<<p;
        }
        winningTypes=0;
        for(int k=0;k<board.count;k++){
            if(towerCost[k]<100 && validate(towerChoice[k],towerAim[k],true)>0)
                winningTypes|=1u<<k;
        }
        std::cout<<stage<<" "<<id<<" "<<bestHP<<" "<<worstHP<<" "<<low<<" "<<high<<" "<<wins<<" "<<total<<" "<<winningSkipped<<" "<<winningTypes;
        for(int k=0;k<board.count;k++) std::cout<<" "<<best[k]<<" "<<bestAim[k];
        for(int k=0;k<board.padCount();k++) std::cout<<" "<<winsByEmpty[k];
        std::cout<<"\n";
    }
}
