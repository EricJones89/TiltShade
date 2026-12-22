#pragma once
#include <algorithm>
#include <cmath>

namespace Shade {
struct Point {
    float x,y;
    Point operator+(Point b) const { return {x+b.x,y+b.y}; }
    Point operator-(Point b) const { return {x-b.x,y-b.y}; }
    Point operator*(float k) const { return {x*k,y*k}; }
    float length() const { return std::hypot(x,y); }
};
struct Box {
    float x,y,w,h;
    bool contains(Point p) const { return p.x>=x && p.x<=x+w && p.y>=y && p.y<=y+h; }
};
enum class Tower { Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe, Needle };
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
    #ifdef SHADE_DESIGN_SIM
    const Level* designBoard=nullptr;
#endif
    const Level& board() const {
#ifdef SHADE_DESIGN_SIM
        if(designBoard) return *designBoard;
#endif
        return Levels[level];
    }
    Tower type(int k) const { return board().inventory[k]; }
    int pad[MaxTowerTypes]={-1,-1,-1,-1,-1,-1,-1}, selected=0, floodAim=0, spin=1, offset=0;
    Point ball=Start, velocity{};
    float health=100, time=0;
    int ramp=-1, pipe=-1, crossing=-1;
    Crossing rampSite{}, pipeSite{};
    Point landing{};
    bool usedRamp=false, usedPipe=false;
    float progress=0;
    Point direction{}, captureOrigin{};
    float crossingSeconds=.85f, launchHeight=0;
    bool pulling() const { return sheltered() && progress<.25f; }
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
        if(phase!=Phase::Build || !std::isfinite(at.x) || !std::isfinite(at.y) || at.x<0 || at.y<0 || at.x>WorldWidth || at.y>WorldHeight) return false;
        const auto accepts=[&](const Crossing& site) {
            if((site.center()-Start).length()<48 || (site.center()-Goal).length()<48) return false;
            const Crossing& other=jump?pipeSite:rampSite;
            if((jump?pipe:ramp)>=0 && (other.center()-site.center()).length()<72) return false;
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
        if((jump?stock.ramps:stock.pipes)<=0 || !addonCandidate(at,jump,site)) return false;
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
        usedRamp=usedPipe=false; crossing=-1; progress=0; launchHeight=0; landing={}; direction={}; captureOrigin={}; ball=Start; velocity={}; health=100; time=0;
        phase=run && ready()?Phase::Run:Phase::Build;
    }
    bool fixedHeading(int k) const {return type(k)==Tower::Sentinel || type(k)==Tower::Needle;}
    bool lit(int k) const {
        return type(k)!=Tower::Strobe || std::fmod(time,5.f)<2;
    }
    float angle(int k) const {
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
        const auto clip=clips[static_cast<int>(type(k))];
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
            default: return 2*Pi;
        }
    }
    float range(int k) const {
        const float difficulty=1.f+.02f*(level/10);
        switch(type(k)) {
            case Tower::Needle: return 470*difficulty;
            case Tower::Watchman: return 350*difficulty;
            case Tower::Beacon: return 108*difficulty;
            case Tower::Floodlight: return 160*difficulty;
            case Tower::Strobe: return 195*difficulty;
            default: return 255*difficulty;
        }
    }
    // Clip a ray against each wall using the two axis intervals.
    float reach(int k,Point d) const {
        Point p=board().pads[pad[k]];
        float limit=range(k);
        for(Box b:board().walls) {
            if(!b.w) continue;
            float lo=0,hi=limit;
            auto clip=[&](float a,float v,float size){
                if(std::abs(v)<1e-6f) return a<=0 && a+size>=0;
                float u=a/v,w=(a+size)/v;
                lo=std::max(lo,std::min(u,w));
                hi=std::min(hi,std::max(u,w));
                return lo<=hi;
            };
            if(clip(b.x-p.x,d.x,b.w) && clip(b.y-p.y,d.y,b.h)) limit=lo;
        }
        return limit;
    }
    float damage() const {
        if(sheltered() && !pulling()) return 0;
        float rate=0;
        for(int k=0;k<board().count;k++) if(pad[k]>=0 && lit(k)) {
            Point d=ball-board().pads[pad[k]];
            float r=d.length();
            float projection=d.x*std::cos(angle(k))+d.y*std::sin(angle(k));
            if(type(k)==Tower::Twins) projection=std::abs(projection);
            if(r>0 && (r>range(k) || (width(k)<2*Pi && projection<r*std::cos(width(k)/2))
                || r>reach(k,d*(1/r)))) continue;
            switch(type(k)) {
                case Tower::Needle: rate+=55; break;
                case Tower::Floodlight: rate+=15; break;
                case Tower::Watchman: rate+=25; break;
                case Tower::Strobe: rate+=35; break;
                default: rate+=20;
            }
        }
        return rate*(1.f+.03f*(level/10));
    }
    void step(Point tilt,float dt) {
        if(!std::isfinite(dt) || dt<=0) return;
        if(phase==Phase::Build) { time=std::fmod(time+dt,40.f); return; }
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
                    const float t=4*progress;
                    ball=captureOrigin+(mouth-captureOrigin)*(t*t);
                } else {
                    const float t=(progress-.25f)/.75f;
                    ball=mouth+direction*(48*t*(.4f+.6f*t));
                }
            } else if(airborne()) ball=captureOrigin+(landing-captureOrigin)*progress;
            if(progress>=1) {
                usedRamp|=airborne();
                usedPipe|=sheltered();
                velocity=direction*(airborne()?100.f+launchHeight:sheltered()?150.f:65.f);
                crossing=-1;
            }
        } else {
            roll(tilt,dt);
        }
        health=std::max(0.f,health-damage()*dt);
        if(health<=0) phase=Phase::Lost;
        else if(crossing<0 && (ball-Goal).length()<26) phase=Phase::Won;
    }
    void roll(Point tilt,float dt) {
        velocity=(velocity+tilt*(1420*dt))*(1-3.8f*dt);
        auto move=[&](float& position,float& speed,float bound){
            float old=position;
            position+=speed*dt;
            bool hit=position<10 || position>bound-10;
            for(Box b:board().walls) if(b.w) hit|=Box{b.x-10,b.y-10,b.w+20,b.h+20}.contains(ball);
            for(int i:pad) if(i>=0) hit|=(ball-board().pads[i]).length()<24;
            if(hit) { position=old; speed*=-0.25f; }
        };
        move(ball.x,velocity.x,WorldWidth);
        move(ball.y,velocity.y,WorldHeight);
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
                if(airborne()) landing=gate.center()+direction*rampReach(gate,direction,74.f+52.f*momentum);
                launchHeight=airborne()?27.f+62.f*momentum:0;
                crossingSeconds=airborne()?.55f+.33f*momentum:sheltered()?.45f:.85f;
                velocity={};
                return;
            }
        }
    }
};
}

