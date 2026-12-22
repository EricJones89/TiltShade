#include "../Source/TiltShade/SupplyProgress.h"
#include <cassert>
int main(){
    using Shade::SupplyProgress;
    SupplyProgress s;
    constexpr auto interval=SupplyProgress::Interval;
    constexpr std::int64_t t=100000;
    s.refresh(t);
    assert(s.ramps==3 && s.pipes==3 && s.nextSupplyIn(t)==interval);
    auto loaded=s;
    loaded.refresh(t-700);
    assert(loaded.ramps==3 && loaded.refillAt==t+interval);
    loaded.refresh(t+interval);
    assert(loaded.ramps==4 && loaded.pipes==4 && loaded.nextSupplyIn(t+interval)==interval);
    loaded.ramps=8;
    loaded.refresh(t+8*interval);
    assert(loaded.ramps==8 && loaded.pipes==5 && loaded.refillAt==0);
    assert(loaded.finish(0,true,true,t+8*interval));
    assert(loaded.ramps==8 && loaded.pipes==4 && loaded.hasCleared(0));
    assert(!loaded.finish(0,false,false,t+8*interval));
    assert(loaded.ramps==8 && loaded.pipes==4);
    assert(loaded.finish(9,false,false,t+8*interval));
    assert(loaded.ramps==9 && loaded.pipes==6 && loaded.refillAt==0);
    loaded.ramps=loaded.pipes=0;
    assert(!loaded.finish(9,true,true,t+8*interval));
    assert(loaded.ramps==0 && loaded.pipes==0);
    assert(loaded.finish(59,false,false,t+8*interval));
    assert(loaded.hasCleared(59) && !loaded.hasCleared(60));
}
