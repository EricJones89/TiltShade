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
constexpr Box Walls[]={{180,0,28,280},{380,120,28,280},{580,0,28,280}};
constexpr Point Pads[]={{90,80},{90,330},{285,205},{310,335},{490,65},{490,270},{710,300}};
constexpr Point Goal{735,60};
constexpr Box Pipe{440,160,100,75}, Ramp{250,48,85,44};
constexpr float Pi=3.14159265f;
enum class Phase { Build, Run, Won, Lost };
struct Maze {
    Phase phase=Phase::Build;
    int pad[3]={-1,-1,-1}, selected=0, aim=0, spin=1;
    Point ball{55,195}, velocity{};
    float health=100, time=0;
    bool ready() const { return pad[0]>=0 && pad[1]>=0 && pad[2]>=0; }
    void place(int i) {
        if(phase!=Phase::Build || i<0 || i>=7) return;
        for(int k=0;k<3;k++) if(pad[k]==i) {
            selected=k;
            if(k==0) aim=(aim+1)%8;
            if(k==1) spin=-spin;
            return;
        }
        pad[selected]=i;
        for(int k=0;k<3;k++) if(pad[k]<0) { selected=k; break; }
    }
    void reset(bool run) {
        ball={55,195}; velocity={}; health=100; time=0;
        phase=run && ready()?Phase::Run:Phase::Build;
    }
    float angle(int k) const { return k==0?aim*Pi/4:spin*time*Pi/4; }
    float width(int k) const { return k==0?Pi/4:k==1?35*Pi/180:2*Pi; }
    float range(int k) const { return k==0?255:k==1?350:108; }
    // Clip a ray against each wall using the two axis intervals.
    float reach(int k,Point d) const {
        Point p=Pads[pad[k]];
        float limit=range(k);
        for(Box b:Walls) {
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
        if(Pipe.contains(ball)) return 0;
        float rate=0;
        for(int k=0;k<3;k++) if(pad[k]>=0) {
            Point d=ball-Pads[pad[k]];
            float r=d.length();
            if(r==0 || ((k==2 || d.x*std::cos(angle(k))+d.y*std::sin(angle(k))>=r*std::cos(width(k)/2))
                && r<=reach(k,d*(1/r)))) rate+=k==1?25:20;
        }
        return rate;
    }
    void step(Point tilt,float dt) {
        if(phase==Phase::Build) { time+=dt; return; }
        if(phase!=Phase::Run) return;
        time+=dt;
        if(Ramp.contains(ball)) tilt.x+=0.7f;
        velocity=(velocity+tilt*(850*dt))*(1-4*dt);
        auto move=[&](float& position,float& speed,float bound){
            float old=position;
            position+=speed*dt;
            bool hit=position<10 || position>bound-10;
            for(Box b:Walls) hit|=Box{b.x-10,b.y-10,b.w+20,b.h+20}.contains(ball);
            for(int i:pad) hit|=(ball-Pads[i]).length()<24;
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
