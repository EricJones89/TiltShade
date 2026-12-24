#pragma once
#include "Maze.h"

namespace Shade {
// Rendering and gameplay are independent: the same exact 120 Hz physics
// as the portable design simulator runs on 30, 60 or 120 Hz displays.
// A long interruption pauses the run, rather than teleporting the marble
// or burning its health while the app has no usable input.
struct RunClock {
    static constexpr double Step=1.0/120.0;
    static constexpr float Hitch=.25f;
    double pending=0;
    void reset(){pending=0;}
    void advance(Maze& game,Point tilt,float elapsed) {
        advance(game,tilt,elapsed,[](const Maze&,float){});
    }
    template<class Tick> void advance(Maze& game,Point tilt,float elapsed,Tick tick) {
        if(!std::isfinite(elapsed) || elapsed<=0) return;
        if(elapsed>Hitch){
            if(game.phase==Phase::Run) game.phase=Phase::Paused;
            reset();
            return;
        }
        if(game.phase!=Phase::Build && game.phase!=Phase::Run){reset();return;}
        pending+=elapsed;
        while(pending+1e-9>=Step){
            pending-=Step;
            const bool running=game.phase==Phase::Run;
            game.step(tilt,float(Step));
            if(running) tick(game,float(Step));
            if(game.phase!=Phase::Build && game.phase!=Phase::Run){reset();break;}
        }
        pending=std::max(0.0,pending);
    }
};

struct TiltInput {
    Point neutral{},filtered{};
    bool calibrated=false;
    void reset(){neutral=filtered={};calibrated=false;}
    static Point unit(Point p) {
        if(!std::isfinite(p.x) || !std::isfinite(p.y)) return {};
        return p*(1/std::max(1.f,p.length()));
    }
    Point sample(Point gravity,bool available,float elapsed,int sensitivity) {
        if(!available || !std::isfinite(gravity.x) || !std::isfinite(gravity.y)){
            reset();return {};
        }
        if(!calibrated){neutral=gravity;filtered={};calibrated=true;return {};}
        const float gain=sensitivity==0?2.7f:sensitivity==2?5.4f:4.f;
        Point raw{(gravity.x-neutral.x)*gain,(neutral.y-gravity.y)*gain};
        raw=unit(raw);
        const float length=raw.length();
        constexpr float dead=.055f;
        raw=length<=dead?Point{}:raw*((length-dead)/(length*(1-dead)));
        if(!std::isfinite(elapsed) || elapsed<=0 || elapsed>RunClock::Hitch){filtered={};return {};}
        const float alpha=1-std::exp(-elapsed/.055f);
        filtered=filtered+(raw-filtered)*alpha;
        if(raw.length()==0 && filtered.length()<.003f) filtered={};
        return unit(filtered);
    }
};
}
