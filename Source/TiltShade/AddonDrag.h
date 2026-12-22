#pragma once
#include "Maze.h"

namespace Shade {
// Drag state never changes inventory or an existing placement until a
// validated release; an invalid drop leaves the original item intact.
struct AddonDrag {
    bool active=false,jump=true,fromTray=false,moving=false,valid=false;
    Point origin{},cursor{};
    Crossing candidate{};
    bool begin(const Maze& game,bool isRamp,bool inventory,Point at,const Supplies& stock){
        if(game.phase!=Phase::Build || (isRamp?stock.ramps:stock.pipes)<=0) return false;
        if(!inventory && (isRamp?game.ramp:game.pipe)<0) return false;
        active=true; jump=isRamp; fromTray=inventory;
        moving=valid=false; origin=cursor=at; candidate=Crossing{};
        return true;
    }
    void update(const Maze& game,Point at){
        if(!active) return;
        if(!std::isfinite(at.x) || !std::isfinite(at.y)){valid=false;return;}
        cursor=at;
        moving|=(cursor-origin).length()>=8;
        valid=moving && game.addonCandidate(cursor,jump,candidate);
    }
    bool release(Maze& game,const Supplies& stock,bool overBoard,bool overTray){
        bool changed=false;
        if(active && moving && game.phase==Phase::Build){
            if(!fromTray && overTray){
                game.removeAddon(jump); changed=true;
            } else if(overBoard && valid){
                changed=game.placeAddon(cursor,jump,stock);
            }
        }
        *this=AddonDrag{};
        return changed;
    }
    void cancel(){*this=AddonDrag{};}
};
}

