#pragma once
#include "Maze.h"
#include <array>
#include <cstdint>
#include <limits>

namespace Shade {

// Independent goals, not another health meter. The player can leave every cell
// behind, race for the exit, or replay the board to earn different medals.
enum class RewardEvent { None, Cell, Cache, NearMiss, ShadowChain, LongJump, CleanLanding, CrossingChain, PipeRush, Escape };
struct RewardCell {
    Point pos{};
    bool taken=false;
    bool secret=false;
    bool revealed=true;
};
struct RewardLayout {
    Point positions[3];
    int count;
    float speedTarget; // seconds, benchmarked using the ordinary no-gear route
    unsigned secretMask;
};
constexpr RewardLayout CampaignRewards[]={
#include "RewardLayouts.inl"
};
static_assert(sizeof(CampaignRewards)/sizeof(CampaignRewards[0])==LevelCount);

struct RunRewards {
    static constexpr float PickupRadius=20.f;
    static constexpr float SecretRevealRadius=145.f;
    static constexpr unsigned HealthMedal=1, SpeedMedal=2, CollectorMedal=4;
    RewardCell cells[3]{};
    int cellCount=0, collected=0, score=0, nearMisses=0, tricks=0;
    float shadowStreak=0, bestShadowStreak=0, speedTarget=0, eventSeconds=0;
    bool secretFound=false;
    RewardEvent lastEvent=RewardEvent::None;
    int lastPoints=0;

    int multiplier() const { return 1+std::min(3,int(shadowStreak/3.f)); }
    const char* eventTitle() const {
        switch(lastEvent){
            case RewardEvent::Cell: return "ENERGY CELL";
            case RewardEvent::Cache: return "SECRET CACHE";
            case RewardEvent::NearMiss: return "NEAR MISS";
            case RewardEvent::ShadowChain: return "SHADOW CHAIN";
            case RewardEvent::LongJump: return "LONG JUMP";
            case RewardEvent::CleanLanding: return "CLEAN LANDING";
            case RewardEvent::CrossingChain: return "CROSSING COMBO";
            case RewardEvent::PipeRush: return "PIPE RUSH";
            case RewardEvent::Escape: return "HIGH-SPEED ESCAPE";
            default: return "";
        }
    }
    unsigned medalMask(const Maze& g) const {
        if(g.phase!=Phase::Won) return 0;
        return (g.health>=100.f?HealthMedal:0u)
            | (speedTarget>0 && g.time<=speedTarget?SpeedMedal:0u)
            | (cellCount>0 && collected==cellCount?CollectorMedal:0u);
    }

    // Call after selecting a board and again at the start of a fresh attempt.
    // Never mutate Game. Geometry and score are deliberately separate from
    // health, gear, save data, and campaign-clearing logic.
    void reset(const Maze& g) {
        *this=RunRewards{};
        if(g.level>=0 && g.level<LevelCount && &g.board()==&Levels[g.level]){
            const auto& layout=CampaignRewards[g.level];
            cellCount=layout.count;
            speedTarget=layout.speedTarget;
            for(int i=0;i<cellCount;i++){
                const bool secret=(layout.secretMask&(1u<<i))!=0;
                cells[i]={layout.positions[i],false,secret,!secret};
            }
        } else {
            generateFallback(g.board());
        }
        previousBall=g.ball;
        previousHealth=g.health;
        previousTime=g.time;
        if(std::isfinite(g.ball.x) && std::isfinite(g.ball.y)) visited[visitIndex(g.ball)]=true;
    }

