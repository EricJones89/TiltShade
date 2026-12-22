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
    void update(const Maze& game,Point point) {
        if(tower<0) return;
        if(!std::isfinite(point.x) || !std::isfinite(point.y)){target=replacing=-1;return;}
        cursor=point;
        moving|=(point-origin).length()>=10;
        if(!moving) return;
        target=replacing=-1;
        int nearest=-1;
        float distance=42;
        for(int i=0;i<game.board().padCount();i++){
            const float d=(point-game.board().pads[i]).length();
            if(d<distance){distance=d;nearest=i;}
        }
        if(nearest<0) return;
        int occupant=-1;
        for(int k=0;k<game.board().count;k++)
            if(game.pad[k]==nearest && k!=tower) occupant=k;
        // An unused option can replace an installed light in one
        // gesture. Moving an already-installed light never evicts one.
        if(occupant>=0 && game.pad[tower]>=0) return;
        if((occupant<0 && !game.canPlace(tower)) || !game.towerPadAvailable(nearest)) return;
        replacing=occupant;
        target=nearest;
    }
    void release(Maze& game,bool overTray=false) {
        if(tower>=0 && game.phase==Phase::Build){
            if(moving && overTray && source>=0) game.removeTower(tower);
            else if(!moving && source>=0 && game.pad[tower]==source) game.place(source);
            else if(moving && target>=0 && target!=game.pad[tower])
                game.installTower(tower,target,replacing>=0 && game.pad[replacing]==target);
        }
        *this=TowerDrag{};
    }
};
}

