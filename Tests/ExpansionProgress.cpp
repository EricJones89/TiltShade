#include "../Source/TiltShade/ExpansionProgress.h"
#include <cassert>
#include <iostream>
#include <limits>
#include <random>

using namespace Shade;
static void fixChecksum(ExpansionProgress::Bytes& bytes) {
    const auto sum=ExpansionProgress::checksum(bytes.data(),bytes.size()-4);
    for(int i=0;i<4;i++) bytes[bytes.size()-4+i]=static_cast<std::uint8_t>(sum>>(8*i));
}
int main() {
    ExpansionProgress profile;
    SupplyProgress supplies;
    assert(profile.credits==0 && profile.totalCreditsEarned()==0 && profile.totalMedals()==0);
    assert(profile.blackouts==1 && profile.rebounds==1);
    assert(profile.rampStyle==0 && profile.pipeStyle==0);
    assert(profile.variantOwned(true,0) && profile.variantOwned(false,0));
    assert(!profile.variantOwned(true,1) && !profile.selectVariant(true,1));
    assert(!profile.selectVariant(false,-1) && !profile.selectVariant(false,3));
    assert(profile.skinUnlocked(0) && !profile.skinUnlocked(1));
    assert(!profile.selectSkin(1) && profile.skin==0 && !profile.selectTrail(-1));
    assert(!profile.buy(supplies,ExpansionGear::Ramp) && supplies.ramps==3);
    assert(profile.recordRun(0,false,87.5f,14.f,1,2,380,10.f)==15);
    assert(profile.records[0].cleared && profile.records[0].medals==0 && profile.records[0].bestHealthTenths==875);
    assert(profile.records[0].bestMilliseconds==14000 && profile.records[0].bestScore==380);
    assert(profile.recordRun(0,false,99.99999f,10.f,2,2,1000,10.f)==10);
    assert(profile.records[0].medals==(ExpansionProgress::SpeedMedal|ExpansionProgress::CollectibleMedal));
    assert(profile.records[0].bestHealthTenths==999 && profile.records[0].bestCollectibles==2);
    assert(profile.recordRun(0,false,100.f,11.f,1,2,1600,10.f)==5);
    assert(profile.records[0].medals==ExpansionProgress::AllMedals);
    assert(profile.records[0].bestScore==1600 && profile.records[0].bestMilliseconds==10000);
    for(int i=0;i<100;i++)
        assert(profile.recordRun(0,false,100.f,8.f,2,2,2000+i,10.f)==0);
    assert(profile.credits==30 && profile.totalCreditsEarned()==30 && profile.totalClears()==1 && profile.totalMedals()==3);
    assert(profile.selectSkin(1) && profile.selectTrail(1));
    assert(!profile.selectSkin(2));
    assert(profile.buy(supplies,ExpansionGear::Ramp) && supplies.ramps==4 && profile.credits==10);
    assert(!profile.buy(supplies,ExpansionGear::Pipe) && supplies.pipes==3 && profile.credits==10);
    assert(profile.recordRun(0,true,100.f,7.f,2,2,500,9.f)==49);
    assert(profile.totalClears(true)==1 && profile.totalMedals()==6);
    assert(profile.recordRun(0,true,100.f,7.f,2,2,5000,9.f)==0);
    assert(profile.buy(supplies,ExpansionGear::Blackout) && profile.blackouts==2);
    assert(profile.consume(ExpansionGear::Blackout) && profile.consume(ExpansionGear::Blackout));
    assert(!profile.consume(ExpansionGear::Blackout) && !profile.consume(ExpansionGear::Ramp));
    assert(profile.rebounds==1);
    assert(!profile.buy(supplies,static_cast<ExpansionGear>(-1)));
    auto before=profile.encode(1);
    assert(profile.recordRun(-1,false,100,1,0,0,0)==0);
    assert(profile.recordRun(60,false,100,1,0,0,0)==0);
    assert(profile.recordRun(1,false,0,1,0,0,0)==0);
    assert(profile.recordRun(1,false,101,1,0,0,0)==0);
    assert(profile.recordRun(1,false,100,-1,0,0,0)==0);
    assert(profile.recordRun(1,false,100,1,5,4,0)==0);
    assert(profile.recordRun(1,false,100,1,0,65,0)==0);
    assert(profile.recordRun(1,false,100,1,0,1,-1)==0);
    const float nan=std::numeric_limits<float>::quiet_NaN();
    assert(profile.recordRun(1,false,nan,1,0,1,0)==0);
    assert(profile.recordRun(1,false,100,nan,0,1,0)==0);
    assert(profile.recordRun(1,false,100,1,0,1,0,nan)==0);
    assert(profile.encode(1)==before); // invalid calls are nonmutating

    assert(profile.recordDaily(20000,650,95.f,8.f,1,2,10.f)==15);
    assert(profile.daily.period==20000 && profile.daily.bestMilestone==1);
    assert(profile.daily.medals==ExpansionProgress::SpeedMedal);
    assert(profile.recordDaily(20000,700,100.f,10.f,2,2,10.f)==0);
    assert(profile.daily.bestScore==700 && profile.daily.bestMilliseconds==8000 && profile.daily.medals==7);
    assert(profile.recordDaily(19999,5000,100.f,1.f,2,2)==0 && profile.daily.period==20000);
    assert(profile.recordDaily(20001,100,77.f,14.f,0,0)==15);
    assert(profile.daily.bestScore==100 && profile.daily.medals==0);
    assert(profile.recordWeekly(3000,20,1)==8);
    assert(profile.recordWeekly(3000,100,3)==16);
    assert(profile.recordWeekly(3000,120,2)==0);
    assert(profile.recordWeekly(3000,500,5)==28);
    assert(profile.recordWeekly(3000,700,5)==0);
    assert(profile.recordWeekly(2999,5000,5)==0 && profile.weekly.period==3000);
    assert(profile.recordWeekly(3001,5,1)==8); // new week earns only new milestones
    assert(profile.weekly.bestScore==5 && profile.weekly.bestMilestone==1);

    const auto saved=profile.encode(12);
    ExpansionProgress restored;
    assert(ExpansionProgress::decode(saved.data(),saved.size(),restored));
    assert(restored.revision==12);
    assert(restored.encode(12)==saved);
    assert(!ExpansionProgress::decode(saved.data(),saved.size()-1,restored));
    assert(!ExpansionProgress::decode(nullptr,saved.size(),restored));
    for(std::size_t i=0;i<saved.size();i++) {
        auto damaged=saved;
        damaged[i]^=0x80;
        assert(!ExpansionProgress::decode(damaged.data(),damaged.size(),restored));
    }
    for(std::size_t i:{std::size_t(21),std::size_t(24),std::size_t(26),std::size_t(28),std::size_t(30+11),std::size_t(30+12)}) {
        auto forged=saved; forged[i]=255; fixChecksum(forged);
        assert(!ExpansionProgress::decode(forged.data(),forged.size(),restored));
    }
    assert(restored.encode(12)==saved); // decoding failure preserves last valid data
    auto forge=ExpansionProgress{}.encode(1);
    forge[24]=4; fixChecksum(forge); // selected but locked skin
    assert(!ExpansionProgress::decode(forge.data(),forge.size(),restored));
    assert(profile.recordDaily(-1,0,100,1,0,0)==0);
    assert(profile.recordWeekly(3001,0,6)==0);
    assert(profile.recordWeekly(ExpansionProgress::MaxPeriod+1,0,5)==0);

    ExpansionProgress models;
    assert(models.recordRun(0,true,100.f,1.f,1,1,100,1.f)==49);
    assert(models.recordRun(1,true,100.f,1.f,1,1,100,1.f)==49);
    assert(models.credits==98);
    assert(models.selectVariant(true,1) && models.rampStyle==1);
    assert(models.credits==98-ExpansionProgress::variantPrice(true,1));
    const int paid=models.credits;
    assert(models.selectVariant(true,0) && models.selectVariant(true,1) && models.credits==paid);
    assert(!models.selectVariant(false,2) && models.pipeStyle==0 && models.credits==paid);
    assert(models.recordRun(2,true,100.f,1.f,1,1,100,1.f)==49);
    assert(models.selectVariant(false,1) && models.variantOwned(false,1));
    assert(!models.variantOwned(true,2) && !models.variantOwned(false,2));
    const auto modelSave=models.encode(21);
    assert(ExpansionProgress::decode(modelSave.data(),modelSave.size(),restored));
    assert(restored.rampStyle==1 && restored.pipeStyle==1 && restored.variantOwned(true,1) && restored.variantOwned(false,1));
    assert(restored.encode(21)==modelSave);
    auto damagedModel=modelSave; damagedModel[26]=2; fixChecksum(damagedModel); // unowned style
    assert(!ExpansionProgress::decode(damagedModel.data(),damagedModel.size(),restored));
    damagedModel=modelSave; damagedModel[28]=2; fixChecksum(damagedModel); // base model missing
    assert(!ExpansionProgress::decode(damagedModel.data(),damagedModel.size(),restored));

    ExpansionProgress cap;
    cap.credits=100; cap.earned=100;
    supplies.ramps=SupplyProgress::MaxStock; supplies.pipes=SupplyProgress::MaxStock;
    cap.blackouts=ExpansionProgress::MaxSpecial; cap.rebounds=ExpansionProgress::MaxSpecial;
    for(auto gear:{ExpansionGear::Ramp,ExpansionGear::Pipe,ExpansionGear::Blackout,ExpansionGear::Rebound})
        assert(!cap.buy(supplies,gear) && cap.credits==100);
    cap.credits=ExpansionProgress::MaxCredits-2; cap.earned=ExpansionProgress::MaxCredits-2;
    assert(cap.recordRun(0,false,100,1,1,1,100,1)==2);
    assert(cap.recordRun(1,false,100,1,1,1,100,1)==0);
    assert(cap.credits==ExpansionProgress::MaxCredits && cap.totalCreditsEarned()==ExpansionProgress::MaxCredits);

    std::mt19937 rng(47123);
    ExpansionProgress fuzz;
    SupplyProgress stock;
    std::int64_t day=20000, week=2800;
    for(int i=0;i<12000;i++) {
        int stage=int(rng()%60), op=int(rng()%11);
        switch(op) {
            case 0: case 1: case 2: case 3:
                fuzz.recordRun(stage,op==3,float(1+rng()%100),float(1+rng()%60),int(rng()%4),3,rng()%10000,25);
                break;
            case 4: fuzz.buy(stock,static_cast<ExpansionGear>(rng()%4)); break;
            case 5: fuzz.consume((rng()&1)?ExpansionGear::Blackout:ExpansionGear::Rebound); break;
            case 6: fuzz.selectSkin(int(rng()%5)); fuzz.selectTrail(int(rng()%5)); break;
            case 7: fuzz.recordDaily(day,rng()%5000,100.f,20.f,2,2,15.f); if((rng()%9)==0) ++day; break;
            case 8: fuzz.recordWeekly(week,rng()%5000,int(1+rng()%5)); if((rng()%17)==0) ++week; break;
            case 10: fuzz.selectVariant((rng()&1)!=0,int(rng()%3)); break;
            case 9: {
                const auto state=fuzz.encode(static_cast<std::uint64_t>(i+1));
                ExpansionProgress reload;
                assert(ExpansionProgress::decode(state.data(),state.size(),reload));
                assert(reload.encode(static_cast<std::uint64_t>(i+1))==state);
                fuzz=reload;
                break;
            }
        }
        assert(fuzz.credits>=0 && fuzz.credits<=fuzz.totalCreditsEarned());
        assert(fuzz.blackouts>=0 && fuzz.blackouts<=ExpansionProgress::MaxSpecial);
        assert(fuzz.rebounds>=0 && fuzz.rebounds<=ExpansionProgress::MaxSpecial);
        assert(stock.ramps>=0 && stock.ramps<=SupplyProgress::MaxStock);
        assert(stock.pipes>=0 && stock.pipes<=SupplyProgress::MaxStock);
        assert(fuzz.skinUnlocked(fuzz.skin) && fuzz.trailUnlocked(fuzz.trail));
        assert(fuzz.variantOwned(true,fuzz.rampStyle) && fuzz.variantOwned(false,fuzz.pipeStyle));
    }
    std::cout<<"Expansion progression: finite rewards, separate medals, workshop, cosmetic unlocks, challenge rollover, checksummed persistence and 12,000 randomized operations passed.\n";
}
