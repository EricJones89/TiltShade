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
enum class Tower { Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe };
struct Crossing {
    float x,y,dx,dy;
    Point center() const { return {x,y}; }
    Point axis() const { return {dx,dy}; }
};
struct Level {
    Tower inventory[6];
    Box walls[64];
    const char* name;
    int count=3;
    Point pads[10];
    Crossing sites[4];
    int sentinelHeading=0;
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
    const Level& board() const { return Levels[level]; }
    Tower type(int k) const { return Levels[level].inventory[k]; }
    int pad[6]={-1,-1,-1,-1,-1,-1}, selected=0, floodAim=0, spin=1, offset=0;
    Point ball=Start, velocity{};
    float health=100, time=0;
    int ramp=-1, pipe=-1, crossing=-1;
    bool usedRamp=false, usedPipe=false;
    float progress=0;
    Point direction{}, captureOrigin{};
    float crossingSeconds=.85f, launchHeight=0;
    bool pulling() const { return sheltered() && progress<.25f; }
    float airHeight() const { return airborne()?4*launchHeight*progress*(1-progress):0; }
    bool airborne() const { return crossing>=0 && crossing==ramp; }
    bool sheltered() const { return crossing>=0 && crossing==pipe; }
    int remaining() const {
        return int(std::count(pad,pad+board().count,-1));
    }
    bool ready() const { return remaining()==0; }
    void equip(int site,bool jump,const Supplies& stock) {
        if(phase!=Phase::Build || site<0 || site>=4) return;
        int& choice=jump?ramp:pipe;
        int& other=jump?pipe:ramp;
        if(choice==site) { choice=-1; return; }
        if((jump?stock.ramps:stock.pipes)<=0) return;
        if(other==site) other=-1;
        choice=site;
    }
    void place(int i) {
        if(phase!=Phase::Build || i<0 || i>=board().count+4) return;
        for(int k=0;k<board().count;k++) if(pad[k]==i) {
            selected=k;
            if(type(k)==Tower::Floodlight) floodAim=(floodAim+2)%8;
            if(type(k)==Tower::Twins) offset=(offset+1)%4;
            if(type(k)==Tower::Watchman) spin=-spin;
            return;
        }
        pad[selected]=i;
        for(int k=0;k<board().count;k++) if(pad[k]<0) { selected=k; break; }
    }
    void reset(bool run) {
        usedRamp=usedPipe=false; crossing=-1; progress=0; ball=Start; velocity={}; health=100; time=0;
        phase=run && ready()?Phase::Run:Phase::Build;
    }
    bool lit(int k) const {
        return type(k)!=Tower::Strobe || std::fmod(time,5.f)<2;
    }
    float angle(int k) const {
        if(type(k)==Tower::Watchman) return spin*time*Pi/4;
        if(type(k)==Tower::Twins) return (offset+time)*Pi/4;
        if(type(k)==Tower::Sentinel) return board().sentinelHeading*Pi/4;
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
            case Tower::Floodlight: return floodAim*45.f;
            case Tower::Twins: return offset*45.f;
            default: return 0;
        }
    }
    float width(int k) const {
        switch(type(k)) {
            case Tower::Sentinel: return Pi/4;
            case Tower::Floodlight: return 2*Pi/3;
            case Tower::Twins: return Pi/6;
            case Tower::Watchman: return 35*Pi/180;
            default: return 2*Pi;
        }
    }
    float range(int k) const {
        const float difficulty=1.f+.02f*(level/10);
        switch(type(k)) {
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
        for(Box b:Levels[level].walls) {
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
            if(r>0 && ((width(k)<2*Pi && projection<r*std::cos(width(k)/2))
                || r>reach(k,d*(1/r)))) continue;
            switch(type(k)) {
                case Tower::Floodlight: rate+=15; break;
                case Tower::Watchman: rate+=25; break;
                case Tower::Strobe: rate+=35; break;
                default: rate+=20;
            }
        }
        return rate*(1.f+.03f*(level/10));
    }
    void step(Point tilt,float dt) {
        if(phase==Phase::Build) { time+=dt; return; }
        if(phase!=Phase::Run) return;
        time+=dt;
        if(crossing>=0) {
            progress=std::min(1.f,progress+dt/crossingSeconds);
            const Point center=board().sites[crossing].center();
            if(sheltered()){
                const Point mouth=center-direction*24;
                if(pulling()){
                    const float t=4*progress;
                    ball=captureOrigin+(mouth-captureOrigin)*(t*t);
                } else {
                    const float t=(progress-.25f)/.75f;
                    ball=mouth+direction*(48*t*(.4f+.6f*t));
                }
            } else if(airborne()) ball=captureOrigin+(center+direction*24-captureOrigin)*progress;
            else ball=center+direction*(48*progress-24);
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
        else if((ball-Goal).length()<26) phase=Phase::Won;
    }
    void roll(Point tilt,float dt) {
        velocity=(velocity+tilt*(1420*dt))*(1-3.8f*dt);
        auto move=[&](float& position,float& speed,float bound){
            float old=position;
            position+=speed*dt;
            bool hit=position<10 || position>bound-10;
            for(Box b:Levels[level].walls) if(b.w) hit|=Box{b.x-10,b.y-10,b.w+20,b.h+20}.contains(ball);
            for(int i:pad) if(i>=0) hit|=(ball-board().pads[i]).length()<24;
            if(hit) { position=old; speed*=-0.25f; }
        };
        move(ball.x,velocity.x,WorldWidth);
        move(ball.y,velocity.y,WorldHeight);
        // Only enter head-on. The 24-unit landing clears walls and tower bases.
        for(int site=0;site<4;site++) {
            const Crossing& gate=board().sites[site];
            Point d=ball-gate.center();
            Point axis=gate.axis();
            float along=d.x*axis.x+d.y*axis.y;
            float lateral=d.x*axis.y-d.y*axis.x;
            float speed=velocity.x*axis.x+velocity.y*axis.y;
            if(std::abs(along)<=(site==pipe?31.f:24.f) && std::abs(lateral)<=14 && speed*along<0) {
                crossing=site;
                direction=axis*(along<0?1.f:-1.f);
                progress=0;
                captureOrigin=ball;
                const float momentum=std::clamp((std::abs(speed)-25.f)/260.f,0.f,1.f);
                launchHeight=airborne()?27.f+62.f*momentum:0;
                crossingSeconds=airborne()?.55f+.33f*momentum:sheltered()?.45f:.85f;
                velocity={};
                return;
            }
        }
    }
};
}
