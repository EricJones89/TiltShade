#pragma once
#include <algorithm>
#include <cmath>
#include "LevelMechanics.h"

namespace Shade {
enum class Tower { Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe, Needle, Tracker, Scanner, Pulse };
constexpr int TowerTypeCount=10;
constexpr int MaxTowerTypes=7, MaxFoundations=6;
struct Crossing {
    float x,y,dx,dy;
    int wall=-1;
    Point center() const { return {x,y}; }
    Point axis() const { return {dx,dy}; }
};
struct Level {
    Tower inventory[MaxTowerTypes];
    Box walls[64];
    const char* name;
    int count=3;
    Point pads[10];
    int sentinelHeading=0;
    int required=2;
    int needleHeading=0; // 24 level-authored bearings, 15 degrees apart
    int padCount() const { return required+1; }
};
constexpr Level Levels[]={
#include "Campaign.inl"
};
constexpr int LevelCount=sizeof(Levels)/sizeof(Level);
constexpr float WorldWidth=1200, WorldHeight=600;
constexpr Point Start{50,350}, Goal{1150,50};

constexpr float Pi=3.14159265f;
enum class Phase { Build, Run, Paused, Won, Lost };
struct Supplies {
    int ramps=3, pipes=3;
    bool nextRamp=true;
    void finish(bool usedRamp,bool usedPipe) {
        ramps=std::clamp(ramps-int(usedRamp)+int(nextRamp),0,999);
        pipes=std::clamp(pipes-int(usedPipe)+int(!nextRamp),0,999);
        nextRamp=!nextRamp;
    }
};
struct Maze {
    Phase phase=Phase::Build;
    int level=0;
    const Level* customBoard=nullptr;
    #ifdef SHADE_DESIGN_SIM
    const Level* designBoard=nullptr;
#endif
    const Level& board() const {
        if(customBoard) return *customBoard;
#ifdef SHADE_DESIGN_SIM
        if(designBoard) return *designBoard;
#endif
        return Levels[std::clamp(level,0,LevelCount-1)];
    }
    Tower type(int k) const {
        // The additional types occupy an optional inventory slot without
        // changing saved placement arrays or the original seven-slot atlas.
        if(advanced && !customBoard && (hardMode || challengeSeed) && k==CampaignRemixSlot[std::clamp(level,0,LevelCount-1)]){
            switch((std::max(0,level/10-1)+challengeSeed%3)%3){case 0: return Tower::Tracker;case 1:return Tower::Scanner;default:return Tower::Pulse;}
        }
        return board().inventory[k];
    }
    int pad[MaxTowerTypes]={-1,-1,-1,-1,-1,-1,-1}, selected=0, floodAim=0, spin=1, offset=0;
    Point ball=Start, velocity{};
    float health=100, time=0;
    int ramp=-1, pipe=-1, crossing=-1;
    Crossing rampSite{}, pipeSite{};
    Point landing{};
    bool usedRamp=false, usedPipe=false;
    bool advanced=false, hardMode=false, rescueMode=false, previewCycle=true, allowOptionalGear=true;
    std::uint32_t challengeSeed=0;
    Feature features[MaxLevelFeatures]{};
    int featureCount=0;
    bool rescueCollected=false, reboundPlaced=false, usedRebound=false, usedBlackout=false;
    Point reboundSite{};
    float reboundCooldown=0, blackoutRemaining=0, bouncePulse=0;
    int blackoutTower=-1, lastDamageTower=-1;
    float trackerHeading[MaxTowerTypes]{};
    float progress=0;
    Point direction{}, captureOrigin{};
    // Optional workshop variants are selected before a run. A crossing
    // snapshots its profile so opening a menu cannot change it mid-flight.
    int rampStyle=0,pipeStyle=0;
    float crossingSeconds=.85f, launchHeight=0,pullFraction=.25f,crossingExitSpeed=0;
    float rampMaxReach() const { return rampStyle==1?106.f:126.f; }
    bool pulling() const { return sheltered() && progress<pullFraction; }
    float airHeight() const { return airborne()?4*launchHeight*progress*(1-progress):0; }
    bool airborne() const { return crossing>=0 && crossing==ramp; }
    bool sheltered() const { return crossing>=0 && crossing==pipe; }
    int remaining() const {
        return board().required-placedCount();
    }
    int placedCount() const { return board().count-int(std::count(pad,pad+board().count,-1)); }
    bool ready() const { return remaining()==0; }
    bool canPlace(int k) const {
        return k>=0 && k<board().count && (pad[k]>=0 || remaining()>0);
    }
    void removeTower(int k) {
        if(phase==Phase::Build && k>=0 && k<board().count) {
            pad[k]=-1; selected=k;
        }
    }