    // Call immediately after each fixed-rate Maze::step (even the terminal
    // Won/Lost step). Repeated draw frames or a pause must never award points.
    void tick(const Maze& g,float dt) {
        if(finished || (g.phase!=Phase::Run && g.phase!=Phase::Won && g.phase!=Phase::Lost)
            || !std::isfinite(dt) || dt<=0 || !std::isfinite(g.time)
            || !std::isfinite(g.ball.x) || !std::isfinite(g.ball.y) || !std::isfinite(g.health)) return;
        if(g.time<previousTime){
            reset(g); // handles a retry that started after the build animation
            previousBall=Start;
            previousHealth=100;
            previousTime=0;
        }
        if(g.time<=previousTime) return;
        dt=std::min(.05f,std::min(dt,g.time-previousTime));
        eventSeconds=std::max(0.f,eventSeconds-dt);
        const Point movement=g.ball-previousBall;
        const bool moving=movement.length()>=dt*35.f;
        const bool damaged=g.health<previousHealth-.0001f;
        const bool rolling=!g.airborne() && !g.sheltered();
        if(damaged){
            shadowStreak=0; idle=0; nearActive=false; nearDanger=0;
        } else if(moving){
            idle=0;
            if(rolling) {
                const int before=multiplier();
                shadowStreak=std::min(999.f,shadowStreak+dt);
                bestShadowStreak=std::max(bestShadowStreak,shadowStreak);
                if(multiplier()>before) announce(RewardEvent::ShadowChain,0);
            }
            // Credit the first traversal of a small patch of floor only. A
            // player may recover a multiplier by moving in darkness, but cannot
            // farm points indefinitely by rolling circles or shuttling.
            const int tile=visitIndex(g.ball);
            if(rolling && !visited[tile]){
                visited[tile]=true;
                award(4*multiplier());
            }
        } else {
            idle+=dt;
            if(idle>.55f) shadowStreak=0;
        }
        if(g.phase!=Phase::Lost){
            for(int i=0;i<cellCount;i++){
                auto& c=cells[i];
                if(c.taken) continue;
                if(!c.revealed && (g.ball-c.pos).length()<=SecretRevealRadius) c.revealed=true;
                // A pipe can't pick up a cache through a wall. On the ground,
                // the pickup uses a swept segment to respect high frame rates.
                if(rolling && !wasCrossing && distanceToSegment(c.pos,previousBall,g.ball)<=PickupRadius){
                    c.taken=true; c.revealed=true; ++collected;
                    secretFound|=c.secret;
                    announce(c.secret?RewardEvent::Cache:RewardEvent::Cell,
                        (c.secret?360:200)*multiplier());
                }
            }
            if(rolling && !damaged && moving) sampleDanger(g,dt);
            else {nearActive=false; nearDanger=0; dangerSample=0;}
            updateCrossing(g,damaged);
        }
        previousBall=g.ball; previousTime=g.time; previousHealth=g.health;
        if(g.phase==Phase::Won || g.phase==Phase::Lost) {
            finished=true;
            if(g.phase==Phase::Won) award(200+int(std::clamp(g.health,0.f,100.f))*2
                +(collected==cellCount && cellCount>0?160:0));
        }
    }

private:
    static constexpr int VisitWidth=48, VisitHeight=24;
    std::array<bool,VisitWidth*VisitHeight> visited{};
    std::array<Point,72> nearAwarded{};
    int nearAwardCount=0;
    std::array<bool,72> crossingAwarded{};
    Point previousBall{},nearOrigin{},launchOrigin{};
    float previousHealth=100,previousTime=0,idle=0,nearDanger=0,dangerSample=0;
    float launchHealth=100,launchAt=0,lastTrickAt=-1000,launchMaxHeight=0;
    bool nearActive=false,wasCrossing=false,wasJump=false,finished=false;

    static int visitIndex(Point p) {
        return int(std::clamp(p.x/25.f,0.f,float(VisitWidth-1)))
            +int(std::clamp(p.y/25.f,0.f,float(VisitHeight-1)))*VisitWidth;
    }
    static int coarseIndex(Point p) {
        return int(std::clamp(p.x/100.f,0.f,11.f))+int(std::clamp(p.y/100.f,0.f,5.f))*12;
    }
    static float distanceToSegment(Point p,Point a,Point b){
        const Point d=b-a;
        const float square=Maze::dot(d,d);
        const float t=square>0?std::clamp(Maze::dot(p-a,d)/square,0.f,1.f):0.f;
        return (p-(a+d*t)).length();
    }
    void award(int points){ score=std::min(999999,score+std::max(0,points)); }
    void announce(RewardEvent event,int points){
        award(points);
        // A streak announcement should not obscure the pickup/escape pop-up.
        if(event==RewardEvent::ShadowChain && eventSeconds>0) return;
        lastEvent=event;lastPoints=points;eventSeconds=1.65f;
    }

    void sampleDanger(const Maze& g,float dt){
        // Reuse exactly the game's clipped, dynamic beam evaluation around the
        // marble. A near-miss is safe travel close to light, then an actual
        // escape without damage; grazing the beam while hurt never earns it.
        dangerSample+=dt;
        if(dangerSample<1.f/30.f) return;
        const float sample=dangerSample; dangerSample=0;
        bool near=false;
        if(nearActive || g.velocity.length()>65.f) {
            Maze probe=g;
            constexpr Point offsets[]={{18,0},{-18,0},{0,18},{0,-18},
                {12.7f,12.7f},{-12.7f,12.7f},{12.7f,-12.7f},{-12.7f,-12.7f}};
            for(Point offset:offsets){
                probe.ball=g.ball+offset;
                if(probe.damage()>0){near=true;break;}
            }
        }
        if(near){
            if(!nearActive){nearActive=true; nearOrigin=g.ball;nearDanger=0;}
            nearDanger+=sample;
            return;
        }
        if(nearActive){
            const bool escaped=(g.ball-nearOrigin).length()>20.f;
            bool fresh=nearAwardCount<int(nearAwarded.size());
            for(int i=0;i<nearAwardCount;i++) if((nearAwarded[i]-nearOrigin).length()<100.f) fresh=false;
            if(nearDanger>=.06f && escaped && fresh){
                nearAwarded[nearAwardCount++]=nearOrigin;
                ++nearMisses;
                const bool fast=g.velocity.length()>220.f;
                if(fast) ++tricks;
                announce(fast?RewardEvent::Escape:RewardEvent::NearMiss,(fast?90:60)*multiplier());
            }
            nearActive=false;nearDanger=0;
        }
    }

