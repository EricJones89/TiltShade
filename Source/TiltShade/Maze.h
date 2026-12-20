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
struct Level {
    Tower inventory[6];
    Box walls[21];
    const char* name;
    int count=3;
    Point pads[10]={{90,80},{90,330},{285,205},{310,335},{490,65},{490,270},{710,300}};
    Box pipe{440,160,100,75}, ramp{250,48,85,44};
};
constexpr Level Levels[]={
    {{Tower::Sentinel,Tower::Watchman,Tower::Beacon},
     {{180,0,28,280},{380,120,28,280},{580,0,28,280}},"First Light"},
    {{Tower::Floodlight,Tower::Beacon,Tower::Watchman},
     {{180,95,28,305},{380,0,28,275},{580,120,28,280},{0,250,105,26},{645,175,155,26}},"Backwash"},
    {{Tower::Twins,Tower::Sentinel,Tower::Strobe},
     {{165,0,28,300},{375,115,28,285},{560,0,28,305},{0,250,100,25},{670,200,130,25}},"Twin Reefs"},
    {{Tower::Strobe,Tower::Floodlight,Tower::Twins},
     {{175,105,28,295},{375,0,28,295},{565,105,28,295},{283,115,92,25},{473,224,92,20}},"Flash Point"},
    {{Tower::Watchman,Tower::Twins,Tower::Strobe},
     {{175,0,28,305},{370,100,28,300},{565,0,28,310},{0,260,112,25},{650,160,150,25}},"Night Watch"},
#include "Campaign.inl"
};
constexpr int LevelCount=sizeof(Levels)/sizeof(Level);
constexpr Point Goal{735,60};

constexpr float Pi=3.14159265f;
enum class Phase { Build, Run, Paused, Won, Lost };
struct Maze {
    Phase phase=Phase::Build;
    int level=0;
    const Level& board() const { return Levels[level]; }
    Tower type(int k) const { return Levels[level].inventory[k]; }
    int pad[6]={-1,-1,-1,-1,-1,-1}, selected=0, aim=0, floodAim=0, spin=1, offset=0;
    Point ball{55,195}, velocity{};
    float health=100, time=0;
    bool ready() const { return std::find(pad,pad+board().count,-1)==pad+board().count; }
    void place(int i) {
        if(phase!=Phase::Build || i<0 || i>=board().count+4) return;
        for(int k=0;k<board().count;k++) if(pad[k]==i) {
            selected=k;
            if(type(k)==Tower::Sentinel) aim=(aim+1)%8;
            if(type(k)==Tower::Floodlight) floodAim=(floodAim+2)%8;
            if(type(k)==Tower::Twins) offset=(offset+1)%4;
            if(type(k)==Tower::Watchman) spin=-spin;
            return;
        }
        pad[selected]=i;
        for(int k=0;k<board().count;k++) if(pad[k]<0) { selected=k; break; }
    }
    void reset(bool run) {
        ball=level<5?Point{55,195}:Point{50,250}; velocity={}; health=100; time=0;
        phase=run && ready()?Phase::Run:Phase::Build;
    }
    bool lit(int k) const {
        return type(k)!=Tower::Strobe || std::fmod(time,5.f)<2;
    }
    float angle(int k) const {
        if(type(k)==Tower::Watchman) return spin*time*Pi/4;
        if(type(k)==Tower::Twins) return (offset+time)*Pi/4;
        return (type(k)==Tower::Floodlight?floodAim:aim)*Pi/4;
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
        switch(type(k)) {
            case Tower::Watchman: return 350;
            case Tower::Beacon: return 108;
            case Tower::Floodlight: return 160;
            case Tower::Strobe: return 195;
            default: return 255;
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
        if(board().pipe.contains(ball)) return 0;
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
        return rate;
    }
    void step(Point tilt,float dt) {
        if(phase==Phase::Build) { time+=dt; return; }
        if(phase!=Phase::Run) return;
        time+=dt;
        if(board().ramp.contains(ball)) tilt.x+=0.7f;
        velocity=(velocity+tilt*(850*dt))*(1-4*dt);
        auto move=[&](float& position,float& speed,float bound){
            float old=position;
            position+=speed*dt;
            bool hit=position<10 || position>bound-10;
            for(Box b:Levels[level].walls) if(b.w) hit|=Box{b.x-10,b.y-10,b.w+20,b.h+20}.contains(ball);
            for(int i:pad) if(i>=0) hit|=(ball-board().pads[i]).length()<24;
            if(hit) { position=old; speed*=-0.25f; }
        };
        move(ball.x,velocity.x,800);
        move(ball.y,velocity.y,400);
        health=std::max(0.f,health-damage()*dt);
        if(health<=0) phase=Phase::Lost;
        else if((ball-Goal).length()<26) phase=Phase::Won;
    }
};
}