    // Mechanics are authored deterministically from level geometry. A
    // gate occupies only part of a clear cell, leaving a no-gear way
    // around it even if its switch is not activated. Rescue is a mode.
    bool featureCellClear(Point center,float radius=25) const {
        if(center.x<radius+10 || center.y<radius+10 || center.x>WorldWidth-radius-10 || center.y>WorldHeight-radius-10) return false;
        if((center-Start).length()<radius+45 || (center-Goal).length()<radius+45) return false;
        const Box b{center.x-radius,center.y-radius,2*radius,2*radius};
        for(Box wall:board().walls) if(wall.w && intersects(wall,b)) return false;
        for(int i=0;i<board().padCount();i++) if((center-board().pads[i]).length()<radius+24) return false;
        return true;
    }
    int addFeature(FeatureKind kind,Point center,float w,float h,Point axis={1,0},int link=-1){
        if(featureCount>=MaxLevelFeatures || !std::isfinite(center.x) || !std::isfinite(center.y)
            || !std::isfinite(w) || !std::isfinite(h) || w<=0 || h<=0
            || !std::isfinite(axis.x) || !std::isfinite(axis.y) || link<-1 || link>=featureCount) return -1;
        if(!featureCellClear(center,std::max(w,h)*.5f)) return -1;
        const Box b{center.x-w*.5f,center.y-h*.5f,w,h};
        for(int i=0;i<featureCount;i++) if(intersects(inflate(features[i].bounds,12),b)) return -1;
        const int slot=featureCount++;
        features[slot]={kind,b,axis,link,0,float((level*3+slot*2)%9)*.31f};
        return slot;
    }
    bool protectedRouteCell(int cell) const {
        if(cell<0 || cell>=72) return false;
        if(!customBoard && level>=0 && level<LevelCount){
#ifdef SHADE_DESIGN_SIM
            if(!designBoard)
#endif
            return (((CampaignRouteMask[level][cell/64]|RewardRouteMask[level][cell/64])>>(cell%64))&1)!=0;
        }
        // Custom boards use a breadth-first route through the grid.
        int from[72],queue[72];std::fill(from,from+72,-1);
        const int start=36,goal=11;
        int head=0,tail=1;queue[0]=start;from[start]=start;
        while(head<tail && from[goal]<0){
            const int current=queue[head++];
            const Point p{50.f+100.f*(current%12),50.f+100.f*(current/12)};
            for(int dirIndex=0;dirIndex<4;dirIndex++){
                const int dx=dirIndex==0?1:dirIndex==1?-1:0;
                const int dy=dirIndex==2?1:dirIndex==3?-1:0;
                const int col=current%12+dx,row=current/12+dy;
                if(col<0 || col>=12 || row<0 || row>=6) continue;
                const int next=row*12+col;
                if(from[next]>=0) continue;
                const Point dest{50.f+100.f*col,50.f+100.f*row};
                const Box lane=corridor(p,dest,10);
                bool blocked=false;
                for(Box wall:board().walls) if(wall.w && intersects(wall,lane)){blocked=true;break;}
                if(blocked) continue;
                from[next]=current;queue[tail++]=next;
            }
        }
        if(from[goal]<0) return true;
        for(int current=goal;;current=from[current]){if(current==cell) return true;if(current==start)break;}
        return false;
    }
    void configureMechanics(bool enabled=true,bool hard=false,bool rescue=false){
        advanced=enabled; hardMode=enabled && hard; rescueMode=enabled && rescue;
        featureCount=0; rescueCollected=false; reboundPlaced=false; usedRebound=usedBlackout=false;
        blackoutRemaining=0; blackoutTower=-1; reboundCooldown=0;
        if(!advanced) return;
        // Draw from reachable open cells, preferring interior positions
        // and alternating across the board; never overlap foundations.
        Point candidates[72]{}; int n=0;
        for(int i=0;i<72;i++){
            const int cell=(i*29+level*11+int(challengeSeed%72))%72;
            Point p{50.f+100.f*(cell%12),50.f+100.f*(cell/12)};
            if(featureCellClear(p,34)) candidates[n++]=p;
        }
        auto pick=[&](FeatureKind kind,float w,float h,Point axis=Point{1,0},int link=-1){
            const bool needsDetour=isGateFeature(kind) || kind==FeatureKind::Rescue || kind==FeatureKind::Magnet;
            for(int pass=0;pass<2;pass++) for(int index=0;index<n;index++){
                const Point p=candidates[index];
                const int cell=int(p.y/100)*12+int(p.x/100);
                const bool onPath=protectedRouteCell(cell);
                if(needsDetour && onPath) continue;
                const bool preferPath=isFloorFeature(kind);
                if(pass==0 && preferPath!=onPath) continue;
                const int id=addFeature(kind,p,w,h,axis,link);
                if(id>=0) return id;
            }
            return -1;
        };
        // Every chapter has its own terrain combination; introductions are
        // staggered, but all mechanics are available in the hard remix.
        const int chapter=level/10;
        const FeatureKind terrain[]={FeatureKind::Rubber,FeatureKind::Ice,FeatureKind::Gravel,FeatureKind::Conveyor};
        pick(terrain[chapter%4],66,66,{chapter%2?0.f:1.f,chapter%2?1.f:0.f});
        if(chapter>=1 || hard) pick(terrain[(chapter+1)%4],66,66,{0,-1});
        if(level>=3 || hard){
            bool paired=false;
            for(int index=0;index<n && !paired;index++){
                const Point p=candidates[index];
                const int cell=int(p.y/100)*12+int(p.x/100);
                if(protectedRouteCell(cell)) continue;
                for(Point dir:{Point{1,0},Point{-1,0},Point{0,1},Point{0,-1}}){
                    const Point other=p+dir*100.f;
                    if(other.x<0 || other.x>WorldWidth || other.y<0 || other.y>WorldHeight
                        || !protectedRouteCell(int(other.y/100)*12+int(other.x/100))
                        || reachFrom(p,dir,100.f)<99.f) continue;
                    const int prior=featureCount;
                    const int plate=addFeature(FeatureKind::PressurePlate,p+dir*66.f,30,30);
                    if(plate<0) continue;
                    const int gate=addFeature(FeatureKind::Gate,p,dir.x?12.f:52.f,dir.x?52.f:12.f,dir,plate);
                    if(gate<0){featureCount=prior;continue;}
                    features[plate].link=gate;paired=true;break;
                }
            }
        }
        if(level>=7 || hard) pick(FeatureKind::Shadow,12,54,{1,0});
        if(level>=10 || hard) pick(FeatureKind::TimedGate,54,12,{0,1});
        if(level>=15 || hard){
            // Place the switch within range of a foundation rather than at
            // an arbitrary dead-end. Choose a clear sample near any pad.
            int lightSwitch=-1;
            for(int i=0;i<board().padCount() && lightSwitch<0;i++) for(int angleIndex=0;angleIndex<8 && lightSwitch<0;angleIndex++){
                const float a=angleIndex*Pi/4;
                const Point p=board().pads[i]+Point{std::cos(a),std::sin(a)}*76.f;
                if(reachFrom(board().pads[i],{std::cos(a),std::sin(a)},76.f)<75.f) continue;
                lightSwitch=addFeature(FeatureKind::LightSwitch,p,24,24);
            }
            if(lightSwitch>=0){
                const int gate=pick(FeatureKind::Gate,54,12,{0,1},lightSwitch);
                if(gate>=0) features[lightSwitch].link=gate;else --featureCount;
            }
        }
        if(level>=20 || hard){
            bool placed=false;
            for(int i=0;i<board().padCount() && !placed;i++) for(int angleIndex=0;angleIndex<8 && !placed;angleIndex++){
                const float a=angleIndex*Pi/4;const Point axis{std::cos(a),std::sin(a)};
                const Point p=board().pads[i]+axis*85.f;
                if(reachFrom(board().pads[i],axis,85.f)<84.f) continue;
                for(Point normal:{Point{.70710678f,-.70710678f},Point{.70710678f,.70710678f}}){
                    const Point reflected=axis-normal*(2*dot(axis,normal));
                    if(reachFrom(p,reflected,60.f)<55.f) continue;
                    placed=addFeature(FeatureKind::Mirror,p,22,10,normal)>=0;
                    if(placed) break;
                }
            }
        }
        if(level>=25 || hard) pick(FeatureKind::Magnet,36,36,{level%2?-1.f:1.f,0});
        if(level>=30 || hard) pick(FeatureKind::OneWay,12,52,{level%2?-1.f:1.f,0});
        if(rescueMode){
            const int rescueId=pick(FeatureKind::Rescue,24,24);
            int plate=-1;
            if(rescueId>=0){
                const Point p=features[rescueId].center();
                for(Point axis:{Point{1,0},Point{-1,0},Point{0,1},Point{0,-1}}){
                    if(reachFrom(p,axis,70.f)<70.f) continue;
                    plate=addFeature(FeatureKind::PressurePlate,p+axis*62.f,30,30,{1,0},rescueId);
                    if(plate>=0) break;
                }
                if(plate<0) plate=pick(FeatureKind::PressurePlate,30,30,{1,0},rescueId);
                features[rescueId].link=plate;
            } else rescueMode=false;
        }
    }
    Box featureBounds(int i) const {
        if(i<0 || i>=featureCount) return {};
        const Feature& f=features[i];
        Box b=f.bounds;
        if(f.kind==FeatureKind::Shadow){
            const float shift=16.f*std::sin(time*(hardMode?2.4f:1.8f)+f.offset);
            b.x+=f.axis.x*shift; b.y+=f.axis.y*shift;
        }
        return b;
    }
    bool featureOpen(int i) const {
        if(i<0 || i>=featureCount) return false;
        const Feature& f=features[i];
        if(f.kind==FeatureKind::TimedGate){
            const float cycle=hardMode?4.f:5.f;
            return std::fmod(time+f.offset,cycle) < (hardMode?1.6f:2.7f);
        }
        if(f.kind==FeatureKind::Gate && f.link>=0 && f.link<featureCount) {
            const Feature& control=features[f.link];
            if(phase==Phase::Build && control.kind==FeatureKind::LightSwitch) return pointLit(control.center());
            return control.state>0;
        }
        return false;
    }
    bool featureActive(int i) const {
        if(i<0 || i>=featureCount) return false;
        const Feature& f=features[i];
        if(isGateFeature(f.kind)) return featureOpen(i);
        if(f.kind==FeatureKind::LightSwitch) return phase==Phase::Build?pointLit(f.center()):f.state>0;
        if(f.kind==FeatureKind::Rescue) return rescueCollected || f.link<0 || (f.link<featureCount && features[f.link].state>0);
        if(f.kind==FeatureKind::PressurePlate) return f.state>0;
        return true;
    }
    bool placeRebound(Point p){
        if(!advanced || !allowOptionalGear || phase!=Phase::Build || !std::isfinite(p.x) || !std::isfinite(p.y) || !featureCellClear(p,22)) return false;
        if((ramp>=0 && (rampSite.center()-p).length()<60) || (pipe>=0 && (pipeSite.center()-p).length()<60)) return false;
        for(int i=0;i<featureCount;i++) if(intersects(inflate(featureBounds(i),20),{p.x-18,p.y-18,36,36})) return false;
        reboundSite=p;reboundPlaced=true;return true;
    }
    void removeRebound(){if(phase==Phase::Build) reboundPlaced=false;}
    void disableOptionalGear(){allowOptionalGear=false;ramp=pipe=crossing=-1;reboundPlaced=false;}
    bool triggerBlackout(){
        if(!advanced || !allowOptionalGear || phase!=Phase::Run || usedBlackout) return false;
        int target=-1; float distance=WorldWidth+WorldHeight;
        for(int k=0;k<board().count;k++) if(pad[k]>=0 && lit(k)){
            const float d=(board().pads[pad[k]]-ball).length();
            if(d<distance){distance=d;target=k;}
        }
        if(target<0) return false;
        blackoutTower=target;blackoutRemaining=3.f;usedBlackout=true;return true;
    }
    void resetMechanics(){
        blackoutRemaining=0; blackoutTower=-1; usedBlackout=usedRebound=rescueCollected=false;
        reboundCooldown=0; bouncePulse=0; lastDamageTower=-1;
        for(int i=0;i<featureCount;i++) features[i].state=0;
        for(int k=0;k<MaxTowerTypes;k++) trackerHeading[k]=board().sentinelHeading*Pi/4;
    }
    // Update switch states after the marble moves; latches cannot close
    // on the marble. Rescue plates latch for the remainder of the run.
    void updateMechanics(float dt){
        if(!advanced && !customBoard) return;
        blackoutRemaining=std::max(0.f,blackoutRemaining-dt);
        reboundCooldown=std::max(0.f,reboundCooldown-dt);
        bouncePulse=std::max(0.f,bouncePulse-dt);
        for(int k=0;k<board().count;k++) if(type(k)==Tower::Tracker && pad[k]>=0){
            const Point delta=ball-board().pads[pad[k]];const float dist=delta.length();
            const float target=std::atan2(delta.y,delta.x);
            const float difference=std::remainder(target-trackerHeading[k],2*Pi);
            const bool sees=dist>0 && dist<range(k) && std::abs(difference)<Pi*.43f
                && reach(k,delta*(1/dist))>=dist;
            trackerHeading[k]+=sees?std::clamp(difference,-dt*1.35f,dt*1.35f):dt*.38f;
            trackerHeading[k]=std::remainder(trackerHeading[k],2*Pi);
        }
        for(int i=0;i<featureCount;i++){
            Feature& f=features[i];
            if(f.kind==FeatureKind::LightSwitch) f.state=pointLit(f.center())?1.f:std::max(0.f,f.state-dt);
            if(f.kind==FeatureKind::PressurePlate){
                const bool latch=f.link>=0 && f.link<featureCount && features[f.link].kind==FeatureKind::Rescue;
                if(!latch) f.state=std::max(0.f,f.state-dt);
                if(f.bounds.contains(ball) && !airborne() && !sheltered()) f.state=latch?1.f:5.f;
            }
            if(f.kind==FeatureKind::Rescue && featureActive(i) && (f.center()-ball).length()<26 && !sheltered()) rescueCollected=true;
        }
    }