    void updateCrossing(const Maze& g,bool damaged){
        const bool active=g.airborne()||g.sheltered();
        if(active && !wasCrossing){
            launchOrigin=g.captureOrigin;
            launchHealth=previousHealth; launchAt=g.time; launchMaxHeight=0;
            wasJump=g.airborne();
        }
        if(active && wasJump) launchMaxHeight=std::max(launchMaxHeight,g.airHeight());
        if(!active && wasCrossing){
            const int patch=coarseIndex(launchOrigin);
            const bool clean=!damaged && g.health>=launchHealth-.0001f;
            const float distance=(g.ball-launchOrigin).length();
            if(!crossingAwarded[patch] && g.time-launchAt>.2f && distance>25.f && clean){
                crossingAwarded[patch]=true;
                ++tricks;
                const bool streak=g.time-lastTrickAt<=4.f;
                const bool longJump=wasJump && distance>=105 && launchMaxHeight>=45;
                lastTrickAt=g.time;
                const RewardEvent event=streak?RewardEvent::CrossingChain:longJump?RewardEvent::LongJump:
                    wasJump?RewardEvent::CleanLanding:RewardEvent::PipeRush;
                announce(event,(streak?180:longJump?130:85)*multiplier());
            }
        }
        wasCrossing=active;
    }

    // Custom and remixed maps get deterministic, walkable pickups without
    // referencing the authored campaign table. Compute a tiny graph from the
    // board geometry, avoid every lighthouse base, and select off-route cells.
    static Point center(int i){return {50.f+100.f*(i%12),50.f+100.f*(i/12)};}
    static bool clear(const Level& board,Point p){
        if(p.x<20 || p.y<20 || p.x>WorldWidth-20 || p.y>WorldHeight-20) return false;
        for(Box wall:board.walls)
            if(wall.w && Box{wall.x-14,wall.y-14,wall.w+28,wall.h+28}.contains(p)) return false;
        for(int j=0;j<std::clamp(board.padCount(),0,10);j++)
            if((p-board.pads[j]).length()<27) return false;
        return true;
    }
    static bool accessible(const Level& board,int from,int to){
        const Point p=center(from),q=center(to);
        for(int j=0;j<=10;j++) if(!clear(board,p+(q-p)*(.1f*j))) return false;
        return true;
    }
    using Distances=std::array<int,72>;
    static Distances distances(const Level& board,int origin){
        Distances dist{};dist.fill(-1);
        if(!clear(board,center(origin))) return dist;
        std::array<int,72> queue{}; int first=0,end=0;
        queue[end++]=origin;dist[origin]=0;
        while(first<end){
            const int i=queue[first++];
            const int adjacent[]={i%12>0?i-1:-1,i%12<11?i+1:-1,i>=12?i-12:-1,i<60?i+12:-1};
            for(int j:adjacent) if(j>=0 && dist[j]<0 && accessible(board,i,j)){
                dist[j]=dist[i]+1; queue[end++]=j;
            }
        }
        return dist;
    }
    void generateFallback(const Level& board){
        const int start=coarseIndex(Start),goal=coarseIndex(Goal);
        const auto fromStart=distances(board,start),fromGoal=distances(board,goal);
        if(fromStart[goal]<0)return;
        speedTarget=std::max(8.f,fromStart[goal]*.9f+2.f);
        const int targetCount=fromStart[goal]>20?2:1;
        for(int wanted=0;wanted<targetCount;wanted++){
            int best=-1,bestValue=std::numeric_limits<int>::min();
            for(int i=0;i<72;i++){
                if(fromStart[i]<2 || fromGoal[i]<2) continue;
                bool conflict=false;
                for(int j=0;j<cellCount;j++) conflict|=(center(i)-cells[j].pos).length()<160;
                if(conflict) continue;
                const int extra=fromStart[i]+fromGoal[i]-fromStart[goal];
                const int value=std::min(extra,6)*20-std::abs(extra-4)*3-std::abs(fromStart[i]-fromGoal[i]);
                if(value>bestValue){best=i;bestValue=value;}
            }
            if(best<0) break;
            const bool secret=cellCount>0 && fromStart[best]+fromGoal[best]>fromStart[goal];
            cells[cellCount++]={center(best),false,secret,!secret};
        }
    }
};
}
