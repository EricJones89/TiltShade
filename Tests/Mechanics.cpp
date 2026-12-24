#include "../Source/TiltShade/Maze.h"
#include <cassert>
#include <cstdio>
using namespace Shade;

struct Route { Point points[72]; int placement[MaxTowerTypes],settings[MaxTowerTypes]; };
static constexpr Route routes[]={
#include "Routes.inl"
};
constexpr float dt=1.f/120;
static Level lab={ {Tower::Sentinel,Tower::Tracker,Tower::Scanner,Tower::Pulse}, {},
    "Mechanics Lab",4,{{200,200},{650,100},{800,200}},0,2,0 };
static Maze sandbox(){
    Maze m; m.customBoard=&lab;m.advanced=true;m.level=0;m.pad[0]=0;m.pad[1]=1;m.reset(true);m.ball={50,350};return m;
}
static void tick(Maze& m,Point tilt={},int count=1){for(int i=0;i<count;i++)m.step(tilt,dt);}
static void routeClear(int level,bool hard,std::array<int,13>& counts){
    Maze m;m.level=level;m.configureMechanics(true,hard,false);
    for(int i=0;i<m.featureCount;i++){
        const auto& f=m.features[i];++counts[int(f.kind)];
        if(isGateFeature(f.kind)){
            const int cell=int(f.center().y/100)*12+int(f.center().x/100);
            assert(!m.protectedRouteCell(cell)); // optional routes preserved too
        }
        if(f.kind==FeatureKind::Gate) assert(f.link>=0 && f.link<m.featureCount);
    }
    for(int k=0;k<m.board().count;k++){
        const int p=routes[level].placement[k],a=routes[level].settings[k];
        if(p<0) continue;
        assert(m.installTower(k,p));
        if(m.type(k)==Tower::Watchman)m.spin=a?-1:1;
        if(m.type(k)==Tower::Twins)m.offset=a;
        if(m.type(k)==Tower::Floodlight)m.floodAim=a*2;
    }
    assert(m.ready());m.disableOptionalGear();m.reset(true);
    for(Point target:routes[level].points){
        if(!target.x)break;
        for(int n=0;n<360 && m.phase==Phase::Run;n++){
            const Point d=target-m.ball;
            if(d.length()<8 && m.velocity.length()<40)break;
            const Point force=d*.05f-m.velocity*.013f;
            m.step(force*(1/std::max(1.f,force.length())),dt);
        }
    }
    if(m.phase!=Phase::Won)std::printf("FAILED %s stage %d at %.1f hp %.1f\n",hard?"hard":"advanced",level+1,m.time,m.health);
    assert(m.phase==Phase::Won && m.health>15.f && !m.usedRamp && !m.usedPipe && !m.usedRebound && !m.usedBlackout);
}
// Verify authored switch/mirror placements are functional, not merely
// decorative, under at least one available tower/pad/orientation.
static void authoredLightMechanics(){
    int testedSwitches=0,testedMirrors=0;
    for(int l=0;l<LevelCount;l++){
        Maze game;game.level=l;game.configureMechanics(true,false,false);
        for(int i=0;i<game.featureCount;i++){
            const FeatureKind kind=game.features[i].kind;
            if(kind!=FeatureKind::LightSwitch && kind!=FeatureKind::Mirror)continue;
            bool viable=false;
            for(int k=0;k<game.board().count&&!viable;k++)for(int p=0;p<game.board().padCount()&&!viable;p++){
                game.pad[k]=p;
                for(int sample=0;sample<64&&!viable;sample++){
                    game.time=.25f*sample;game.floodAim=sample%8;game.offset=sample%4;
                    if(kind==FeatureKind::LightSwitch) viable=game.pointLit(game.features[i].center());
                    else {Point origin{},direction{};float reach=0;viable=game.reflectedBeam(k,i,origin,direction,reach)&&reach>35;}
                }
                game.pad[k]=-1;
            }
            assert(viable);
            if(kind==FeatureKind::LightSwitch)++testedSwitches;else ++testedMirrors;
        }
    }
    assert(testedSwitches>=40&&testedMirrors>=35);
    std::printf("%d authored light switches and %d mirrors reach verified beams.\n",testedSwitches,testedMirrors);
}
// Exercise each variant across an actual wall, not by changing its state
// directly. All versions traverse a verified lane and keep the original
// no-gear obstacle solid.
static void crossingVariants(){
    Maze base;base.place(0);base.place(1);assert(base.ready());
    Supplies stock;
    for(bool jump:{true,false}){
        Point site{};bool found=false;
        for(Box wall:base.board().walls){
            if(wall.w<=0)continue;
            site={wall.x+wall.w*.5f,wall.y+wall.h*.5f};
            Crossing candidate{};
            if(base.addonCandidate(site,jump,candidate)&&candidate.wall>=0){found=true;break;}
        }
        assert(found);
        float duration[3]{},height[3]{},reach[3]{},exit[3]{},exposed[3]{};
        for(int style=0;style<3;style++){
            Maze g=base;g.rampStyle=style;g.pipeStyle=style;
            assert(g.placeAddon(site,jump,stock));const Crossing installed=jump?g.rampSite:g.pipeSite;
            const Point axis=installed.axis(),center=installed.center();
            g.reset(true);g.ball=center-axis*23.5f;g.velocity=axis*300;
            tick(g,axis);assert(jump?g.airborne():g.pulling());
            duration[style]=g.crossingSeconds;height[style]=g.launchHeight;
            exposed[style]=g.crossingSeconds*g.pullFraction;
            int steps=0;
            while(g.crossing>=0 && steps++<200){
                tick(g);
                if(g.sheltered()&&!g.pulling())assert(g.damage()==0);
            }
            assert(g.crossing<0 && (jump?g.usedRamp:g.usedPipe));
            reach[style]=Maze::dot(g.ball-center,axis);exit[style]=g.velocity.length();
            assert(reach[style]>(jump?39.f:23.f) && reach[style]<(jump?126.1f:25.f));
        }
        if(jump){
            assert(height[1]>height[0] && height[0]>height[2]);
            assert(duration[1]>duration[0] && duration[0]>duration[2]);
            assert(reach[1]<=reach[0]+.1f && reach[0]<=reach[2]+.1f);
        } else {
            assert(duration[1]>duration[0] && duration[0]>duration[2]);
            assert(exposed[1]<exposed[0]);
            assert(exit[1]<exit[0] && exit[0]<exit[2]);
        }
    }
}
int main(){
    crossingVariants();
    // Light-activated gate: switch receives a real beam; opens and closes.
    Maze m=sandbox();m.pad[1]=-1;
    const int sw=m.addFeature(FeatureKind::LightSwitch,{275,200},24,24);
    const int gate=m.addFeature(FeatureKind::Gate,{460,350},12,52,{1,0},sw);
    assert(sw==0 && gate==1);m.features[sw].link=gate;
    m.updateMechanics(dt);assert(m.featureOpen(gate)&&m.featureActive(sw));
    m.pad[0]=-1;m.updateMechanics(1.2f);assert(!m.featureOpen(gate));
    // Pressure plates open nearby gates only while the timer lasts.
    m=sandbox();m.pad[0]=m.pad[1]=-1;
    const int plate=m.addFeature(FeatureKind::PressurePlate,{300,350},30,30);
    const int pg=m.addFeature(FeatureKind::Gate,{380,350},12,52,{1,0},plate);
    assert(plate==0 && pg==1);m.features[plate].link=pg;
    m.ball={300,350};m.updateMechanics(dt);assert(m.featureOpen(pg));
    m.ball={50,350};m.updateMechanics(5.1f);assert(!m.featureOpen(pg));
    // Moving shadow really interrupts an otherwise-damaging beam.
    m=sandbox();m.pad[1]=-1;m.ball={400,200};assert(m.damage()>0);
    const int shadow=m.addFeature(FeatureKind::Shadow,{300,200},18,12,{0,1});
    assert(shadow==0);m.features[shadow].offset=0;m.time=0;assert(m.damage()==0);
    m.time=Pi/(2*1.8f);assert(m.damage()>0);
    // A lit mirror reflects its beam to a perpendicular point.
    m=sandbox();m.pad[1]=-1;
    const int mirror=m.addFeature(FeatureKind::Mirror,{285,200},22,10,{.70710678f,-.70710678f});
    Point origin{},dir{};float reach=0;
    assert(mirror==0 && m.reflectedBeam(0,mirror,origin,dir,reach));
    assert(std::abs(dir.x)<.001f && dir.y>.99f && reach>50);
    m.ball={285,270};assert(m.damage()>0);
    m.featureCount=0;assert(m.damage()==0);
    // Timed gate blocks a marble when closed and releases it when open.
    m=sandbox();m.pad[0]=m.pad[1]=-1;
    const int tg=m.addFeature(FeatureKind::TimedGate,{400,400},12,54,{1,0});
    m.features[tg].offset=0;m.time=4.f;m.ball={370,400};m.velocity={300,0};
    tick(m,{1,0},24);assert(m.ball.x<385);
    m.time=.1f;tick(m,{1,0},40);assert(m.ball.x>410);
    // One-way travel: the permitted approach crosses, reverse cannot.
    m=sandbox();m.pad[0]=m.pad[1]=-1;
    const int one=m.addFeature(FeatureKind::OneWay,{400,400},12,54,{1,0});
    assert(one==0);m.ball={370,400};m.velocity={300,0};tick(m,{1,0},35);assert(m.ball.x>420);
    m.ball={430,400};m.velocity={-300,0};tick(m,{-1,0},24);assert(m.ball.x>415);
    // Terrain affects physical velocity, not only visuals.
    auto surfaceSpeed=[](FeatureKind kind){
        Maze g=sandbox();g.pad[0]=g.pad[1]=-1;g.ball={400,400};g.velocity={200,0};
        assert(g.addFeature(kind,g.ball,66,66)>=0);
        tick(g,{},10);return g.velocity.x;
    };
    assert(surfaceSpeed(FeatureKind::Ice)>surfaceSpeed(FeatureKind::Rubber));
    assert(surfaceSpeed(FeatureKind::Gravel)<surfaceSpeed(FeatureKind::Ice));
    assert(surfaceSpeed(FeatureKind::Conveyor)>surfaceSpeed(FeatureKind::Gravel));
    // Magnets pull or repel when the marble is nearby.
    m=sandbox();m.pad[0]=m.pad[1]=-1;m.ball={340,400};
    const int magnet=m.addFeature(FeatureKind::Magnet,{400,400},30,30,{1,0});
    assert(magnet==0);tick(m,{},10);assert(m.velocity.x>0);
    m.ball={340,400};m.velocity={};m.features[magnet].axis={-1,0};tick(m,{},10);assert(m.velocity.x<0);
    // Rebound requires optional equipment, changes velocity and is one action.
    m=sandbox();m.phase=Phase::Build;assert(m.placeRebound({400,400}));m.reset(true);m.pad[0]=m.pad[1]=-1;
    m.ball={395,400};m.velocity={240,0};tick(m,{0,1});assert(m.usedRebound && m.velocity.y>300);
    m.disableOptionalGear();m.phase=Phase::Build;assert(!m.placeRebound({400,400}));
    m.phase=Phase::Run;assert(!m.triggerBlackout());
    // Blackout temporarily disables the nearest tower, only once per run.
    m=sandbox();m.pad[1]=-1;m.ball={270,200};assert(m.damage()>0 && m.triggerBlackout());
    assert(m.blackoutTower==0 && m.damage()==0 && !m.triggerBlackout());
    m.updateMechanics(3.1f);assert(m.damage()>0 && !m.triggerBlackout());
    // Tracker rotates toward its target; scanner sweeps, pulse is a ring.
    m=sandbox();m.pad[0]=-1;m.pad[1]=0;m.ball={265,260};m.trackerHeading[1]=0;
    m.updateMechanics(.25f);assert(m.angle(1)>0);
    m.pad[2]=1;m.time=0;const float initial=m.angle(2);m.time=.9f;assert(m.angle(2)!=initial);
    m.pad[3]=2;m.time=1.f;const float pulse=m.pulseRadius(3);
    assert(m.directHit(3,lab.pads[2]+Point{pulse,0}) && !m.directHit(3,lab.pads[2]+Point{5,0}));
    // Rescue requires the pressure switch and retrieval before exit.
    m=sandbox();m.pad[0]=m.pad[1]=-1;m.rescueMode=true;
    const int rescuePlate=m.addFeature(FeatureKind::PressurePlate,{300,350},24,24);
    const int rescue=m.addFeature(FeatureKind::Rescue,{380,350},24,24,{1,0},rescuePlate);
    m.features[rescuePlate].link=rescue;
    m.ball={380,350};m.updateMechanics(dt);assert(!m.rescueCollected);
    m.ball=Goal;tick(m);assert(m.phase==Phase::Run);
    m.ball={300,350};m.updateMechanics(dt);m.ball={380,350};m.updateMechanics(dt);assert(m.rescueCollected);
    m.ball=Goal;tick(m);assert(m.phase==Phase::Won);
    // Build phase can pause or play beam preview independently.
    m=sandbox();m.phase=Phase::Build;m.time=1;m.previewCycle=false;tick(m,{},10);assert(m.time==1);
    m.previewCycle=true;tick(m,{},10);assert(m.time>1);
    // Every campaign stage and hard remix still has a zero-equipment clear.
    authoredLightMechanics();
    std::array<int,13> counts{};
    for(int level=0;level<LevelCount;level++){routeClear(level,false,counts);routeClear(level,true,counts);}
    for(int i=0;i<int(counts.size())-1;i++)assert(counts[i]>0);
    std::printf("120 advanced/hard reference clears; features authored:");
    for(int count:counts)std::printf(" %d",count);
    std::printf("\n");
}
