#include "../Source/TiltShade/AddonDrag.h"
#include "../Source/TiltShade/TowerDrag.h"
#include <cassert>
using namespace Shade;
int main(){
    Maze game;
    Supplies stock;
    for(int i=0;i<game.board().required;i++) game.place(i);
    assert(game.ready());
    const Point tray{WorldWidth+150,200};
    for(bool jump:{true,false}){
        AddonDrag drag;
        assert(!drag.begin(game,jump,true,tray,{0,0,true}));
        assert(drag.begin(game,jump,true,tray,stock));
        assert(!drag.release(game,stock,false,true));
        assert((jump?game.ramp:game.pipe)<0);
        Point first{},second{};
        Crossing firstSite{},secondSite{};
        bool gotFirst=false,gotSecond=false;
        for(float y=35;y<WorldHeight-35 && !gotSecond;y+=13){
            for(float x=35;x<WorldWidth-35;x+=13){
                Crossing candidate{};
                if(!game.addonCandidate({x,y},jump,candidate)) continue;
                if(!gotFirst){
                    first={x,y}; firstSite=candidate; gotFirst=true;
                } else if((candidate.center()-firstSite.center()).length()>110){
                    second={x,y}; secondSite=candidate; gotSecond=true; break;
                }
            }
        }
        assert(gotFirst && gotSecond);
        assert(drag.begin(game,jump,true,tray,stock));
        drag.update(game,first);
        assert(drag.valid && drag.moving && (jump?game.ramp:game.pipe)<0);
        assert(drag.release(game,stock,true,false));
        assert((jump?game.ramp:game.pipe)>=0);
        const Crossing placed=jump?game.rampSite:game.pipeSite;
        assert((placed.center()-firstSite.center()).length()<.01f);
        assert(drag.begin(game,jump,false,placed.center(),stock));
        drag.update(game,{-50,-50});
        assert(!drag.valid);
        assert(!drag.release(game,stock,false,false));
        assert(((jump?game.rampSite:game.pipeSite).center()-placed.center()).length()<.01f);
        assert(drag.begin(game,jump,false,placed.center(),stock));
        drag.update(game,second);
        assert(drag.valid);
        assert(drag.release(game,stock,true,false));
        const Crossing relocated=jump?game.rampSite:game.pipeSite;
        assert((relocated.center()-placed.center()).length()>110);
        assert((relocated.center()-secondSite.center()).length()<.01f);
        assert(drag.begin(game,jump,false,relocated.center(),stock));
        drag.update(game,tray);
        assert(drag.release(game,stock,false,true));
        assert((jump?game.ramp:game.pipe)<0 && !drag.active);
        assert(stock.ramps==3 && stock.pipes==3);
    }
    // A second add-on can coexist, but an overlapping relocation cannot
    // overwrite it or permit a tower into its protected approach lane.
    Crossing rampSite{},pipeSite{};
    bool rampPlaced=false,pipePlaced=false;
    for(float y=40;y<WorldHeight && !rampPlaced;y+=20)
        for(float x=40;x<WorldWidth;x+=20)
            if(game.placeAddon({x,y},true,stock)){rampPlaced=true;break;}
    assert(rampPlaced);
    rampSite=game.rampSite;
    for(float y=40;y<WorldHeight && !pipePlaced;y+=20)
        for(float x=40;x<WorldWidth;x+=20)
            if((Point{x,y}-rampSite.center()).length()>100 && game.placeAddon({x,y},false,stock)){pipePlaced=true;break;}
    assert(pipePlaced && game.ramp>=0 && game.pipe>=0);
    pipeSite=game.pipeSite;
    assert(!game.placeAddon(rampSite.center(),false,stock));
    assert((game.pipeSite.center()-pipeSite.center()).length()<.01f);

    bool conflictTested=false;
    for(int level=0;level<LevelCount && !conflictTested;level++){
        Maze draft; draft.level=level;
        for(int i=0;i<draft.board().padCount();i++){
            const Point foundation=draft.board().pads[i];
            if(!draft.placeAddon(foundation,false,stock)) continue;
            if(draft.towerPadAvailable(i)){draft.removeAddon(false);continue;}
            TowerDrag light;
            light.begin(draft,0,{-100,0},true);
            light.update(draft,foundation);
            assert(light.target<0);
            light.release(draft);
            assert(draft.pad[0]<0);
            conflictTested=true;
            break;
        }
    }
    assert(conflictTested);
}

