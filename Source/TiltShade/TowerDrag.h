#pragma once
#include "Maze.h"

namespace Shade {
struct TowerDrag {
    int tower=-1, source=-1, target=-1;
    Point origin{}, cursor{};
    bool moving=false;

    void begin(Maze& game,int index,Point point,bool fromTray) {
        if(game.phase!=Phase::Build || index<0 || index>=game.board().count) return;
        tower=game.selected=index;
        source=fromTray?-1:game.pad[index];
        origin=cursor=point;
        moving=false;
        target=-1;
    }
    void update(const Maze& game,Point point) {
        if(tower<0) return;
        cursor=point;
        moving|=(point-origin).length()>=10;
        if(!moving) return;
        target=-1;
        for(int i=0;i<game.board().count+4;i++){
            if((point-game.board().pads[i]).length()>42) continue;
            for(int k=0;k<game.board().count;k++)
                if(game.pad[k]==i && k!=tower) return;
            if(!game.towerPadAvailable(i)) return;
            target=i;
            return;
        }
    }
    void release(Maze& game) {
        if(tower>=0 && game.phase==Phase::Build){
            if(!moving && source>=0) game.place(source);
            if(moving && target>=0 && target!=game.pad[tower]) game.place(target);
        }
        *this=TowerDrag{};
    }
};
}
