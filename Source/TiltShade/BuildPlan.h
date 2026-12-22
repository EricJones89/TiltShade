#pragma once
#include "Maze.h"
#include <array>
#include <cstdint>

namespace Shade {
// Save the last planning layout, never mid-flight state. On restore every
// foundation and add-on is checked against the current campaign geometry.
struct BuildPlan {
    int level=-1;
    std::array<int,MaxTowerTypes> pads{{-1,-1,-1,-1,-1,-1,-1}};
    int spin=1, floodAim=0, offset=0;
    std::array<std::uint16_t,4> gear{{65535,65535,65535,65535}};
    static BuildPlan capture(const Maze& m){
        BuildPlan p;p.level=m.level;p.spin=m.spin;p.floodAim=m.floodAim;p.offset=m.offset;
        for(int k=0;k<MaxTowerTypes;k++) p.pads[k]=m.pad[k];
        if(m.ramp>=0){p.gear[0]=quantize(m.rampSite.x);p.gear[1]=quantize(m.rampSite.y);}
        if(m.pipe>=0){p.gear[2]=quantize(m.pipeSite.x);p.gear[3]=quantize(m.pipeSite.y);}
        return p;
    }
    static std::uint16_t quantize(float coordinate){
        return static_cast<std::uint16_t>(std::clamp(std::lround(coordinate*10),0L,12000L));
    }
    bool operator==(const BuildPlan& p) const {
        return level==p.level && pads==p.pads && spin==p.spin && floodAim==p.floodAim && offset==p.offset && gear==p.gear;
    }
    bool usable() const {
        if(level<-1 || level>=LevelCount || (spin!=1 && spin!=-1) || floodAim<0 || floodAim>=8 || offset<0 || offset>=4) return false;
        for(int p:pads) if(p<-1 || p>=MaxFoundations) return false;
        for(int j=0;j<4;j+=2){
            if((gear[j]==65535)!=(gear[j+1]==65535)) return false;
            if(gear[j]!=65535 && (gear[j]>12000 || gear[j+1]>6000)) return false;
        }
        return true;
    }
    bool restore(Maze& m,const Supplies& stock) const {
        if(!usable() || level!=m.level || level<0) return false;
        Maze restored;restored.level=level;
        for(int k=0;k<MaxTowerTypes;k++) if(pads[k]>=0 && !restored.installTower(k,pads[k])) return false;
        restored.spin=spin;restored.floodAim=floodAim;restored.offset=offset;
        // A saved upgrade may no longer be affordable or valid after a
        // campaign update. Preserve the light plan and omit only that item.
        if(gear[0]!=65535) restored.placeAddon({gear[0]/10.f,gear[1]/10.f},true,stock);
        if(gear[2]!=65535) restored.placeAddon({gear[2]/10.f,gear[3]/10.f},false,stock);
        m=restored;
        return true;
    }
};
}