    const Crossing& activeSite() const { return crossing==0?rampSite:pipeSite; }
    static float dot(Point a,Point b) { return a.x*b.x+a.y*b.y; }
    static bool intersects(Box a,Box b) {
        return a.x<=b.x+b.w && b.x<=a.x+a.w && a.y<=b.y+b.h && b.y<=a.y+a.h;
    }
    static Box corridor(Point a,Point b,float margin) {
        return {std::min(a.x,b.x)-margin,std::min(a.y,b.y)-margin,
                std::abs(a.x-b.x)+2*margin,std::abs(a.y-b.y)+2*margin};
    }
    // Swept lane from the center to a proposed entry or exit. Ignore only the wall this item spans.
    bool clearLane(const Crossing& site,Point dir,float distance) const {
        const Point center=site.center(), end=center+dir*distance;
        const Box lane=corridor(center,end,20);
        if(lane.x<0 || lane.y<0 || lane.x+lane.w>WorldWidth || lane.y+lane.h>WorldHeight) return false;
        const auto& walls=board().walls;
        for(int i=0;i<int(sizeof(walls)/sizeof(walls[0]));i++)
            if(i!=site.wall && walls[i].w && intersects(walls[i],lane)) return false;
        const Box bases=corridor(center,end,34);
        for(int i:pad) if(i>=0 && bases.contains(board().pads[i])) return false;
        return true;
    }
    float rampReach(const Crossing& site,Point dir,float desired) const {
        if(clearLane(site,dir,desired)) return desired;
        float lo=40, hi=desired;
        for(int i=0;i<10;i++){
            const float mid=(lo+hi)*.5f;
            if(clearLane(site,dir,mid)) lo=mid; else hi=mid;
        }
        return lo;
    }
    bool towerPadAvailable(int index) const {
        if(index<0 || index>=board().padCount()) return false;
        for(bool jump:{false,true}) {
            if((jump?ramp:pipe)<0) continue;
            const Crossing& site=jump?rampSite:pipeSite;
            const Point c=site.center(), axis=site.axis();
            const float back=jump?rampReach(site,axis*(-1),126):33;
            const float forward=jump?rampReach(site,axis,126):33;
            if(corridor(c-axis*back,c+axis*forward,34).contains(board().pads[index])) return false;
        }
        return true;
    }
    bool addonCandidate(Point at,bool jump,Crossing& out) const {
        if(!allowOptionalGear || phase!=Phase::Build || !std::isfinite(at.x) || !std::isfinite(at.y) || at.x<0 || at.y<0 || at.x>WorldWidth || at.y>WorldHeight) return false;
        const auto accepts=[&](const Crossing& site) {
            if((site.center()-Start).length()<48 || (site.center()-Goal).length()<48) return false;
            const Crossing& other=jump?pipeSite:rampSite;
            if((jump?pipe:ramp)>=0 && (other.center()-site.center()).length()<72) return false;
            if(reboundPlaced && (reboundSite-site.center()).length()<65) return false;
            const float minDistance=jump?40.f:33.f;
            return clearLane(site,site.axis(),minDistance) && clearLane(site,site.axis()*(-1),minDistance);
        };
        const auto& walls=board().walls;
        bool nearWall=false;
        float nearest=29;
        for(int i=0;i<int(sizeof(walls)/sizeof(walls[0]));i++) {
            const Box w=walls[i];
            if(!w.w) continue;
            const bool vertical=w.h>w.w;
            const float along=vertical?at.y:at.x, start=vertical?w.y:w.x, length=vertical?w.h:w.w;
            const float line=vertical?w.x+w.w*.5f:w.y+w.h*.5f;
            const float d=std::abs((vertical?at.x:at.y)-line);
            if(d>28 || along<start || along>start+length) continue;
            nearWall=true;
            if(d>=nearest || along<start+22 || along>start+length-22) continue;
            const Crossing site=vertical?Crossing{line,at.y,1,0,i}:Crossing{at.x,line,0,1,i};
            if(accepts(site)){ out=site; nearest=d; }
        }
        if(nearWall) return nearest<29;
        for(bool vertical:{false,true}) {
            const Crossing site{at.x,at.y,vertical?0.f:1.f,vertical?1.f:0.f,-1};
            if(accepts(site)){ out=site; return true; }
        }
        return false;
    }
    bool placeAddon(Point at,bool jump,const Supplies& stock) {
        Crossing site{};
        if(!allowOptionalGear || (jump?stock.ramps:stock.pipes)<=0 || !addonCandidate(at,jump,site)) return false;
        (jump?rampSite:pipeSite)=site;
        (jump?ramp:pipe)=jump?0:1;
        return true;
    }
    void removeAddon(bool jump) {
        if(phase==Phase::Build) (jump?ramp:pipe)=-1;
    }
    // Atomic placement and optional swap. Revalidate at release so a stale
    // preview cannot evict a tower, bypass quota, or block an add-on lane.
    bool installTower(int k,int i,bool allowSwap=false) {
        if(phase!=Phase::Build || k<0 || k>=board().count || !towerPadAvailable(i)) return false;
        int occupant=-1;
        for(int j=0;j<board().count;j++) if(pad[j]==i && j!=k) occupant=j;
        if(occupant>=0){
            if(!allowSwap || pad[k]>=0) return false;
        } else if(!canPlace(k)) return false;
        if(occupant>=0) pad[occupant]=-1;
        pad[k]=i;
        selected=k;
        for(int j=0;j<board().count;j++) if(pad[j]<0){selected=j;break;}
        return true;
    }
    void place(int i) {
        if(phase!=Phase::Build || i<0 || i>=board().padCount()) return;
        for(int k=0;k<board().count;k++) if(pad[k]==i) {
            selected=k;
            if(type(k)==Tower::Floodlight) floodAim=(floodAim+2)%8;
            if(type(k)==Tower::Twins) offset=(offset+1)%4;
            if(type(k)==Tower::Watchman) spin=-spin;
            return;
        }
        installTower(selected,i);
    }
    void reset(bool run) {
        usedRamp=usedPipe=false; crossing=-1; progress=0; launchHeight=0;pullFraction=.25f;crossingExitSpeed=0; landing={}; direction={}; captureOrigin={}; ball=Start; velocity={}; health=100; time=0;
        resetMechanics();
        phase=run && ready()?Phase::Run:Phase::Build;
    }
    bool fixedHeading(int k) const {return type(k)==Tower::Sentinel || type(k)==Tower::Needle;}
    bool lit(int k) const {
        return !(blackoutTower==k && blackoutRemaining>0) && (type(k)!=Tower::Strobe || std::fmod(time,5.f)<2);
    }
    float angle(int k) const {
        if(type(k)==Tower::Tracker) return phase==Phase::Build?board().sentinelHeading*Pi/4+std::sin(time*.65f)*Pi*.55f:trackerHeading[k];
        if(type(k)==Tower::Scanner) return board().sentinelHeading*Pi/4+std::sin(time*1.1f)*Pi*.66f;
        if(type(k)==Tower::Watchman) return spin*time*Pi/4;
        if(type(k)==Tower::Twins) return (offset+time)*Pi/4;
        if(type(k)==Tower::Sentinel) return board().sentinelHeading*Pi/4;
        if(type(k)==Tower::Needle) return board().needleHeading*Pi/12;
        if(type(k)==Tower::Floodlight) return floodAim*Pi/4;
        return 0.f;
    }
    int iconFrame(int k) const {
        struct Clip { int start, count; };
        static constexpr Clip clips[]={
#include "IconFrames.inl"
        };
        const int atlasType=type(k)==Tower::Tracker?int(Tower::Watchman):type(k)==Tower::Scanner?int(Tower::Needle):type(k)==Tower::Pulse?int(Tower::Strobe):int(type(k));
        const auto clip=clips[atlasType];
        int frame=static_cast<int>(std::fmod(time,clip.count/20.f)*20)%clip.count;
        if(type(k)==Tower::Watchman && spin<0) frame=(clip.count-frame)%clip.count;
        return clip.start+frame;
    }
    float iconRotation(int k) const {
        switch(type(k)){
            case Tower::Sentinel: return board().sentinelHeading*45.f;
            case Tower::Needle: return board().needleHeading*15.f;
            case Tower::Floodlight: return floodAim*45.f;
            case Tower::Twins: return offset*45.f;
            default: return 0;
        }
    }
    float width(int k) const {
        switch(type(k)) {
            case Tower::Sentinel: return Pi/4;
            case Tower::Needle: return 14*Pi/180;
            case Tower::Floodlight: return 2*Pi/3;
            case Tower::Twins: return Pi/6;
            case Tower::Watchman: return 35*Pi/180;
            case Tower::Tracker: return Pi/3;
            case Tower::Scanner: return Pi/9;
            default: return 2*Pi;
        }
    }
    float range(int k) const {
        const float difficulty=(1.f+.02f*(level/10))*(hardMode?1.1f:1.f);
        switch(type(k)) {
            case Tower::Needle: return 470*difficulty;
            case Tower::Watchman: return 350*difficulty;
            case Tower::Beacon: return 108*difficulty;
            case Tower::Floodlight: return 160*difficulty;
            case Tower::Strobe: return 195*difficulty;
            case Tower::Tracker: return 270*difficulty;
            case Tower::Scanner: return 365*difficulty;
            case Tower::Pulse: return 250*difficulty;
            default: return 255*difficulty;
        }
    }
    // A hanging moving shadow screen and a mirror clip the same rays
    // used by both rendering and exposure. Mirrors shed one reflected ray.
    float reachFrom(Point p,Point d,float limit,int ignoreMirror=-1,bool omitMirrors=false) const {
        for(Box b:board().walls) limit=clipRay(p,d,limit,b);
        if(advanced) for(int i=0;i<featureCount;i++){
            const FeatureKind kind=features[i].kind;
            if(kind==FeatureKind::Shadow || (kind==FeatureKind::Mirror && !omitMirrors && i!=ignoreMirror)
                || ((kind==FeatureKind::Gate || kind==FeatureKind::TimedGate) && !featureOpenForRay(i)))
                limit=clipRay(p,d,limit,featureBounds(i));
        }
        return limit;
    }
    // Light switches must not recursively query their gates while tracing.
    bool featureOpenForRay(int i) const {
        const Feature& f=features[i];
        if(f.kind==FeatureKind::TimedGate) return featureOpen(i);
        return f.link>=0 && f.link<featureCount && features[f.link].state>0;
    }
    float reach(int k,Point d) const {
        if(k<0 || k>=board().count || pad[k]<0 || pad[k]>=board().padCount()) return 0;
        return reachFrom(board().pads[pad[k]],d,range(k));
    }
    float pulseRadius(int k) const {return range(k)*std::fmod(time+.5f,3.f)/3.f;}
    static constexpr float pulseThickness=27.f;
    bool directHit(int k,Point point,bool omitMirrors=false,float tolerance=0) const {
        if(k<0 || k>=board().count || pad[k]<0 || !lit(k)) return false;
        const Point origin=board().pads[pad[k]],d=point-origin;
        const float r=d.length(),a=angle(k);
        float projection=d.x*std::cos(a)+d.y*std::sin(a);
        if(type(k)==Tower::Twins) projection=std::abs(projection);
        if(type(k)==Tower::Pulse && std::abs(r-pulseRadius(k))>pulseThickness*.5f+tolerance) return false;
        if(r<=0) return true;
        if(r>range(k)+tolerance || (width(k)<2*Pi && projection+tolerance<r*std::cos(width(k)/2))) return false;
        return r<=reachFrom(origin,d*(1/r),range(k)+tolerance,-1,omitMirrors)+.01f;
    }
    bool reflectedBeam(int k,int i,Point& origin,Point& dir,float& distance) const {
        if(!advanced || k<0 || k>=board().count || i<0 || i>=featureCount || features[i].kind!=FeatureKind::Mirror || pad[k]<0 || type(k)==Tower::Pulse) return false;
        origin=features[i].center();
        if(!directHit(k,origin,true)) return false;
        const Point delta=origin-board().pads[pad[k]];const float len=delta.length();
        if(len<1) return false;
        const Point incoming=delta*(1/len),normal=features[i].axis;
        dir=incoming-normal*(2*dot(incoming,normal));
        distance=reachFrom(origin,dir,std::max(0.f,range(k)-len)*.8f,i);
        return distance>2;
    }
    bool beamHit(int k,Point point,float tolerance=0) const {
        if(directHit(k,point,false,tolerance)) return true;
        if(advanced) for(int i=0;i<featureCount;i++){
            Point origin{},dir{};float distance=0;
            if(!reflectedBeam(k,i,origin,dir,distance)) continue;
            const Point d=point-origin;const float along=dot(d,dir);
            if(along>=0 && along<=distance+tolerance && std::abs(d.x*dir.y-d.y*dir.x)<10+tolerance) return true;
        }
        return false;
    }
    bool pointLit(Point point) const {
        for(int k=0;k<board().count;k++) if(beamHit(k,point)) return true;
        return false;
    }
    bool nearLight(Point point,float margin=15.f) const {
        for(int k=0;k<board().count;k++) if(!beamHit(k,point) && beamHit(k,point,margin)) return true;
        return false;
    }
    float damage() const {
        if(sheltered() && !pulling()) return 0;
        float rate=0;
        for(int k=0;k<board().count;k++) if(beamHit(k,ball)) {
            switch(type(k)) {
                case Tower::Needle: rate+=55; break;
                case Tower::Floodlight: rate+=15; break;
                case Tower::Watchman: rate+=25; break;
                case Tower::Strobe: rate+=35; break;
                case Tower::Tracker: rate+=24;break;
                case Tower::Scanner: rate+=32;break;
                case Tower::Pulse: rate+=28;break;
                default: rate+=20;
            }
        }
        return rate*(1.f+.03f*(level/10))*(hardMode?1.20f:1.f);
    }
    void step(Point tilt,float dt) {
        if(!std::isfinite(dt) || dt<=0) return;
        if(phase==Phase::Build) { if(previewCycle) time=std::fmod(time+dt,40.f); return; }
        if(phase!=Phase::Run) return;
        if(!std::isfinite(tilt.x) || !std::isfinite(tilt.y)) tilt={};
        tilt=tilt*(1/std::max(1.f,tilt.length()));
        // Protect callers outside the render loop from oversized integration steps.
        if(dt>1.f/60){
            const int slices=static_cast<int>(std::ceil(std::min(dt,.25f)*120));
            const float small=std::min(dt,.25f)/slices;
            for(int j=0;j<slices && phase==Phase::Run;j++) step(tilt,small);
            return;
        }
        time+=dt;
        if(crossing>=0) {
            progress=std::min(1.f,progress+dt/crossingSeconds);
            const Point center=activeSite().center();
            if(sheltered()){
                const Point mouth=center-direction*24;
                if(pulling()){
                    const float t=progress/pullFraction;
                    ball=captureOrigin+(mouth-captureOrigin)*(t*t);
                } else {
                    const float t=(progress-pullFraction)/(1.f-pullFraction);
                    ball=mouth+direction*(48*t*(.4f+.6f*t));
                }
            } else if(airborne()) ball=captureOrigin+(landing-captureOrigin)*progress;
            if(progress>=1) {
                usedRamp|=airborne();
                usedPipe|=sheltered();
                velocity=direction*(crossingExitSpeed>0?crossingExitSpeed:airborne()?100.f+launchHeight:sheltered()?150.f:65.f);
                crossing=-1;
            }
        } else {
            roll(tilt,dt);
        }
        updateMechanics(dt);
        const float harm=damage();
        if(harm>0){
            for(int k=0;k<board().count;k++) if(beamHit(k,ball)) {lastDamageTower=k;break;}
        }
        health=std::max(0.f,health-harm*dt);
        if(health<=0) phase=Phase::Lost;
        else if(crossing<0 && (ball-Goal).length()<26 && (!rescueMode || rescueCollected)) phase=Phase::Won;
    }
    void roll(Point tilt,float dt) {
        float acceleration=1420.f, friction=3.8f, elasticity=.25f;
        Point force{};
        if(advanced){
            elasticity=.35f;
            for(int i=0;i<featureCount;i++){
                const Feature& f=features[i];
                if(f.bounds.contains(ball)) switch(f.kind){
                    case FeatureKind::Ice: acceleration=1300;friction=1.8f;elasticity=.62f;break;
                    case FeatureKind::Rubber: acceleration=1630;friction=5.5f;elasticity=.16f;break;
                    case FeatureKind::Gravel: acceleration=1150;friction=6.3f;elasticity=.18f;break;
                    case FeatureKind::Conveyor: force=force+f.axis*340.f;break;
                    default:break;
                }
                if(f.kind==FeatureKind::Magnet){
                    const Point d=f.center()-ball; const float dist=d.length();
                    if(dist>2 && dist<100) force=force+d*(f.axis.x*620.f*(1-dist/100.f)/dist);
                }
            }
        }
        velocity=(velocity+(tilt*acceleration+force)*dt)*(1-friction*dt);
        if(advanced && velocity.length()>650) velocity=velocity*(650.f/velocity.length());
        auto move=[&](float& position,float& speed,float bound){
            float old=position;
            position+=speed*dt;
            bool hit=position<10 || position>bound-10;
            for(Box b:board().walls) if(b.w) hit|=Box{b.x-10,b.y-10,b.w+20,b.h+20}.contains(ball);
            for(int i:pad) if(i>=0) hit|=(ball-board().pads[i]).length()<24;
            if(advanced) for(int i=0;i<featureCount;i++){
                const Feature& f=features[i];
                if(!isGateFeature(f.kind) || featureOpen(i)) continue;
                if(f.kind==FeatureKind::OneWay && dot(velocity,f.axis)>=0) continue;
                const Box gate=inflate(featureBounds(i),10);
                if(gate.contains(ball)){
                    // Let a player already inside a closing gate leave it.
                    Point previous=ball;if(&position==&ball.x) previous.x=old;else previous.y=old;
                    if(!gate.contains(previous) || (ball-f.center()).length()<(previous-f.center()).length()) hit=true;
                }
            }
            if(hit) { position=old; if(advanced && std::abs(speed)>80) bouncePulse=.18f; speed*=-elasticity; }
        };
        move(ball.x,velocity.x,WorldWidth);
        move(ball.y,velocity.y,WorldHeight);
        if(advanced && reboundPlaced && reboundCooldown<=0 && (ball-reboundSite).length()<22 && velocity.length()>65){
            const float speed=velocity.length();
            Point aim=tilt.length()>.25f?tilt*(1/tilt.length()):Point{-velocity.y/speed,velocity.x/speed};
            velocity=aim*std::min(620.f,speed*1.35f+90.f);usedRebound=true;reboundCooldown=1.15f;bouncePulse=.25f;
        }
        // Head-on engagement requires an installed add-on. Ordinary walls stay solid.
        for(int site:{ramp,pipe}) {
            if(site<0) continue;
            const Crossing& gate=site==0?rampSite:pipeSite;
            Point d=ball-gate.center();
            Point axis=gate.axis();
            float along=d.x*axis.x+d.y*axis.y;
            float lateral=d.x*axis.y-d.y*axis.x;
            float speed=velocity.x*axis.x+velocity.y*axis.y;
            if(std::abs(along)<=(site==1?31.f:25.f) && std::abs(lateral)<=10 && speed*along<0) {
                crossing=site;
                usedRamp|=airborne();
                usedPipe|=sheltered();
                direction=axis*(along<0?1.f:-1.f);
                progress=0;
                captureOrigin=ball;
                const float momentum=std::clamp((std::abs(speed)-25.f)/260.f,0.f,1.f);
                if(airborne()){
                    float distance=74.f+52.f*momentum;
                    launchHeight=27.f+62.f*momentum;
                    crossingSeconds=.55f+.33f*momentum;
                    crossingExitSpeed=100.f+launchHeight;
                    if(rampStyle==1){
                        // High arc: more visible airtime and controlled
                        // landing, but a shorter horizontal jump.
                        distance=68.f+38.f*momentum;
                        launchHeight=43.f+93.f*momentum;
                        crossingSeconds=.74f+.42f*momentum;
                        crossingExitSpeed=110.f+launchHeight*.35f;
                    } else if(rampStyle==2){
                        // Skimmer: fast low vault, reaches farther at low
                        // momentum but gives less time to react on landing.
                        distance=84.f+42.f*momentum;
                        launchHeight=16.f+25.f*momentum;
                        crossingSeconds=.34f+.20f*momentum;
                        crossingExitSpeed=180.f+launchHeight*.70f;
                    }
                    landing=gate.center()+direction*rampReach(gate,direction,distance);
                    pullFraction=.25f;
                } else if(sheltered()){
                    launchHeight=0;
                    crossingSeconds=.45f;pullFraction=.25f;crossingExitSpeed=150.f;
                    if(pipeStyle==1){
                        // Steady: less exposed pull, longer sheltered
                        // transit and gentler exit for precision steering.
                        crossingSeconds=.68f;pullFraction=.12f;crossingExitSpeed=110.f;
                    } else if(pipeStyle==2){
                        // Turbo: same safe tunnel, quicker journey with
                        // an energetic exit that demands quick steering.
                        crossingSeconds=.32f;pullFraction=.35f;crossingExitSpeed=250.f;
                    }
                } else{
                    crossingSeconds=.85f;launchHeight=0;pullFraction=.25f;crossingExitSpeed=65.f;
                }
                velocity={};
                return;
            }
        }
    }
};
}

