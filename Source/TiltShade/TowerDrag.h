#pragma once
#include "Maze.h"

namespace Shade {
struct TowerDrag {
    int tower=-1, source=-1, target=-1, replacing=-1;
    Point origin{}, cursor{};
    bool moving=false;

    void begin(Maze& game,int index,Point point,bool fromTray) {
        if(game.phase!=Phase::Build || index<0 || index>=game.board().count) return;
        tower=game.selected=index;
        source=fromTray?-1:game.pad[index];
        origin=cursor=point;
        moving=false;
        target=replacing=-1;
    }
    static constexpr float SnapRadius=62.f, ReleaseRadius=74.f, SwitchMargin=12.f;
    // Identify a valid foundation without mutating the plan. This handles
    // both moving a placed light and swapping an unused option into a full quota.
    bool eligible(const Maze& game,int foundation,int& occupant) const {
        occupant=-1;
        if(tower<0 || tower>=game.board().count || game.phase!=Phase::Build || !game.towerPadAvailable(foundation)) return false;
        for(int k=0;k<game.board().count;k++)
            if(game.pad[k]==foundation && k!=tower) occupant=k;
        if(occupant>=0) return game.pad[tower]<0;
        return game.canPlace(tower);
    }
    void update(const Maze& game,Point point) {
        if(tower<0) return;
        if(!std::isfinite(point.x) || !std::isfinite(point.y)){target=replacing=-1;return;}
        cursor=point;
        moving|=(point-origin).length()>=10;
        if(!moving) return;
        // The tray is not a placement surface, even near a board-edge pad.
        if(point.x<0 || point.x>WorldWidth || point.y<0 || point.y>WorldHeight){
            target=replacing=-1;return;
        }
        const int previous=target;
        int previousOccupant=-1;
        const bool keep=previous>=0 && eligible(game,previous,previousOccupant)
            && (point-game.board().pads[previous]).length()<=ReleaseRadius;
        int nearest=-1, nearestOccupant=-1;
        float distance=SnapRadius;
        for(int i=0;i<game.board().padCount();i++){
            int occupant=-1;
            if(!eligible(game,i,occupant)) continue;
            const float d=(point-game.board().pads[i]).length();
            if(d<=distance){distance=d;nearest=i;nearestOccupant=occupant;}
        }
        // A magnetic snap is sticky until the finger clearly moves away,
        // or another usable foundation is meaningfully closer.
        if(keep && (nearest<0 || nearest==previous
            || distance+SwitchMargin>=(point-game.board().pads[previous]).length())){
            target=previous;replacing=previousOccupant;
        } else {
            target=nearest;replacing=nearestOccupant;
        }
    }
    void release(Maze& game,bool overTray=false) {
        if(tower>=0 && game.phase==Phase::Build){
            if(moving && overTray && source>=0) game.removeTower(tower);
            else if(!moving && source>=0 && game.pad[tower]==source) game.place(source);
            else if(moving && !overTray && target>=0 && target!=game.pad[tower])
                game.installTower(tower,target,replacing>=0 && game.pad[replacing]==target);
        }
        *this=TowerDrag{};
    }
};
}

