#include "../Source/TiltShade/CampaignProgress.h"
#include <cassert>
#include <limits>
using namespace Shade;
int main(){
    CampaignProgress initial;
    assert(initial.totalStars()==0 && initial.lastLevel==0);
    const auto t=std::int64_t(200000);
    initial.finish(0,false,false,t);
    assert(initial.recordRun(0,99.999f,13.75f));
    assert(initial.records[0].stars()==2 && initial.records[0].milliseconds==13750);
    assert(!initial.recordRun(0,80,14));
    assert(initial.recordRun(0,100,20));
    assert(initial.records[0].stars()==3 && initial.records[0].milliseconds==13750);
    assert(initial.recordRun(0,60,12));
    assert(initial.records[0].stars()==3 && initial.records[0].milliseconds==12000);
    assert(!initial.recordRun(1,100,1) && !initial.recordRun(-1,90,1));
    assert(!initial.recordRun(0,100,std::numeric_limits<float>::quiet_NaN()));
    initial.lastLevel=7;initial.sensitivity=2;
    Maze draft;draft.level=7;
    for(int k=0;k<draft.board().required;k++) assert(draft.installTower(k,k));
    draft.spin=-1;draft.floodAim=4;draft.offset=2;
    bool installed=false;
    for(int y=100;y<WorldHeight && !installed;y+=50)
        for(int x=100;x<WorldWidth && !installed;x+=50)
            installed=draft.placeAddon({float(x),float(y)},true,{3,3,true});
    assert(installed);
    initial.plan=BuildPlan::capture(draft);
    const auto a=initial.encode(1);
    CampaignProgress restored;
    assert(CampaignProgress::decode(a.data(),a.size(),restored));
    assert(restored.revision==1 && restored.lastLevel==7 && restored.sensitivity==2);
    assert(restored.records[0].milliseconds==12000 && restored.totalStars()==3);
    Maze restoredDraft;restoredDraft.level=7;
    assert(restored.plan.restore(restoredDraft,{3,3,true}));
    assert(restoredDraft.ready() && restoredDraft.ramp>=0 && BuildPlan::capture(restoredDraft)==initial.plan);
    auto invalidPlan=restored.plan;invalidPlan.pads[1]=invalidPlan.pads[0];
    assert(!invalidPlan.restore(restoredDraft,{3,3,true}) && restoredDraft.ready());
    assert(restored.plan.restore(restoredDraft,{0,3,true}) && restoredDraft.ramp<0);
    assert(restored.ramps==initial.ramps && restored.pipes==initial.pipes && restored.refillAt==initial.refillAt);
    // Detect every single-byte corruption and every truncated payload.
    for(std::size_t n=0;n<a.size();n++){
        auto damaged=a;damaged[n]^=0x80;
        assert(!CampaignProgress::decode(damaged.data(),damaged.size(),restored));
        assert(restored.revision==1 && restored.lastLevel==7);
        assert(!CampaignProgress::decode(a.data(),n,restored));
    }
    // Version 3 used six inventory slots. Remove the new seventh slot
    // from a current encoded save and re-checksum the old payload.
    std::array<std::uint8_t,CampaignProgress::PreviousSize> v3{};
    constexpr std::size_t seventh=4+8+2+2+8+8+1+1+60*6+1+6;
    std::copy_n(a.begin(),seventh,v3.begin());
    std::copy(a.begin()+seventh+1,a.end(),v3.begin()+seventh);
    v3[3]=3;
    const auto v3Checksum=CampaignProgress::checksum(v3.data(),v3.size()-4);
    for(int i=0;i<4;i++)v3[v3.size()-4+i]=static_cast<std::uint8_t>(v3Checksum>>(8*i));
    assert(CampaignProgress::decode(v3.data(),v3.size(),restored));
    assert(restored.plan.pads[6]==-1 && restored.plan==initial.plan);
    Maze seven;seven.level=31;
    assert(seven.board().count==MaxTowerTypes && seven.type(6)==Tower::Needle);
    assert(seven.installTower(6,0));
    auto seventhSave=initial;seventhSave.lastLevel=31;seventhSave.plan=BuildPlan::capture(seven);
    auto current=seventhSave.encode(3);
    assert(CampaignProgress::decode(current.data(),current.size(),restored));
    assert(restored.plan.pads[6]==0);
    Maze sevenRestored;sevenRestored.level=31;
    assert(restored.plan.restore(sevenRestored,{3,3,true}) && sevenRestored.pad[6]==0);
    auto newer=initial;newer.finish(1,false,false,t+10);newer.recordRun(1,60,10);newer.lastLevel=2;
    auto b=newer.encode(2);
    CampaignProgress backup;
    assert(CampaignProgress::decode(b.data(),b.size(),backup) && backup.revision==2);
    b[16]^=1;
    assert(!CampaignProgress::decode(b.data(),b.size(),backup));
    assert(CampaignProgress::decode(a.data(),a.size(),restored) && restored.revision==1);
    const std::uint8_t v1[]={1,3,0,4,0,0};
    assert(CampaignProgress::decode(v1,sizeof(v1),restored) && restored.ramps==3 && restored.pipes==4);
    std::uint8_t v2[21]={2,7,0,9,0}; v2[13]=3;
    assert(CampaignProgress::decode(v2,sizeof(v2),restored));
    assert(restored.ramps==7 && restored.pipes==9 && restored.lastLevel==2 && restored.totalStars()==2);
    // A major clock rollback cannot leave the supply timer years away.
    CampaignProgress rollback;
    rollback.refresh(t+10*SupplyProgress::Interval);
    rollback.refresh(t);
    assert(rollback.nextSupplyIn(t)==SupplyProgress::Interval);
    // Invalid fields with a valid checksum are still rejected.
    newer.sensitivity=3;
    const auto invalid=newer.encode(3);
    assert(!CampaignProgress::decode(invalid.data(),invalid.size(),restored));
    newer.sensitivity=1;newer.ramps=1000;
    const auto excessive=newer.encode(3);
    assert(!CampaignProgress::decode(excessive.data(),excessive.size(),restored));
}
