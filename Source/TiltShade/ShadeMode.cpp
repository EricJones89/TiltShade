#include "ShadeMode.h"
#include "LandscapeLayout.h"
#include "Misc/DateTime.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "TextureResource.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, TiltShade, "TiltShade");

AShadeMode::AShadeMode()
{
    DefaultPawnClass=nullptr;
    HUDClass=AShadeHUD::StaticClass();
}

namespace {
const TCHAR* CampaignChapters[]={TEXT("BREAKWATER"),TEXT("GLASS SOUND"),TEXT("LANTERN KEYS"),
    TEXT("STORM COAST"),TEXT("MIDNIGHT STRAIT"),TEXT("ECLIPSE")};
const TCHAR* ModeNames[]={TEXT("DAILY RUN"),TEXT("WEEKLY GAUNTLET"),TEXT("HARD MAZE"),TEXT("RESCUE MISSION"),TEXT("IMPORT CHALLENGE"),TEXT("RETURN TO CAMPAIGN")};
const TCHAR* GearNames[]={TEXT("RAMP"),TEXT("PIPE"),TEXT("BLACKOUT"),TEXT("REBOUND")};
const TCHAR* SkinNames[]={TEXT("CHROME"),TEXT("OBSIDIAN"),TEXT("COPPER"),TEXT("NEON GLASS"),TEXT("PEARL")};
const TCHAR* TrailNames[]={TEXT("NONE"),TEXT("SPARK"),TEXT("ICE"),TEXT("EMBER"),TEXT("AURORA")};
bool CopyCode(const std::string& code){
    if(code.empty()) return false;
    FPlatformApplicationMisc::ClipboardCopy(UTF8_TO_TCHAR(code.c_str()));
    return true;
}
std::string PasteCode(){
    FString value;
    FPlatformApplicationMisc::ClipboardPaste(value);
    if(value.Len()>4096) return {};
    return std::string(TCHAR_TO_UTF8(*value));
}
const TCHAR* ChallengeLabel(Shade::ChallengeKind kind){
    using Shade::ChallengeKind;
    switch(kind){
        case ChallengeKind::Daily:return TEXT("DAILY");
        case ChallengeKind::Weekly:return TEXT("GAUNTLET");
        case ChallengeKind::Hard:return TEXT("HARD");
        case ChallengeKind::Rescue:return TEXT("RESCUE");
        case ChallengeKind::Shared:return TEXT("SHARED");
        default:return TEXT("CAMPAIGN");
    }
}
UFont* MenuFont(){ return GEngine?GEngine->GetLargeFont():nullptr; }
void SharpText(UCanvas* canvas,const FString& text,UFont* font,FLinearColor color,float px,float py,float scale,bool shadow=true)
{
    if(!canvas || !font || scale<=0) return;
    // Measure and draw with the same larger engine font. Snap baselines to
    // physical pixels instead of interpolating tiny glyphs between pixels.
    canvas->K2_DrawText(font,text,FVector2D(FMath::RoundToFloat(px),FMath::RoundToFloat(py)),
        FVector2D(scale,scale),color,0.f,shadow?FLinearColor(0,0,0,.75f):FLinearColor::Transparent,
        FVector2D(1,1),false,false,false,FLinearColor::Transparent);
}
}

void AShadeHUD::LoadStock()
{
    using Shade::CampaignProgress;
    // Alternating checksummed slots retain the previous valid profile if
    // the app closes mid-write. The original version 1/2 save is untouched.
    auto load=[&](const TCHAR* slot,CampaignProgress& candidate){
        TArray<uint8> bytes;
        return UGameplayStatics::LoadDataFromSlot(bytes,slot,0)
            && CampaignProgress::decode(bytes.GetData(),static_cast<std::size_t>(bytes.Num()),candidate);
    };
    CampaignProgress first,second;
    const bool hasFirst=load(TEXT("TiltShadeProfileA"),first) && first.revision>0;
    const bool hasSecond=load(TEXT("TiltShadeProfileB"),second) && second.revision>0;
    if(hasFirst || hasSecond) Stock=hasSecond && (!hasFirst || second.revision>first.revision)?second:first;
    else {
        CampaignProgress legacy;
        if(load(TEXT("TiltShadeSupplies"),legacy)) Stock=legacy;
    }
    Game.level=Stock.lastLevel;
    Stock.plan.restore(Game,{Stock.ramps,Stock.pipes,true});
    LoadExtra(); LoadCommunity(); LoadCreator(); ConfigureBoard(); LoadGhost();
}

void AShadeHUD::SaveStock()
{
    LastSaveAttempt=FDateTime::UtcNow().ToUnixTimestamp();
    const auto revision=Stock.revision+1;
    const auto encoded=Stock.encode(revision);
    TArray<uint8> bytes;
    for(uint8 value:encoded) bytes.Add(value);
    const TCHAR* slot=(revision&1)?TEXT("TiltShadeProfileA"):TEXT("TiltShadeProfileB");
    SaveFailed=!UGameplayStatics::SaveDataToSlot(bytes,slot,0);
    if(!SaveFailed) Stock.revision=revision;
}

bool AShadeHUD::CampaignPlaying() const
{
    return !Challenge.active() && !CreatorPlaytest && !EditingMap;
}
void AShadeHUD::LoadExtra()
{
    auto load=[](const TCHAR* slot,Shade::ExpansionProgress& out){
        TArray<uint8> data;
        return UGameplayStatics::LoadDataFromSlot(data,slot,0)
            && Shade::ExpansionProgress::decode(data.GetData(),static_cast<std::size_t>(data.Num()),out);
    };
    Shade::ExpansionProgress a,b;
    const bool hasA=load(TEXT("TiltShadeExpansionA"),a),hasB=load(TEXT("TiltShadeExpansionB"),b);
    if(hasA || hasB) Extra=hasB && (!hasA || b.revision>a.revision)?b:a;
}
void AShadeHUD::SaveExtra()
{
    const auto revision=Extra.revision+1;
    const auto encoded=Extra.encode(revision);
    TArray<uint8> bytes;
    for(uint8 value:encoded) bytes.Add(value);
    ExtraSaveFailed=!UGameplayStatics::SaveDataToSlot(bytes,(revision&1)?TEXT("TiltShadeExpansionA"):TEXT("TiltShadeExpansionB"),0);
    if(!ExtraSaveFailed) Extra.revision=revision;
}
void AShadeHUD::LoadCreator()
{
    TArray<uint8> bytes;
    if(UGameplayStatics::LoadDataFromSlot(bytes,TEXT("TiltShadeCreatorDraft"),0) && bytes.Num()>0 && bytes.Num()<1024){
        const std::string data(reinterpret_cast<const char*>(bytes.GetData()),static_cast<std::size_t>(bytes.Num()));
        if(Creator.loadDraft(data)){HasCreatorDraft=true;LastCreatorDraft=data;}
    }
    TArray<uint8> route;
    if(UGameplayStatics::LoadDataFromSlot(route,TEXT("TiltShadeLastRoute"),0) && route.Num()>0 && route.Num()<128){
        const std::string data(reinterpret_cast<const char*>(route.GetData()),static_cast<std::size_t>(route.Num()));
        Shade::ChallengeCode validated;
        if(Shade::ChallengeCode::decode(data,validated)) LastRouteCode=data;
    }
}
void AShadeHUD::SaveCreator()
{
    const auto data=Creator.draftCode();
    if(data.empty() || data==LastCreatorDraft) return;
    TArray<uint8> bytes;
    for(uint8 value:data) bytes.Add(value);
    if(UGameplayStatics::SaveDataToSlot(bytes,TEXT("TiltShadeCreatorDraft"),0)){
        HasCreatorDraft=true;LastCreatorDraft=data;
    }
}
void AShadeHUD::LoadCommunity()
{
    TArray<uint8> bytes;
    if(UGameplayStatics::LoadDataFromSlot(bytes,TEXT("TiltShadeCommunity"),0) && bytes.Num()>0 &&
        static_cast<std::size_t>(bytes.Num())<=Shade::CommunityBoard::MaxSave)
        Community.decode(std::string(reinterpret_cast<const char*>(bytes.GetData()),static_cast<std::size_t>(bytes.Num())));
    if(Community.alias.empty()) {
        Community.setAlias(Shade::makeCompetitionAlias(static_cast<std::uint64_t>(FDateTime::UtcNow().ToUnixTimestamp())^
            static_cast<std::uint64_t>(FPlatformTime::Seconds()*1000000)));
        SaveCommunity();
    }
    const auto utc=FDateTime::UtcNow().ToUnixTimestamp();
    for(const auto& receipt:Community.entries) if(receipt.alias==Community.alias &&
        receipt.period==Shade::CommunityBoard::currentPeriod(receipt.kind,utc)){
        if(!HasReceipt || (receipt.kind==Shade::CompetitionKind::Weekly && LastReceipt.kind==Shade::CompetitionKind::Daily)){
            LastReceipt=receipt;HasReceipt=true;
        }
    }
}
void AShadeHUD::SaveCommunity()
{
    TArray<uint8> bytes;
    for(uint8 value:Community.encode()) bytes.Add(value);
    UGameplayStatics::SaveDataToSlot(bytes,TEXT("TiltShadeCommunity"),0);
}
void AShadeHUD::LoadGhost()
{
    BestGhost={};
    if(!CampaignPlaying()) return;
    TArray<uint8> data;
    if(UGameplayStatics::LoadDataFromSlot(data,FString::Printf(TEXT("TiltShadeGhost%02d"),Game.level),0))
        BestGhost.decode(data.GetData(),static_cast<std::size_t>(data.Num()));
}
void AShadeHUD::SaveGhost()
{
    if(!CampaignPlaying()) return;
    TArray<uint8> data;
    for(uint8 value:BestGhost.encode()) data.Add(value);
    UGameplayStatics::SaveDataToSlot(data,FString::Printf(TEXT("TiltShadeGhost%02d"),BestGhost.level),0);
}
void AShadeHUD::ConfigureBoard(bool special)
{
    Game.configureMechanics(!CreatorPlaytest && !EditingMap && (CampaignPlaying() || special || Challenge.hardRules || Challenge.rescueRules),
        Challenge.hardRules,Challenge.rescueRules);
    Game.rampStyle=CampaignPlaying()?Extra.rampStyle:0;
    Game.pipeStyle=CampaignPlaying()?Extra.pipeStyle:0;
    Rewards.reset(Game);
    PreviewFrozen=false; PlacingRebound=false; GearPage=false; BlackoutArmed=false;
}
void AShadeHUD::RestoreCampaign()
{
    using namespace Shade;
    Challenge.campaign();
    ChallengeFinished=ChallengeFailed=false; EditingMap=CreatorPlaytest=false;
    Game=Maze{}; Game.level=Stock.lastLevel;
    Stock.plan.restore(Game,{Stock.ramps,Stock.pipes,true});
    Game.reset(false); ConfigureBoard(); LoadGhost();
    Drag=TowerDrag{}; GearDrag.cancel(); Clock.reset(); Motion.reset();
}
void AShadeHUD::BeginChallenge(Shade::ChallengeKind mode,int64 now)
{
    using namespace Shade;
    const int selected=std::clamp(Game.level,0,LevelCount-1);
    if(mode==ChallengeKind::Daily){Challenge.daily(now);}
    else if(mode==ChallengeKind::Weekly){Challenge.weekly(now);}
    else if(mode==ChallengeKind::Hard){Challenge.hard(selected,now);}
    else if(mode==ChallengeKind::Rescue){Challenge.rescue(selected);}
    EditingMap=CreatorPlaytest=false;
    Challenge.prepare(Game);
    ChallengePeriod=Challenge.period;
    ChallengeScore=0; ChallengeFinished=ChallengeFailed=false;
    ConfigureBoard(Challenge.kind==ChallengeKind::Hard || Challenge.kind==ChallengeKind::Rescue || Game.hardMode);
    ShowingTitle=false;ShowingChapters=false;ExtraScreen=0;
    EditingMap=CreatorPlaytest=false;
    BestGhost={}; Drag=TowerDrag{};GearDrag.cancel();Clock.reset();Motion.reset();
}
void AShadeHUD::EnterCreator(bool reset)
{
    using namespace Shade;
    Challenge.campaign();ChallengeFinished=ChallengeFailed=false;
    EditingMap=true;CreatorPlaytest=false;
    if(reset) Creator.reset(Game.level);
    SaveCreator();
    Game=Maze{}; Game.customBoard=&Creator.board;
    Game.reset(false); ConfigureBoard(); 
    ShowingTitle=false;ShowingChapters=false;ExtraScreen=0;CreatorTool=0;CreatorPad=0;
    Drag=TowerDrag{};GearDrag.cancel();Clock.reset();Motion.reset();BestGhost={};
}
void AShadeHUD::FinishRun(int64 now)
{
    using namespace Shade;
    LastReward=LastCredits=0;PersonalBest=false;
    if(CreatorPlaytest){
        if(Creator.finishPlaytest(Game)) SaveCreator();
        return;
    }
    if(Challenge.active()){
        if(Game.phase==Phase::Won){
            const auto result=Challenge.finishStage(Game);
            ChallengeFinished=result==ChallengeResult::Complete;
            ChallengeFailed=result==ChallengeResult::Failed || result==ChallengeResult::Invalid;
            if(ChallengeFailed) return;
            if(ChallengeFinished){
                LastRouteCode=Challenge.code();
                TArray<uint8> route;
                for(uint8 value:LastRouteCode) route.Add(value);
                if(route.Num()>0) UGameplayStatics::SaveDataToSlot(route,TEXT("TiltShadeLastRoute"),0);
            }
            ChallengeScore+=Rewards.score;
            if(Challenge.kind==ChallengeKind::Hard)
                LastCredits=Extra.recordRun(Game.level,true,Game.health,Game.time,Rewards.collected,Rewards.cellCount,Rewards.score,Rewards.speedTarget);
            if(Challenge.kind==ChallengeKind::Daily && ChallengeFinished)
                LastCredits=Extra.recordDaily(ChallengePeriod,Rewards.score,Game.health,Game.time,Rewards.collected,Rewards.cellCount,Rewards.speedTarget);
            if(Challenge.kind==ChallengeKind::Weekly)
                LastCredits=Extra.recordWeekly(ChallengePeriod,ChallengeScore,ChallengeFinished?5:Challenge.index);
            if(ChallengeFinished && (Challenge.kind==ChallengeKind::Daily || Challenge.kind==ChallengeKind::Weekly)){
                CompetitionReceipt receipt;
                receipt.kind=Challenge.kind==ChallengeKind::Daily?CompetitionKind::Daily:CompetitionKind::Weekly;
                receipt.period=ChallengePeriod;
                receipt.alias=Community.alias;
                receipt.score=ChallengeScore;
                receipt.clearedStages=Challenge.kind==ChallengeKind::Daily?1:5;
                receipt.healthTenths=static_cast<int>(Game.health*10);
                receipt.milliseconds=static_cast<int>(Challenge.totalSeconds*1000);
                receipt.gearFree=true;
                if(receipt.valid()){LastReceipt=receipt;HasReceipt=true;Community.add(receipt);SaveCommunity();}
            }
            SaveExtra();
        } else {ChallengeFailed=true;Challenge.finishStage(Game);}
        return;
    }
    if(Game.phase!=Phase::Won) return;
    LastReward=Stock.hasCleared(Game.level)?0:((Game.level+1)%10==0?3:1);
    Stock.finish(Game.level,Game.usedRamp,Game.usedPipe,now);
    PersonalBest=Stock.recordRun(Game.level,Game.health,Game.time);
    LastCredits=Extra.recordRun(Game.level,false,Game.health,Game.time,Rewards.collected,Rewards.cellCount,Rewards.score,Rewards.speedTarget);
    if(Game.usedBlackout) Extra.consume(ExpansionGear::Blackout);
    if(Game.usedRebound) Extra.consume(ExpansionGear::Rebound);
    Stock.lastLevel=std::min(LevelCount-1,Game.level+1);
    if(!Stock.ramps) Game.ramp=-1;
    if(!Stock.pipes) Game.pipe=-1;
    if(!Extra.rebounds) Game.reboundPlaced=false;
    if(!Extra.blackouts) BlackoutArmed=false;
    Stock.plan=BuildPlan{};
    SaveExtra();SaveStock();
    if(Recording.finish(Game) && (BestGhost.level!=Game.level || !BestGhost.durationMilliseconds ||
        Recording.durationMilliseconds<BestGhost.durationMilliseconds)){
        BestGhost=Recording;SaveGhost();
    }
}

void AShadeHUD::DrawTitleScreen()
{
    using namespace Shade;
    const float w=Canvas->SizeX,h=Canvas->SizeY;
    const TitleLayout layout(w,h);
    const float unit=layout.scale,cx=layout.cx,cy=layout.cy;
    if(unit<=0) return;
    const FLinearColor night(.006f,.012f,.022f), cream(.96f,.94f,.88f),
        muted(.63f,.72f,.76f),amber(1,.67f,.30f),mint(.22f,.95f,.70f),
        panel(.023f,.04f,.054f,.93f), edges(.19f,.31f,.34f);
    DrawRect(night,0,0,w,h);
    if(TitleStreet && TitleStreet->GetSizeX()>0 && TitleStreet->GetSizeY()>0){
        const float cover=FMath::Max(w/TitleStreet->GetSizeX(),h/TitleStreet->GetSizeY());
        const float tw=TitleStreet->GetSizeX()*cover,th=TitleStreet->GetSizeY()*cover;
        DrawTexture(TitleStreet.Get(),cx-tw*.5f,cy-th*.5f,tw,th,0,0,1,1);
    }
    // Let the city remain visible outside the content rather than cover
    // the whole display with an opaque menu.
    DrawRect(FLinearColor(.004f,.008f,.014f,.26f),0,0,w,h);
    auto fill=[&](Box b,FLinearColor color){
        const float left=FMath::RoundToFloat(cx+b.x*unit),top=FMath::RoundToFloat(cy+b.y*unit);
        const float right=FMath::RoundToFloat(cx+(b.x+b.w)*unit),bottom=FMath::RoundToFloat(cy+(b.y+b.h)*unit);
        if(right>left && bottom>top) DrawRect(color,left,top,right-left,bottom-top);
    };
    auto label=[&](const FString& value,Box b,FLinearColor color,bool centered=false){
        float widthPx=0,heightPx=0;
        UFont* font=MenuFont();
        GetTextSize(value,widthPx,heightPx,font,1.f);
        if(widthPx<=0 || heightPx<=0) return;
        const float zoom=unit*FMath::Min(b.w/widthPx,b.h/heightPx);
        SharpText(Canvas,value,font,color,cx+b.x*unit+(centered?(b.w*unit-widthPx*zoom)*.5f:0),
            cy+(b.y+b.h*.5f)*unit-heightPx*zoom*.5f,zoom,color.R>.15f);
    };
    auto card=[&](Box b,FLinearColor color,FLinearColor border){
        fill({b.x+4,b.y+5,b.w,b.h},FLinearColor(0,0,0,.46f));
        fill(b,color);
        fill({b.x,b.y,b.w,2},border);
        fill({b.x,b.y+b.h-1,b.w,1},border);
        fill({b.x,b.y,1,b.h},border);
        fill({b.x+b.w-1,b.y,1,b.h},border);
    };
    auto progressBar=[&](Box b,float fraction,FLinearColor color){
        fill(b,FLinearColor(.12f,.19f,.23f));
        fill({b.x,b.y,b.w*std::clamp(fraction,0.f,1.f),b.h},color);
    };
    int clearedCount=0;
    for(int levelIndex=0;levelIndex<LevelCount;levelIndex++) if(Stock.hasCleared(levelIndex)) ++clearedCount;
    const int chapter=Game.level/10;
    if(ShowingChapters){
        label(TEXT("SELECT A CHAPTER"),{-520,-206,805,52},cream);
        label(TEXT("Explore any district  /  10 designed mazes per chapter"),{-520,-148,805,26},muted);
        card(TitleLayout::Back,panel,edges);
        label(TEXT("BACK"),{TitleLayout::Back.x+12,TitleLayout::Back.y+10,146,38},cream,true);
        const FLinearColor chapterColors[]={FLinearColor(.85,.63,.34),FLinearColor(.34,.76,.85),
            FLinearColor(.92,.60,.32),FLinearColor(.56,.72,.78),FLinearColor(.56,.56,.89),FLinearColor(.88,.45,.59)};
        for(int c=0;c<6;c++){
            const Box b=TitleLayout::chapterCard(c);
            const FLinearColor accent=chapterColors[c];
            int count=0,stars=0,medals=0;
            for(int j=c*10;j<c*10+10;j++){
                if(Stock.hasCleared(j)){++count;stars+=std::max(1,Stock.records[j].stars());}
                medals+=ExpansionProgress::countMedals(Extra.records[j].medals);
            }
            card(b,panel,c==chapter?mint:edges);
            fill({b.x,b.y,5,b.h},accent);
            label(FString::Printf(TEXT("%02d  /  %02d-%02d"),c+1,c*10+1,c*10+10),
                {b.x+16,b.y+9,b.w-32,22},accent);
            label(CampaignChapters[c],{b.x+16,b.y+41,b.w-32,32},cream);
            label(FString::Printf(TEXT("%d/10 CLEAR   %d STARS   %d MEDALS"),count,stars,medals),
                {b.x+16,b.y+83,b.w-32,20},muted);
            progressBar({b.x+16,b.y+117,b.w-32,7},count/10.f,accent);
        }
        return;
    }
    if(ExtraScreen){
        const bool modes=ExtraScreen==1, workshop=ExtraScreen==2, variants=ExtraScreen==4;
        label(modes?TEXT("PLAY MODES"):workshop?TEXT("EQUIPMENT WORKSHOP"):variants?TEXT("GEAR VARIANTS"):TEXT("COMMUNITY COMPETITIONS"),{-520,-206,640,49},cream);
        label(modes?FString(TEXT("Daily routes, a five-maze gauntlet, and new ways to play")):
            (workshop||variants)?FString::Printf(TEXT("%d CREDITS   /   %d MASTERY MEDALS"),Extra.credits,Extra.totalMedals()):
            FString(TEXT("Exchange score codes with friends  /  local, self-reported rankings")),{-520,-153,810,26},muted);
        if(workshop){
            const Box b{135,-205,205,58};card(b,panel,mint);label(TEXT("VARIANTS >"),{b.x+8,b.y+8,b.w-16,b.h-16},mint,true);
        }
        card(TitleLayout::Back,panel,edges);
        label(TEXT("BACK"),{TitleLayout::Back.x+9,TitleLayout::Back.y+11,152,36},cream,true);
        for(int j=0;j<6;j++){
            const Box b=TitleLayout::extraCard(j);
            card(b,panel,mint);
            if(modes){
                label(ModeNames[j],{b.x+16,b.y+13,b.w-32,33},cream);
                const FString descriptions[]={TEXT("One shared maze each UTC day"),TEXT("5 mazes / shared health / no gear"),
                    TEXT("Replay a cleared stage with harder lights"),TEXT("Retrieve a second marble, then escape"),
                    TEXT("Paste a route code or custom map"),TEXT("Resume your saved campaign")};
                const FString details[]={TEXT("GEAR FREE"),TEXT("GEAR FREE"),Stock.hasCleared(Game.level)?TEXT("SELECTED MAZE UNLOCKED"):TEXT("CLEAR THIS MAZE FIRST"),
                    TEXT("NEW OBJECTIVE"),TEXT("CLIPBOARD"),TEXT("60 MAZES")};
                label(descriptions[j],{b.x+16,b.y+60,b.w-32,28},muted);
                label(details[j],{b.x+16,b.y+98,b.w-32,24},j==2&&!Stock.hasCleared(Game.level)?amber:mint);
            } else if(workshop){
                if(j<4){
                    const auto item=static_cast<ExpansionGear>(j);
                    label(GearNames[j],{b.x+16,b.y+13,b.w-32,36},cream);
                    label(FString::Printf(TEXT("IN STOCK   %d"),Extra.quantity(Stock,item)),{b.x+16,b.y+60,b.w-32,24},muted);
                    label(FString::Printf(TEXT("BUY   /   %d CREDITS"),Extra.price(item)),{b.x+16,b.y+98,b.w-32,26},
                        Extra.credits>=Extra.price(item)?mint:amber);
                } else {
                    label(j==4?TEXT("MARBLE FINISH"):TEXT("MARBLE TRAIL"),{b.x+16,b.y+13,b.w-32,36},cream);
                    label(j==4?SkinNames[Extra.skin]:TrailNames[Extra.trail],{b.x+16,b.y+60,b.w-32,29},mint);
                    label(TEXT("TAP TO CYCLE UNLOCKED STYLES"),{b.x+16,b.y+98,b.w-32,23},muted);
                }
            } else if(variants){
                const bool ramp=j<3;const int style=j%3;
                const bool owned=Extra.variantOwned(ramp,style);
                const bool selected=(ramp?Extra.rampStyle:Extra.pipeStyle)==style;
                const TCHAR* descriptions[]={TEXT("Balanced reach and airtime"),TEXT("More airtime, shorter reach"),TEXT("Fast low flight, early reach"),
                    TEXT("Balanced pull and speed"),TEXT("Controlled exit, longer shelter"),TEXT("Fast transit and aggressive exit")};
                label(FString::Printf(TEXT("%s / %s"),ramp?TEXT("RAMP"):TEXT("PIPE"),UTF8_TO_TCHAR(ExpansionProgress::variantName(ramp,style))),
                    {b.x+12,b.y+10,b.w-24,33},cream);
                label(descriptions[j],{b.x+12,b.y+55,b.w-24,29},muted);
                label(selected?FString(TEXT("EQUIPPED")):owned?FString(TEXT("SELECT")):FString::Printf(TEXT("UNLOCK  /  %d CREDITS"),Extra.variantPrice(ramp,style)),
                    {b.x+12,b.y+100,b.w-24,24},selected?mint:owned?cream:amber);
            } else {
                const TCHAR* communityNames[]={TEXT("TODAY'S RANKING"),TEXT("WEEKLY RANKING"),TEXT("COPY MY SCORE"),TEXT("IMPORT SCORE CODE"),TEXT("COPY ROUTE CODE"),TEXT("HOW TO SHARE")};
                label(communityNames[j],{b.x+12,b.y+10,b.w-24,30},cream);
                if(j<2){
                    const auto kind=j==0?CompetitionKind::Daily:CompetitionKind::Weekly;
                    const auto ranks=Community.rankings(kind,CommunityBoard::currentPeriod(kind,FDateTime::UtcNow().ToUnixTimestamp()));
                    if(ranks.empty()) label(TEXT("No scores imported yet"),{b.x+14,b.y+57,b.w-28,23},muted);
                    for(std::size_t n=0;n<std::min<std::size_t>(3,ranks.size());n++){
                        const auto& rank=ranks[n];
                        label(FString::Printf(TEXT("%d. %s   %d"),int(n)+1,UTF8_TO_TCHAR(rank.alias.c_str()),rank.score),
                            {b.x+14,b.y+44+float(n)*26,b.w-28,23},n==0?mint:muted);
                    }
                } else {
                    const TCHAR* help[]={TEXT(""),TEXT(""),TEXT("Finish a daily or weekly run first"),TEXT("Paste a friend's score receipt"),
                        TEXT("Share your last challenge or selected maze"),TEXT("Copy a code, send it, then paste here")};
                    label(help[j],{b.x+14,b.y+56,b.w-28,27},muted);
                    label(j==2&&HasReceipt?TEXT("READY TO COPY"):j==5?TEXT("NO ACCOUNT REQUIRED"):TEXT("TAP"),{b.x+14,b.y+102,b.w-28,22},mint);
                }
            }
        }
        label(Notice.IsEmpty()?TEXT("Play, earn, and replay. Gear is always optional."):Notice,{-520,222,1030,24},amber,true);
        return;
    }
    // Hero and objective on the left; playable actions on the right.
    const Box hero=TitleLayout::Hero;
    card(hero,FLinearColor(.008f,.016f,.026f,.55f),FLinearColor(.26f,.33f,.35f,.6f));
    fill({hero.x,hero.y,6,hero.h},amber);
    label(TEXT("NEW YORK   /   1976"),{-490,-177,444,28},amber);
    label(TEXT("TILTSHADE"),{-490,-125,463,83},cream);
    fill({-490,-31,96,3},amber);
    label(TEXT("A GAME OF LIGHT & MOTION"),{-490,-10,450,31},cream);
    label(TEXT("Choose your lights. Find a way through."),{-490,34,444,28},muted);
    label(FString::Printf(TEXT("CAMPAIGN PROGRESS  |  %d MEDALS"),Extra.totalMedals()),{-490,104,440,24},muted);
    label(FString::Printf(TEXT("%02d / 60  MAZES"),clearedCount),{-490,136,238,34},cream);
    label(FString::Printf(TEXT("%d / 180  STARS"),Stock.totalStars()),{-240,136,180,34},amber);
    progressBar({-490,185,450,7},clearedCount/60.f,mint);
    card(TitleLayout::Panel,panel,edges);
    label(TEXT("YOUR CAMPAIGN"),{48,-178,444,24},muted);
    label(CampaignChapters[chapter],{48,-146,444,37},cream);
    label(FString::Printf(TEXT("STAGE %02d   /   %s"),Game.level+1,UTF8_TO_TCHAR(Game.board().name)),
        {48,-106,444,22},amber);
    const Box play=TitleLayout::Play;
    card(play,mint,FLinearColor(.68f,1.f,.87f));
    label(Stock.lastLevel || Stock.cleared?TEXT("CONTINUE"):TEXT("PLAY CAMPAIGN"),
        {play.x+20,play.y+21,play.w-40,34},night,true);
    auto titleButton=[&](Box b,const TCHAR* title,const TCHAR* sub=nullptr){
        card(b,FLinearColor(.07f,.12f,.15f),edges);
        label(title,{b.x+7,b.y+7,b.w-14,sub?21.f:39.f},cream,true);
        if(sub) label(sub,{b.x+7,b.y+30,b.w-14,17},mint,true);
    };
    titleButton(TitleLayout::Chapters,TEXT("CHAPTERS"));
    titleButton(TitleLayout::Modes,TEXT("CHALLENGES"));
    titleButton(TitleLayout::Workshop,TEXT("WORKSHOP"),TEXT("GEAR + STYLES"));
    titleButton(TitleLayout::Sensitivity,TEXT("TILT"),Stock.sensitivity==0?TEXT("GENTLE"):Stock.sensitivity==2?TEXT("RESPONSIVE"):TEXT("NORMAL"));
    titleButton(TitleLayout::Creator,TEXT("LEVEL CREATOR"));
    titleButton(TitleLayout::Community,TEXT("COMMUNITY"));
    label(SaveFailed || ExtraSaveFailed?TEXT("SAVE RETRY PENDING"):TEXT("LANDSCAPE PLAY   /   NO PURCHASE REQUIRED"),
        {48,182,444,16},muted);
}

void AShadeHUD::DrawHUD()
{
    Super::DrawHUD();
    using namespace Shade;
    if(!Canvas || !PlayerOwner || !GetWorld()) return;
    auto& pc=*PlayerOwner;
#if PLATFORM_IOS || PLATFORM_ANDROID
    pc.bShowMouseCursor=false;
#else
    pc.bShowMouseCursor=true;
#endif
    if(!TriedStreet){
        TriedStreet=true;
        LoadStock();
        TitleStreet=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/TitleNight.jpg"));
        if(!TitleStreet) TitleStreet=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/Title.png"));
        if(TitleStreet){TitleStreet->Filter=TF_Bilinear;TitleStreet->UpdateResource();}
    }
    // Keep boot responsive on mobile: do not decode all gameplay art
    // until the player actually enters a maze.
    if(!ShowingTitle && !LoadedBoardArt){
        LoadedBoardArt=true;
        LighthouseIcons=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/LighthouseIcons.png"));
        Street=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/East14.png"));
        EquipmentArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/Equipment.png"));
        NeedleArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/Needle.png"));
        ChapterArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/Chapters.jpg"));
        WhiteArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/White.png"));
        WallArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/Wall.png"));
        FloorArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/Floors.jpg"));
        SlateArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/SlateBoard.jpg"));
        MetalArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/WeatheredSteel.jpg"));
        LighthouseArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/LighthouseModels.png"));
        ExpansionTowerArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/ExpansionTowers.png"));
        GearArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/GearModels.png"));
        for(UTexture2D* texture:{GearArt.Get(),LighthouseArt.Get(),ExpansionTowerArt.Get(),SlateArt.Get(),MetalArt.Get(),NeedleArt.Get(),EquipmentArt.Get(),ChapterArt.Get(),Street.Get(),LighthouseIcons.Get(),WallArt.Get(),FloorArt.Get()}){
            if(texture){texture->Filter=TF_Bilinear; texture->UpdateResource();}
        }
    }
    const LandscapeLayout layout(Canvas->SizeX,Canvas->SizeY);
    const float s=layout.scale,ox=layout.ox,oy=layout.oy;
    if(s<=0) return;
    const int64 now=FDateTime::UtcNow().ToUnixTimestamp();
    if(now!=LastSupplyRefresh){
        const int oldRamps=Stock.ramps,oldPipes=Stock.pipes;
        const int64 oldRefillAt=Stock.refillAt;
        Stock.refresh(now);
        LastSupplyRefresh=now;
        if(Stock.ramps!=oldRamps || Stock.pipes!=oldPipes || Stock.refillAt!=oldRefillAt) SaveStock();
    }
    if((SaveFailed || ExtraSaveFailed) && (now<LastSaveAttempt || now-LastSaveAttempt>=5)){ SaveStock(); if(ExtraSaveFailed) SaveExtra(); }
    float pointerX=0,pointerY=0,mouseX=0,mouseY=0;
    bool touch=false;
    pc.GetInputTouchState(ETouchIndex::Touch1,pointerX,pointerY,touch);
    const bool hasMouse=pc.GetMousePosition(mouseX,mouseY);
    const bool mouseDown=hasMouse && pc.IsInputKeyDown(EKeys::LeftMouseButton);
    if(TouchWasDown && !touch) SuppressMouse=true;
    if(!touch && !mouseDown) SuppressMouse=false;
    const bool mouseValid=!touch && hasMouse && !SuppressMouse;
    if(mouseValid){pointerX=mouseX;pointerY=mouseY;}
    const bool down=touch || (mouseValid && mouseDown);
    TouchWasDown=touch;
    const double frameSeconds=FPlatformTime::Seconds();
    const bool interrupted=LastFrameSeconds>0 && frameSeconds-LastFrameSeconds>RunClock::Hitch;
    LastFrameSeconds=frameSeconds;
    const bool resized=LastWidth>0 && (Canvas->SizeX!=LastWidth || Canvas->SizeY!=LastHeight);
    LastWidth=Canvas->SizeX; LastHeight=Canvas->SizeY;
    if(interrupted || resized){
        Drag=TowerDrag{};GearDrag.cancel();Held=down;Clock.reset();Motion.reset();
        if(Game.phase==Phase::Run) Game.phase=Phase::Paused;
    }
    if(Canvas->SizeY>Canvas->SizeX){
        if(Game.phase==Phase::Run) Game.phase=Phase::Paused;
        Drag=TowerDrag{};GearDrag.cancel();Held=down;Clock.reset();Motion.reset();
        DrawRect(FLinearColor(.006f,.012f,.022f),0,0,Canvas->SizeX,Canvas->SizeY);
        const FString prompt=TEXT("ROTATE TO LANDSCAPE");
        float tw=0,th=0;
        GetTextSize(prompt,tw,th,MenuFont(),1.f);
        if(tw>0 && th>0){
            const float zoom=Canvas->SizeX*.85f/tw;
            SharpText(Canvas,prompt,MenuFont(),FLinearColor(.22f,.95f,.70f),
                (Canvas->SizeX-tw*zoom)*.5f,(Canvas->SizeY-th*zoom)*.5f,zoom);
        }
        return;
    }
    if(ShowingTitle){
        DrawTitleScreen();
        const TitleLayout title(Canvas->SizeX,Canvas->SizeY);
        const Point pointer=title.local({pointerX,pointerY});
        if(ExtraScreen){
            if((down && !Held && TitleLayout::Back.contains(pointer)) || pc.WasInputKeyJustPressed(EKeys::Escape)){
                ExtraScreen=ExtraScreen==4?2:0; Notice=FString();
            } else if(down && !Held && ExtraScreen==2 && Box{135,-205,205,58}.contains(pointer)){
                ExtraScreen=4;Notice=FString();
            } else if(down && !Held){
                for(int j=0;j<6;j++) if(TitleLayout::extraCard(j).contains(pointer)){
                    Notice=FString();
                    if(ExtraScreen==1){
                        if(j==0) BeginChallenge(ChallengeKind::Daily,now);
                        else if(j==1) BeginChallenge(ChallengeKind::Weekly,now);
                        else if(j==2){
                            if(Stock.hasCleared(Game.level)) BeginChallenge(ChallengeKind::Hard,now);
                            else Notice=TEXT("Clear this campaign maze to unlock its hard mode.");
                        } else if(j==3) BeginChallenge(ChallengeKind::Rescue,now);
                        else if(j==4){
                            const std::string code=PasteCode();
                            if(Challenge.shared(code)) BeginChallenge(ChallengeKind::Shared,now);
                            else if(Creator.importCode(code)) EnterCreator(false);
                            else Notice=TEXT("Clipboard does not contain a valid TiltShade route or map code.");
                        } else {RestoreCampaign();ShowingTitle=false;ExtraScreen=0;}
                    } else if(ExtraScreen==2){
                        if(j<4){
                            if(Extra.buy(Stock,static_cast<ExpansionGear>(j))){
                                SaveExtra();SaveStock();Notice=TEXT("Added to your equipment.");
                            } else Notice=TEXT("Not enough credits or stock is full.");
                        } else if(j==4){
                            for(int i=1;i<=ExpansionProgress::SkinCount;i++){
                                if(Extra.selectSkin((Extra.skin+i)%ExpansionProgress::SkinCount)){SaveExtra();break;}
                            }
                        } else {
                            for(int i=1;i<=ExpansionProgress::TrailCount;i++){
                                if(Extra.selectTrail((Extra.trail+i)%ExpansionProgress::TrailCount)){SaveExtra();break;}
                            }
                        }
                    } else if(ExtraScreen==4){
                        if(Extra.selectVariant(j<3,j%3)){SaveExtra();Notice=TEXT("Variant equipped.");}
                        else Notice=TEXT("Earn more credits to unlock this variant.");
                    } else if(j==2){
                        if(HasReceipt && CopyCode(LastReceipt.code())) Notice=TEXT("Score code copied. Share it with a friend.");
                        else Notice=TEXT("Finish a gear-free daily or weekly challenge first.");
                    } else if(j==3){
                        if(Community.importCode(PasteCode())){SaveCommunity();Notice=TEXT("Score imported into your local rankings.");}
                        else Notice=TEXT("Clipboard does not contain a valid score code.");
                    } else if(j==4){
                        const auto code=LastRouteCode.empty()?ChallengeCode::encode(Game.level,static_cast<std::uint32_t>(Game.level+1),0,false):LastRouteCode;
                        if(CopyCode(code)) Notice=LastRouteCode.empty()?TEXT("Gear-free maze challenge copied."):TEXT("Your last challenge route and target copied.");
                        else Notice=TEXT("Could not create a route code.");
                    } else if(j==5) Notice=TEXT("Share codes using any messaging app. Scores are self-reported, not verified online.");
                    break;
                }
            }
        } else if(ShowingChapters){
            if((down && !Held && TitleLayout::Back.contains(pointer)) || pc.WasInputKeyJustPressed(EKeys::Escape)){
                ShowingChapters=false;
            } else if(down && !Held){
                for(int c=0;c<6;c++) if(TitleLayout::chapterCard(c).contains(pointer)){
                    int next=c*10;
                    while(next<c*10+9 && Stock.hasCleared(next)) ++next;
                    if(Stock.hasCleared(next)) next=c*10;
                    if(next!=Game.level){Game=Maze{};Game.level=next;}
                    Game.reset(false);Stock.lastLevel=Game.level;Stock.plan=BuildPlan::capture(Game);
                    ConfigureBoard();LoadGhost();ShowingChapters=false;ShowingTitle=false;
                    Clock.reset();Motion.reset();SaveStock();
                    break;
                }
            }
        } else if(down && !Held && TitleLayout::Sensitivity.contains(pointer)){
            Stock.sensitivity=(Stock.sensitivity+1)%3;
            Motion.reset();SaveStock();
        } else if(down && !Held && TitleLayout::Chapters.contains(pointer)) {
            ShowingChapters=true;
        } else if(down && !Held && TitleLayout::Modes.contains(pointer)){
            ExtraScreen=1;Notice=FString();
        } else if(down && !Held && TitleLayout::Workshop.contains(pointer)){
            ExtraScreen=2;Notice=FString();
        } else if(down && !Held && TitleLayout::Creator.contains(pointer)){
            EnterCreator(!HasCreatorDraft);
        } else if(down && !Held && TitleLayout::Community.contains(pointer)){
            ExtraScreen=3;Notice=FString();
        } else if((down && !Held && TitleLayout::Play.contains(pointer)) || pc.WasInputKeyJustPressed(EKeys::Enter)){
            Game.rampStyle=Extra.rampStyle;Game.pipeStyle=Extra.pipeStyle;
            Game.reset(false);Rewards.reset(Game);
            ShowingTitle=false;
            Clock.reset();Motion.reset();
        }
        // Consume this press until release so it cannot place a tower.
        Held=down;
        return;
    }
    Point tap=layout.board({pointerX,pointerY});
    const Point worldTap=BoardMap::toWorld(tap);
    const bool gearAllowed=CampaignPlaying();
    const Supplies available{gearAllowed?Stock.ramps:0,gearAllowed?Stock.pipes:0,true};
    auto changeLevel=[&](int delta){
        if(Challenge.active()){
            if(ChallengeFinished || ChallengeFailed){RestoreCampaign();ShowingTitle=true;ExtraScreen=1;return;}
            if(Game.phase==Phase::Won && Challenge.kind==ChallengeKind::Weekly){
                Challenge.prepare(Game);ConfigureBoard();Drag=TowerDrag{};GearDrag.cancel();Motion.reset();Clock.reset();
            }
            return;
        }
        if(CreatorPlaytest){EnterCreator(false);return;}
        int index=(Game.level+delta+LevelCount)%LevelCount;
        Game=Maze{};
        Game.level=index;
        Game.reset(false);ConfigureBoard();LoadGhost();
        Drag=TowerDrag{}; GearDrag.cancel();
        Motion.reset();Clock.reset();Stock.lastLevel=index;Stock.plan=BuildPlan::capture(Game);SaveStock();
    };
    auto clearChallengeRun=[&](){
        ChallengeFinished=ChallengeFailed=false;
        ChallengeScore=0;LastReward=LastCredits=0;PersonalBest=false;
    };
    auto restartWeekly=[&](){
        // A gauntlet is one uninterrupted five-stage attempt. Retrying or
        // rebuilding a stage after rolling begins cannot erase its damage.
        Challenge.restart(Game);
        clearChallengeRun();
        ConfigureBoard();
        Drag=TowerDrag{};GearDrag.cancel();Clock.reset();Motion.reset();
    };
    auto startRun=[&](){
        if(Challenge.active()){
            if(Challenge.kind==ChallengeKind::Weekly &&
                (Game.phase!=Phase::Build || ChallengeFinished || ChallengeFailed || Challenge.finished)){
                restartWeekly();return;
            }
            if(ChallengeFinished || ChallengeFailed || Challenge.finished){
                // Single-board retry preserves this exact lighthouse plan
                // and deterministic remix, unlike restarting a gauntlet.
                Challenge.index=0;Challenge.health=100;Challenge.totalSeconds=0;
                Challenge.lastStageMilliseconds=0;Challenge.finished=Challenge.success=false;
                clearChallengeRun();
            }
        }
        if(CampaignPlaying()){Stock.lastLevel=Game.level;Stock.plan=BuildPlan::capture(Game);SaveStock();
            Game.rampStyle=Extra.rampStyle;Game.pipeStyle=Extra.pipeStyle;}
        if(Challenge.active()) Challenge.beginRun(Game); else Game.reset(true);
        Rewards.reset(Game);
        if(Game.phase==Phase::Run && CampaignPlaying()) Recording.begin(Game.level);
        Motion.reset();Clock.reset();
    };
    auto showMenu=[&](){
        if(CampaignPlaying() && Game.phase!=Phase::Won){
            Game.reset(false); Stock.lastLevel=Game.level;Stock.plan=BuildPlan::capture(Game);SaveStock();
        } else RestoreCampaign();
        Drag=TowerDrag{};GearDrag.cancel();
        ShowingTitle=true;ShowingChapters=false;ExtraScreen=0;
        Motion.reset();Clock.reset();
    };
    const Box ModuleSwitch{810,-48,150,42}, PreviewToggle{290,-48,328,42};
    const Box BlackoutButton{810,207,150,34}, ReboundButton{810,120,150,108};
    const Box CreatorWalls{-160,4,150,60}, CreatorPads{-160,72,150,60}, CreatorInventory{-160,140,150,60},
        CreatorRotate{-160,208,150,60}, CreatorNeedle{-160,276,150,50};
    if(EditingMap){
        bool back=pc.WasInputKeyJustPressed(EKeys::Escape);
        if(down && !Held){
            if(LandscapeLayout::Menu.contains(tap)) back=true;
            else if(CreatorWalls.contains(tap)) CreatorTool=0;
            else if(CreatorPads.contains(tap)){CreatorTool=1;CreatorPad=(CreatorPad+1)%Creator.board.padCount();}
            else if(CreatorInventory.contains(tap)){CreatorTool=2;CreatorPad=(CreatorPad+1)%Creator.board.count;}
            else if(CreatorRotate.contains(tap)) Creator.rotateSentinel();
            else if(CreatorNeedle.contains(tap)) Creator.rotateNeedle();
            else if(LandscapeLayout::Ramp.contains(tap)) Creator.cycleRequired();
            else if(LandscapeLayout::Pipe.contains(tap)){
                if(CopyCode(Creator.shareCode())) Notice=TEXT("Certified maze code copied.");
                else Notice=TEXT("Win a no-gear playtest to publish this maze.");
            } else if(LandscapeLayout::Refill.contains(tap)){
                if(Creator.importCode(PasteCode())){CreatorPad=0;Notice=TEXT("Imported map. Playtest to certify.");}
                else Notice=TEXT("Clipboard does not contain a valid custom maze.");
            } else if(LandscapeLayout::Play.contains(tap)){
                if(Creator.beginPlaytest(Game)){
                    EditingMap=false;CreatorPlaytest=true;Game.reset(false); ConfigureBoard();
                    Notice=TEXT("Place lights, then complete a no-gear run."); Clock.reset();Motion.reset();
                } else Notice=TEXT("Fix foundations or reconnect the start and exit first.");
            } else if(LandscapeLayout::Previous.contains(tap)){Creator.reset((Creator.templateStage+LevelCount-1)%LevelCount);CreatorPad=0;}
            else if(LandscapeLayout::Next.contains(tap)){Creator.reset((Creator.templateStage+1)%LevelCount);CreatorPad=0;}
            else if(LandscapeLayout::Chapter.contains(tap)){Creator.clear();CreatorPad=0;}
            else if(Box{0,0,800,400}.contains(tap)){
                if(CreatorTool==0) Creator.toggleWall(worldTap);
                else if(CreatorTool==1) Creator.movePad(CreatorPad%Creator.board.padCount(),worldTap);
                else Creator.cycleTower(CreatorPad%Creator.board.count);
                Notice=FString();
            }
        }
        SaveCreator();
        if(back){showMenu();Held=down;DrawTitleScreen();return;}
        Held=down;
    }
    const Phase beforeInput=Game.phase;
    if(!EditingMap && pc.WasInputKeyJustPressed(EKeys::Escape)){
        if(Game.phase==Phase::Run) Game.phase=Phase::Paused;
        else if(Game.phase==Phase::Paused){Game.phase=Phase::Run;Motion.reset();}
        else showMenu();
    }
    if(!ShowingTitle && !EditingMap && pc.WasInputKeyJustPressed(EKeys::Enter)){
        if(Game.phase==Phase::Build && Game.ready()) startRun();
        else if(Game.phase==Phase::Won) changeLevel(1);
        else if(Game.phase==Phase::Lost) startRun();
    }
    if(!ShowingTitle && !EditingMap && down && !Held) {
        if(Game.phase!=Phase::Run && LandscapeLayout::Menu.contains(tap)) showMenu();
        else if(Game.phase==Phase::Build) {
            if((LandscapeLayout::Previous.contains(tap) || LandscapeLayout::Next.contains(tap) || LandscapeLayout::Chapter.contains(tap)) && CreatorPlaytest) EnterCreator(false);
            else if(LandscapeLayout::Previous.contains(tap)) changeLevel(-1);
            else if(LandscapeLayout::Next.contains(tap)) changeLevel(1);
            else if(LandscapeLayout::Chapter.contains(tap)) changeLevel(10-Game.level%10);
            else if(PreviewToggle.contains(tap)) PreviewFrozen=!PreviewFrozen;
            else if(ModuleSwitch.contains(tap) && gearAllowed){GearPage=!GearPage; PlacingRebound=false;}
            else if(GearPage && gearAllowed && LandscapeLayout::Ramp.contains(tap)){
                BlackoutArmed=!BlackoutArmed && Extra.blackouts>0;
            } else if(GearPage && gearAllowed && ReboundButton.contains(tap)){
                if(Game.reboundPlaced){Game.removeRebound();PlacingRebound=false;}
                else PlacingRebound=Extra.rebounds>0;
            }
            else if(!GearPage && gearAllowed && LandscapeLayout::Ramp.contains(tap)){
                if(GearDrag.begin(Game,true,true,worldTap,available)) GearDragTouch=touch;
            } else if(!GearPage && gearAllowed && LandscapeLayout::Pipe.contains(tap)){
                if(GearDrag.begin(Game,false,true,worldTap,available)) GearDragTouch=touch;
            }
            else if(LandscapeLayout::Play.contains(tap) && Game.ready()) {
                startRun();
            } else {
                bool trayHit=false;
                for(int k=0;k<Game.board().count;k++)
                    if(LandscapeLayout::tower(Game.board().count,k).contains(tap)){
                        Drag.begin(Game,k,worldTap,true); DragTouch=touch; trayHit=true; break;
                    }
                if(!trayHit && Box{0,0,800,400}.contains(tap)){
                    if(PlacingRebound && gearAllowed){if(Game.placeRebound(worldTap)) PlacingRebound=false;Held=down;}
                    else {
                    // No sockets: pick up an already-placed upgrade or
                    // place/move a lighthouse. New upgrades originate in the tray.
                    float nearest=TowerDrag::SnapRadius;
                    int pad=-1;
                    for(int i=0;i<Game.board().padCount();i++){
                        const float distance=(worldTap-Game.board().pads[i]).length();
                        if(distance<nearest) { nearest=distance; pad=i; }
                    }
                    const float rampDist=Game.ramp>=0?(worldTap-Game.rampSite.center()).length():10000.f;
                    const float pipeDist=Game.pipe>=0?(worldTap-Game.pipeSite.center()).length():10000.f;
                    if(std::min(rampDist,pipeDist)<std::min(nearest,36.f)){
                        if(GearDrag.begin(Game,rampDist<=pipeDist,false,worldTap,available)) GearDragTouch=touch;
                    } else if(pad>=0){
                        for(int k=0;k<Game.board().count;k++)
                            if(Game.pad[k]==pad) Drag.begin(Game,k,worldTap,false);
                        if(Drag.tower<0) Game.place(pad);
                        DragTouch=touch;
                    }
                    }
                }
            }
        } else if(Game.phase==Phase::Run && gearAllowed && BlackoutArmed && BlackoutButton.contains(tap)){
            Game.triggerBlackout();
        } else if(LandscapeLayout::Pause.contains(tap)){
            if(Game.phase==Phase::Run) Game.phase=Phase::Paused;
            else if(Game.phase==Phase::Paused) {Game.phase=Phase::Run;Motion.reset();}
        } else if(LandscapeLayout::Rebuild.contains(tap)){
            if(CreatorPlaytest && Game.phase==Phase::Won) EnterCreator(false);
            else if(ChallengeFinished || ChallengeFailed){RestoreCampaign();ShowingTitle=true;ExtraScreen=1;}
            else if(Challenge.kind==ChallengeKind::Weekly && Game.phase==Phase::Won) changeLevel(1);
            else if(Challenge.kind==ChallengeKind::Weekly &&
                (Game.phase==Phase::Run || Game.phase==Phase::Paused)) restartWeekly();
            else {Game.reset(false);Rewards.reset(Game);}
        } else if(LandscapeLayout::Retry.contains(tap)){
            startRun();
        } else if(LandscapeLayout::Action.contains(tap)){
            if(Game.phase==Phase::Won) changeLevel(1);
            else if(Game.phase==Phase::Paused) { Game.phase=Phase::Run; Motion.reset(); }
            else if(Game.phase==Phase::Run) Motion.reset();
        }
    }
    if(ShowingTitle){Held=down;DrawTitleScreen();return;}
    if(beforeInput!=Game.phase) Clock.reset();
    if(GearDrag.active){
        auto finishGear=[&](){
            const Point drop=BoardMap::toView(GearDrag.cursor);
            const bool overTray=LandscapeLayout::Ramp.contains(drop) || LandscapeLayout::Pipe.contains(drop);
            GearDrag.release(Game,available,Box{0,0,800,400}.contains(drop),overTray);
        };
        if(GearDragTouch && !touch) finishGear();
        else if(!GearDragTouch && !mouseValid) GearDrag.cancel();
        else {
            GearDrag.update(Game,worldTap);
            if(!down) finishGear();
        }
    }
    if(Drag.tower>=0){
        // Touch release has no reliable coordinates. Retain its last contact.
        const auto releaseLight=[&](){
            const Point drop=BoardMap::toView(Drag.cursor);
            Drag.release(Game,Box{-160,0,150,400}.contains(drop));
        };
        if(DragTouch && !touch) releaseLight();
        else if(!DragTouch && !mouseValid) Drag=TowerDrag{};
        else {
            Drag.update(Game,worldTap);
            if(!down) releaseLight();
        }
    }
    Held=down;
    if(Game.phase==Phase::Build && CampaignPlaying()){
        const auto plan=BuildPlan::capture(Game);
        if(!(plan==Stock.plan) || Stock.lastLevel!=Game.level){
            Stock.plan=plan;Stock.lastLevel=Game.level;SaveStock();
        }
    }
    const auto& stage=Game.board();
    FVector tilt,rotation,gravity,acceleration;
    pc.GetInputMotionState(tilt,rotation,gravity,acceleration);
    const float elapsed=GetWorld()->GetDeltaSeconds();
    Point input{};
    if(Game.phase==Phase::Run){
        if(pc.WasInputKeyJustPressed(EKeys::C)) Motion.reset();
        input=Motion.sample({float(gravity.X),float(gravity.Y)},!gravity.IsNearlyZero(),elapsed,Stock.sensitivity);
        auto key=[&](FKey first,FKey second){return pc.IsInputKeyDown(first) || pc.IsInputKeyDown(second)?1.f:0.f;};
        const Point keyboard{key(EKeys::Right,EKeys::D)-key(EKeys::Left,EKeys::A),
            key(EKeys::Down,EKeys::S)-key(EKeys::Up,EKeys::W)};
        if(keyboard.length()>0) input=TiltInput::unit(keyboard);
    }
    const bool wasRunning=Game.phase==Phase::Run;
    const int beforeCells=Rewards.collected,beforeNear=Rewards.nearMisses,beforeTricks=Rewards.tricks;
    const bool beforeAir=Game.airborne(),beforePipe=Game.sheltered();
    if(!(Game.phase==Phase::Build && (PreviewFrozen || EditingMap)))
        Clock.advance(Game,input,elapsed,[&](const Maze& sim,float dt){
            Rewards.tick(sim,dt);
            if(CampaignPlaying()) Recording.sample(sim);
        });
    if(wasRunning && (Rewards.collected>beforeCells || Rewards.nearMisses>beforeNear || Rewards.tricks>beforeTricks ||
        Game.airborne()!=beforeAir || Game.sheltered()!=beforePipe || Game.phase==Phase::Won || Game.phase==Phase::Lost)){
        // Brief controller feedback on pickups and equipment transitions.
        // Platform support varies; the visual pulses remain available to everyone.
        pc.PlayDynamicForceFeedback(Game.phase==Phase::Won?.55f:.28f,Game.phase==Phase::Won?.16f:.055f,
            true,true,true,true,EDynamicForceFeedbackAction::Start);
    }
    if(wasRunning && (Game.phase==Phase::Won || Game.phase==Phase::Lost)) FinishRun(now);
    using C=FLinearColor;
    C ink(.006,.010,.016),mint(.22,.95,.70),gold(1,.64,.24),slate(.12,.17,.22);
    auto box=[&](Box b,C color){
        // Snap axis-aligned HUD fills to pixel boundaries without changing hit tests.
        const float left=FMath::RoundToFloat(ox+b.x*s),top=FMath::RoundToFloat(oy+b.y*s);
        const float right=FMath::RoundToFloat(ox+(b.x+b.w)*s),bottom=FMath::RoundToFloat(oy+(b.y+b.h)*s);
        if(right>left && bottom>top) DrawRect(color,left,top,right-left,bottom-top);
    };
    auto line=[&](Point a,Point b,C c,float w){
        DrawLine(ox+a.x*s,oy+a.y*s,ox+b.x*s,oy+b.y*s,c,w*s);
    };
    auto circle=[&](Point p,float r,C c){
        for(int i=0;i<32;i++){
            float a=i*Pi/16,b=(i+1)*Pi/16;
            line(p+Point{std::cos(a),std::sin(a)}*r,p+Point{std::cos(b),std::sin(b)}*r,c,2);
        }
    };
    // Subtle district hues, all on the same dark slate grid as the reference.
    const C road[]={C(.86,.94,1),C(.77,.96,1),C(.98,.88,.76),
        C(.82,.91,.99),C(.79,.83,1),C(.96,.82,.81)};
    const C trim[]={C(.55,.42,.26),C(.32,.62,.68),C(.80,.46,.19),
        C(.43,.56,.68),C(.39,.41,.68),C(.68,.34,.47)};
    const int chapter=FMath::Clamp(Game.level/10,0,5);
    const C edge=trim[chapter], cream(1,.91,.75),panel(.018,.023,.027);
    auto centered=[&](FString t,Box b,C color,float maxSize=1.5f){
        float tw=0,th=0;
        UFont* font=MenuFont();
        GetTextSize(t,tw,th,font,1.f);
        const float target=15.f*maxSize;
        const float zoom=s*FMath::Min((b.w-8)/FMath::Max(tw,1.f),
            FMath::Min(b.h-4,target)/FMath::Max(th,1.f));
        SharpText(Canvas,t,font,color,ox+(b.x+b.w*.5f)*s-tw*zoom*.5f,
                 oy+(b.y+b.h*.5f)*s-th*zoom*.5f,zoom,color.R>.15f);
    };
    const C muted(.69,.73,.72),surface(.024,.030,.034),steel(.28,.25,.22);
    // Rounded metal plaques are rendered with small pixel-snapped strips,
    // not a stretched UI screenshot; the original hit rectangles stay exact.
    auto rounded=[&](Box b,float r,C color){
        r=std::min(r,std::min(b.w,b.h)*.5f);
        box({b.x,b.y+r,b.w,b.h-2*r},color);
        for(float row=0;row<r;row+=1.f){
            const float dy=r-row-.5f;
            const float inset=r-std::sqrt(std::max(0.f,r*r-dy*dy));
            box({b.x+inset,b.y+row,b.w-2*inset,1},color);
            box({b.x+inset,b.y+b.h-row-1,b.w-2*inset,1},color);
        }
    };
    auto textureBox=[&](UTexture2D* texture,Box b,C tint,float u=0,float v=0,float uw=1,float vh=1){
        if(!texture || b.w<=0 || b.h<=0) return;
        DrawTexture(texture,ox+b.x*s,oy+b.y*s,b.w*s,b.h*s,u,v,uw,vh,tint,BLEND_Translucent);
    };
    auto plate=[&](Box b,float radius=10.f,bool active=false){
        rounded({b.x+2,b.y+3,b.w,b.h},radius,C(.004,.004,.005,.82));
        rounded(b,radius,active?mint:C(.65,.57,.45));
        rounded({b.x+1,b.y+1,b.w-2,b.h-2},std::max(1.f,radius-1),C(.25,.20,.15));
        rounded({b.x+5,b.y+5,b.w-10,b.h-10},std::max(1.f,radius-5),panel);
        if(MetalArt){
            textureBox(MetalArt.Get(),{b.x+radius,b.y+1,b.w-2*radius,4},C(1,.97,.88),0,.22f,1,.08f);
            textureBox(MetalArt.Get(),{b.x+radius,b.y+b.h-5,b.w-2*radius,4},C(.73,.65,.53),0,.68f,1,.08f);
            textureBox(MetalArt.Get(),{b.x+1,b.y+radius,4,b.h-2*radius},C(.96,.88,.76),.15f,0,.08f,1);
            textureBox(MetalArt.Get(),{b.x+b.w-5,b.y+radius,4,b.h-2*radius},C(.75,.64,.49),.76f,0,.08f,1);
        }
        if(active) rounded({b.x+1,b.y+1,b.w-2,b.h-2},std::max(1.f,radius-1),mint);
        if(active) rounded({b.x+4,b.y+4,b.w-8,b.h-8},std::max(1.f,radius-4),surface);
    };
    auto card=[&](Box b,bool active=false,bool enabled=true){
        rounded(b,7,active?mint:C(.23,.19,.16));
        rounded({b.x+1,b.y+1,b.w-2,b.h-2},6,C(.008,.009,.010));
        rounded({b.x+3,b.y+3,b.w-6,b.h-6},4,enabled?surface:panel);
        if(active) box({b.x+7,b.y+3,b.w-14,1},C(.55,1,.76));
        else box({b.x+7,b.y+2,b.w-14,1},C(.40,.32,.25));
    };
    auto button=[&](Box b,FString t,C color,bool enabled=true,bool primary=false){
        card(b,false,enabled);
        if(primary && enabled){
            rounded({b.x+3,b.y+3,b.w-6,b.h-6},5,C(.37,.80,.52));
            rounded({b.x+4,b.y+4,b.w-8,b.h-9},4,color);
            box({b.x+9,b.y+4,b.w-18,1},C(.80,1,.85));
        }
        centered(t,b,primary && enabled?ink:enabled?cream:muted,1.8f);
    };
    auto header=[&](Box b,FString title,C color){
        rounded(b,5,C(.020,.024,.026));
        box({b.x+5,b.y+b.h-2,b.w-10,1},C(.44,.35,.26));
        centered(title,b,color,1.55f);
    };
    auto chip=[&](Box b,FString value,bool emphasized){
        rounded(b,3,emphasized?C(.08,.19,.13):C(.045,.050,.052));
        centered(value,b,emphasized?mint:muted,1.12f);
    };
    auto disc=[&](Point p,float r,C color){
        for(float dy=-r;dy<=r;dy+=1.4f){
            float half=std::sqrt(std::max(0.f,r*r-dy*dy));
            line({p.x-half,p.y+dy},{p.x+half,p.y+dy},color,1.5f);
        }
    };
    DrawRect(ink,0,0,Canvas->SizeX,Canvas->SizeY);
    // Full-bleed night street behind the physical puzzle board, matching
    // the photographed industrial-tabletop feel of the visual reference.
    if((chapter==0 || !ChapterArt) && TitleStreet && TitleStreet->GetSizeX()>0 && TitleStreet->GetSizeY()>0){
        const float cover=FMath::Max(float(Canvas->SizeX)/TitleStreet->GetSizeX(),
                                      float(Canvas->SizeY)/TitleStreet->GetSizeY());
        const float tw=TitleStreet->GetSizeX()*cover,th=TitleStreet->GetSizeY()*cover;
        DrawTexture(TitleStreet.Get(),(Canvas->SizeX-tw)*.5f,(Canvas->SizeY-th)*.5f,tw,th,0,0,1,1);
        DrawRect(C(.001,.003,.005,.18f),0,0,Canvas->SizeX,Canvas->SizeY);
    } else if(ChapterArt){
        const float u=(chapter%2)*.5f,v=(chapter/2)*(1.f/3.f);
        const float du=1.f/ChapterArt->GetSizeX(),dv=1.f/ChapterArt->GetSizeY();
        DrawTexture(ChapterArt.Get(),ox-160*s,oy-75*s,1120*s,555*s,u+du,v+dv,.5f-2*du,1.f/3.f-2*dv);
    } else if(Street){
        DrawTexture(Street.Get(),ox-160*s,oy-200*s,1120*s,670*s,0,0,1,1,C::White);
    }
    plate({-8,-8,816,416},12);
    const bool finale=!EditingMap && !CreatorPlaytest && (Game.level+1)%10==0;
    if(finale){
        box({-7,-6,814,3},gold);box({-7,403,814,3},gold);
        box({-7,-6,3,412},edge);box({804,-6,3,412},edge);
    }
    box({0,0,800,400},C(.025,.045,.058));
    if(SlateArt){
        // One baked 12×6 material draw, rather than 72 per-frame texture
        // uploads, keeps the reference-style slate grid mobile-friendly.
        DrawTexture(SlateArt.Get(),ox,oy,800*s,400*s,0,0,1,1,road[chapter],
            BLEND_Translucent,1.f,false,(Game.level%2)?180.f:0.f,FVector2D(.5,.5));
    } else if(FloorArt){
        const float u=(chapter%2)*.5f,v=(chapter/2)*(1.f/3.f);
        textureBox(FloorArt.Get(),{0,0,800,400},C(.75,.85,.92),u+.002f,v+.002f,.496f,1.f/3.f-.004f);
        constexpr float tile=800.f/12;
        for(int row=1;row<6;row++) box({0,row*tile,800,1.2f},C(.004,.009,.012,.86));
        for(int col=1;col<12;col++) box({col*tile,0,1.2f,400},C(.004,.009,.012,.86));
    }
    // Inset board shadow and satin metal rim stay outside all collision areas.
    box({0,0,800,4},C(.002,.004,.006,.62));
    box({0,396,800,4},C(.002,.004,.006,.52));
    box({0,0,4,400},C(.002,.004,.006,.50));
    box({796,0,4,400},C(.002,.004,.006,.50));
    plate({-164,-53,158,48},8);
    plate({-4,-53,808,48},8);
    plate({806,-53,158,48},8);
    for(Point bolt: {Point{-4,-4},Point{804,-4},Point{-4,404},Point{804,404}}){
        disc(bolt,2.7f,C(.11,.08,.055));circle(bolt,2.7f,C(.62,.49,.32));
        line(bolt-Point{1,0},bolt+Point{1,0},C(.73,.62,.42),.7f);
    }
    constexpr float mapScale=BoardMap::Scale;
    Maze preview=Game;
    if(Drag.moving && (Drag.target>=0 || Box{-160,0,150,400}.contains(BoardMap::toView(Drag.cursor)))) {
        if(Drag.replacing>=0) preview.pad[Drag.replacing]=-1;
        preview.pad[Drag.tower]=Drag.target;
    }
    for(int i=0;i<stage.padCount();i++){
        const Point p=BoardMap::toView(stage.pads[i]);
        bool occupied=false;
        for(int k=0;k<stage.count;k++) occupied|=preview.pad[k]==i;
        if(!occupied){
            circle(p,16*mapScale,C(.16,.40,.27));
            circle(p,14*mapScale,mint);
            circle(p,12*mapScale,C(.31,.57,.43));
        } else {
            disc(p+Point{1.8f,2.5f},18*mapScale,C(.004,.006,.007));
            disc(p,15*mapScale,C(.18,.12,.06));
            circle(p,15*mapScale,C(.57,.41,.22));
        }
    }
    // Readable material inlays and industrial machinery. Their geometry
    // comes from the same deterministic feature objects used by simulation.
    const C featureColors[]={C(.23,.65,.84),C(.33,.48,.40),C(.64,.46,.30),C(.38,.61,.66),
        C(.95,.74,.25),C(.98,.56,.22),C(.75,.59,.36),C(.83,.53,.32),C(.23,.32,.42),
        C(.73,.89,.95),C(.67,.37,.85),C(.40,.72,.61),C(.99,.76,.35)};
    const TCHAR* featureNames[]={TEXT("ICE"),TEXT("GRIP"),TEXT("GRAVEL"),TEXT("BELT"),
        TEXT("LIGHT"),TEXT("PLATE"),TEXT("GATE"),TEXT("TIMED"),TEXT("SHADE"),TEXT("MIRROR"),
        TEXT("MAGNET"),TEXT("ONE WAY"),TEXT("RESCUE")};
    for(int i=0;i<Game.featureCount;i++){
        const auto& f=Game.features[i];
        if(!isFloorFeature(f.kind)) continue;
        const Box t=BoardMap::toView(Game.featureBounds(i));
        const C color=featureColors[int(f.kind)];
        box(t,color);
        box({t.x+2,t.y+2,t.w-4,t.h-4},C(color.R*.56f,color.G*.56f,color.B*.56f));
        if(f.kind==FeatureKind::Conveyor){
            const Point center{t.x+t.w*.5f,t.y+t.h*.5f};
            const Point dir=f.axis,side{-dir.y,dir.x};
            for(int j=-1;j<=1;j++){
                const Point p=center+dir*(j*12.f);
                line(p-dir*3+side*5,p+dir*4,cream,1.6f);line(p-dir*3-side*5,p+dir*4,cream,1.6f);
            }
        } else centered(featureNames[int(f.kind)],t,cream,.88f);
    }
    // Canvas lines ignore alpha. Use a single translucent, vertex-colored
    // cone mesh instead. Ray endpoints stay clipped to actual collision walls.
    auto vertex=[&](Point p){const Point v=BoardMap::toView(p); return FVector2D(ox+v.x*s,oy+v.y*s);};
    auto tri=[&](TArray<FCanvasUVTri>& mesh,Point a,Point b,Point d,C ac,C bc,C dc){
        FCanvasUVTri t;
        t.V0_Pos=vertex(a); t.V1_Pos=vertex(b); t.V2_Pos=vertex(d);
        t.V0_UV=t.V1_UV=t.V2_UV=FVector2D(.5f,.5f);
        t.V0_Color=ac; t.V1_Color=bc; t.V2_Color=dc;
        mesh.Add(t);
    };
    for(int k=0;k<stage.count;k++) if(!EditingMap && preview.pad[k]>=0 && preview.lit(k)){
        const Point origin=stage.pads[preview.pad[k]];
        const float spread=preview.width(k),maxRange=preview.range(k);
        const int rayCount=FMath::Clamp(FMath::CeilToInt(spread*85*mapScale),24,300);
        const int beams=Game.type(k)==Tower::Twins?2:1;
        TArray<FCanvasUVTri> mesh;
        mesh.Reserve(rayCount*3*beams);
        const bool needle=Game.type(k)==Tower::Needle;
        const C light=needle?C(1.f,.87f,.48f,.53f):preview.type(k)==Tower::Scanner?C(.25f,.90f,1.f,.48f):C(1.f,.76f,.28f,.48f);
        auto tint=[&](float distance){
            return C(light.R,light.G,light.B,FMath::Lerp(needle?.58f:.48f,needle?.19f:.14f,FMath::Clamp(distance/maxRange,0.f,1.f)));
        };
        auto boundedReach=[&](Point dir){
            float limit=preview.reach(k,dir);
            if(dir.x>0.0001f) limit=std::min(limit,(WorldWidth-origin.x)/dir.x);
            if(dir.x<-.0001f) limit=std::min(limit,-origin.x/dir.x);
            if(dir.y>0.0001f) limit=std::min(limit,(WorldHeight-origin.y)/dir.y);
            if(dir.y<-.0001f) limit=std::min(limit,-origin.y/dir.y);
            return std::max(0.f,limit);
        };
        if(preview.type(k)==Tower::Pulse){
            const float outer=preview.pulseRadius(k)+Maze::pulseThickness*.5f;
            const float inner=std::max(0.f,outer-Maze::pulseThickness);
            for(int j=0;j<90;j++){
                const float a0=j*2*Pi/90,a1=(j+1)*2*Pi/90;
                const Point d0{std::cos(a0),std::sin(a0)},d1{std::cos(a1),std::sin(a1)};
                const float r0=std::min(outer,boundedReach(d0)),r1=std::min(outer,boundedReach(d1));
                if(r0<=inner || r1<=inner) continue;
                const C pulse(1,.45f,.73f,.48f);
                tri(mesh,origin+d0*inner,origin+d0*r0,origin+d1*r1,pulse,pulse,pulse);
                tri(mesh,origin+d0*inner,origin+d1*r1,origin+d1*inner,pulse,pulse,pulse);
            }
        } else for(int beam=0;beam<beams;beam++){
            const float startAngle=preview.angle(k)+beam*Pi-spread*.5f;
            Point d0{std::cos(startAngle),std::sin(startAngle)};
            float len0=boundedReach(d0);
            for(int ray=0;ray<rayCount;ray++){
                // Reuse the preceding endpoint; the expanded campaign has
                // more walls, so avoid duplicate per-ray wall clipping.
                const float nextA=startAngle+spread*float(ray+1)/rayCount;
                const Point d1{std::cos(nextA),std::sin(nextA)};
                const float len1=boundedReach(d1);
                const Point mid0=origin+d0*(len0*.55f),mid1=origin+d1*(len1*.55f);
                const Point far0=origin+d0*len0,far1=origin+d1*len1;
                const C midTint0=tint(len0*.55f),midTint1=tint(len1*.55f);
                tri(mesh,origin,mid0,mid1,light,midTint0,midTint1);
                tri(mesh,mid0,far0,far1,midTint0,tint(len0),tint(len1));
                tri(mesh,mid0,far1,mid1,midTint0,tint(len1),midTint1);
                d0=d1; len0=len1;
            }
        }
        if(WhiteArt && WhiteArt->GetResource()){
            FCanvasTriangleItem item(mesh,WhiteArt->GetResource());
            item.BlendMode=SE_BLEND_Translucent;
            Canvas->DrawItem(item);
        } else Canvas->K2_DrawTriangle(nullptr,mesh);
        for(int i=0;i<preview.featureCount;i++){
            Point reflectOrigin{},reflectDir{};float reflectLength=0;
            if(preview.reflectedBeam(k,i,reflectOrigin,reflectDir,reflectLength)){
                const Point side{-reflectDir.y,reflectDir.x};
                TArray<FCanvasUVTri> reflected;
                const C gleam(.80f,.94f,1.f,.45f),fade(.80f,.94f,1.f,.10f);
                const Point end=reflectOrigin+reflectDir*reflectLength;
                tri(reflected,reflectOrigin, end+side*8,end-side*8,gleam,fade,fade);
                if(WhiteArt && WhiteArt->GetResource()){
                    FCanvasTriangleItem item(reflected,WhiteArt->GetResource());item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(item);
                } else Canvas->K2_DrawTriangle(nullptr,reflected);
            }
        }
    }
    // Draw continuous welded walls in layers, keeping the visible solid
    // footprint identical to collision. Cast shadows are strictly cosmetic.
    for(Box worldWall:stage.walls) if(worldWall.w && worldWall.h){
        const Box w=BoardMap::toView(worldWall);
        box({w.x+2.7f,w.y+4.f,w.w,w.h},C(.002,.003,.004,.83));
        box({w.x+1.5f,w.y+2.2f,w.w,w.h},C(.007,.009,.012,.56));
    }
    for(Box worldWall:stage.walls) if(worldWall.w && worldWall.h){
        const Box w=BoardMap::toView(worldWall);
        box(w,C(.26,.19,.13));
        if(MetalArt){
            // Sample a small varied grain window, avoiding stretched stripes.
            const float u=std::fmod(worldWall.x*.0009f+worldWall.y*.0006f,.6f);
            const float v=std::fmod(worldWall.y*.0011f+worldWall.x*.0004f,.6f);
            textureBox(MetalArt.Get(),w,C(.94,.88,.81),u,v,w.w>=w.h?.38f:.09f,w.w>=w.h?.09f:.38f);
        } else if(WallArt){
            const bool horizontal=w.w>=w.h;
            const Point center{w.x+w.w*.5f,w.y+w.h*.5f};
            const float length=horizontal?w.w:w.h,thickness=horizontal?w.h:w.w;
            DrawTexture(WallArt.Get(),ox+(center.x-length*.5f)*s,oy+(center.y-thickness*.5f)*s,
                length*s,thickness*s,0,0,1,1,C(1,.94,.86),BLEND_Translucent,1.f,false,horizontal?0.f:90.f,FVector2D(.5,.5));
        } else box({w.x+1,w.y+1,w.w-2,w.h-2},C(.48,.46,.43));
    }
    // Bright upper face and dark oxidized side; joints share the silhouette
    // pass above and have no black seams dividing adjacent wall pieces.
    for(Box worldWall:stage.walls) if(worldWall.w && worldWall.h){
        const Box w=BoardMap::toView(worldWall);
        const C rim(.81,.76,.67),iron(.23,.15,.10);
        if(w.w>=w.h){
            box({w.x,w.y,w.w,1.35f},rim);
            box({w.x,w.y+w.h-2.3f,w.w,2.3f},iron);
            box({w.x,w.y+w.h-3.1f,w.w,.7f},C(.45,.31,.20));
        } else {
            box({w.x,w.y,1.35f,w.h},rim);
            box({w.x+w.w-2.3f,w.y,2.3f,w.h},iron);
            box({w.x+w.w-3.1f,w.y,.7f,w.h},C(.45,.31,.20));
        }
    }
    for(int i=0;i<Game.featureCount;i++){
        const auto& f=Game.features[i];
        if(isFloorFeature(f.kind)) continue;
        const Box b=BoardMap::toView(Game.featureBounds(i));
        const C color=featureColors[int(f.kind)];
        const Point p{b.x+b.w*.5f,b.y+b.h*.5f};
        if(Game.phase==Phase::Build && (f.kind==FeatureKind::LightSwitch || f.kind==FeatureKind::PressurePlate)
            && f.link>=0 && f.link<Game.featureCount){
            const Point target=BoardMap::toView(Game.features[f.link].center()),delta=target-p;
            const float distance=delta.length();
            if(distance>0){
                const Point dir=delta*(1.f/distance);
                for(float segment=7;segment<distance-8;segment+=18)
                    line(p+dir*segment,p+dir*std::min(segment+6,distance-8),C(.41,.40,.29),1);
            }
        }
        if(isGateFeature(f.kind)){
            const bool open=Game.featureOpen(i);
            box(b,open?C(.12,.22,.18):C(.36,.22,.12));
            if(open){
                line({b.x,b.y},{b.x+b.w,b.y+b.h},mint,1.5f);
                circle(p,5,mint);
            } else {
                box({b.x+1,b.y+1,std::max(1.f,b.w-2),std::max(1.f,b.h-2)},color);
                for(int j=0;j<3;j++){
                    if(b.w>b.h) line({b.x+b.w*(j+1)/4,b.y},{b.x+b.w*(j+1)/4,b.y+b.h},ink,1.2f);
                    else line({b.x,b.y+b.h*(j+1)/4},{b.x+b.w,b.y+b.h*(j+1)/4},ink,1.2f);
                }
            }
            if(f.kind==FeatureKind::OneWay){
                const Point tip=p+f.axis*14,tail=p-f.axis*14,side{-f.axis.y,f.axis.x};
                line(tail,tip,cream,2);line(tip,tip-f.axis*6+side*5,cream,2);line(tip,tip-f.axis*6-side*5,cream,2);
            }
        } else if(f.kind==FeatureKind::Shadow || f.kind==FeatureKind::Mirror){
            box(b,ink);box({b.x+1,b.y+1,std::max(1.f,b.w-2),std::max(1.f,b.h-2)},color);
            if(f.kind==FeatureKind::Mirror) line(p-f.axis*10,p+f.axis*10,cream,2);
        } else {
            const bool activeFeature=Game.featureActive(i);
            if(f.kind==FeatureKind::Rescue){
                if(Game.rescueCollected) continue;
                disc(p+Point{2,2},9,ink);disc(p,7.5f,activeFeature?C(.98,.78,.30):steel);
                disc(p-Point{2.4f,2.2f},2.9f,cream);circle(p,9.8f,activeFeature?mint:gold);
                centered(activeFeature?TEXT("RESCUE"):TEXT("LOCKED"),{p.x-26,p.y+10,52,15},activeFeature?mint:gold,.85f);
            } else {
                disc(p,10*mapScale+3,color);disc(p,9*mapScale,activeFeature?mint:ink);
                circle(p,14*mapScale,activeFeature?mint:color);
                centered(featureNames[int(f.kind)],{p.x-30,p.y+12,60,14},activeFeature?mint:cream,.82f);
            }
        }
    }
    if(EditingMap){
        plate({-164,-4,158,408},10);plate({806,-4,158,408},10);
        header(LandscapeLayout::LightsHeader,TEXT("EDIT TOOLS"),mint);
        header(LandscapeLayout::SuppliesHeader,TEXT("CUSTOM MAZE"),mint);
        button(LandscapeLayout::Previous,TEXT("<"),edge);
        button(LandscapeLayout::Next,TEXT(">"),edge);
        button(LandscapeLayout::Chapter,TEXT("CLEAR WALLS"),edge);
        header(LandscapeLayout::Stage,TEXT("LEVEL CREATOR"),cream);
        button(LandscapeLayout::Menu,TEXT("MENU"),edge);
        button(CreatorWalls,CreatorTool==0?TEXT("WALLS  *"):TEXT("WALLS"),edge);
        button(CreatorPads,FString::Printf(TEXT("PAD %d  %s"),CreatorPad%Creator.board.padCount()+1,CreatorTool==1?TEXT("*"):TEXT("")),edge);
        button(CreatorInventory,FString::Printf(TEXT("LIGHT %d  %s"),CreatorPad%Creator.board.count+1,CreatorTool==2?TEXT("*"):TEXT("")),edge);
        button(CreatorRotate,FString::Printf(TEXT("SENTINEL %d"),Creator.board.sentinelHeading*45),edge);
        button(CreatorNeedle,FString::Printf(TEXT("NEEDLE %d"),Creator.board.needleHeading*15),edge);
        button(LandscapeLayout::Ramp,FString::Printf(TEXT("LIGHTS %d / %d"),Creator.board.required,Creator.board.count),edge);
        button(LandscapeLayout::Pipe,Creator.certified?TEXT("COPY MAP CODE"):TEXT("WIN TEST FIRST"),edge,Creator.certified);
        button(LandscapeLayout::Refill,TEXT("PASTE MAP CODE"),edge);
        button(LandscapeLayout::Play,TEXT("PLAYTEST"),mint,Creator.valid(),true);
        const TCHAR* tools[]={TEXT("Tap an internal grid edge to add or remove a wall."),TEXT("Tap a cell to reposition the selected foundation."),TEXT("Tap the board to cycle the selected lighthouse type.")};
        Point route[72];
        const int pathCount=Creator.route(route);
        for(int n=1;n<pathCount;n++) line(BoardMap::toView(route[n-1]),BoardMap::toView(route[n]),C(.15,.66,.42),2);
        const TCHAR* editTowerNames[]={TEXT("Sentinel"),TEXT("Watchman"),TEXT("Beacon"),TEXT("Floodlight"),TEXT("Twins"),TEXT("Strobe"),TEXT("Needle"),TEXT("Tracker"),TEXT("Scanner"),TEXT("Pulse")};
        for(int i=0;i<Creator.board.padCount();i++){
            const Point p=BoardMap::toView(Creator.board.pads[i]);disc(p,9,ink);circle(p,12,CreatorTool==1 && i==CreatorPad%Creator.board.padCount()?gold:mint);
            centered(FString::Printf(TEXT("%d"),i+1),{p.x-12,p.y-12,24,24},cream,1.1f);
        }
        card({90,335,620,58});
        centered(Notice.IsEmpty()?FString(tools[CreatorTool]):Notice,{90,337,620,28},cream,1.1f);
        centered(FString::Printf(TEXT("%s   |   %s   |   %s"),editTowerNames[int(Creator.board.inventory[CreatorPad%Creator.board.count])],
            Creator.valid()?TEXT("CONNECTED"):TEXT("FIX MAP"),Creator.certified?TEXT("CERTIFIED"):TEXT("NOT PLAYTESTED")),{90,365,620,25},mint,1.1f);
        circle(BoardMap::toView(Start),13,mint);circle(BoardMap::toView(Goal),13,gold);
        return;
    }
    bool build=Game.phase==Phase::Build;
    C cyan(.08,.65,1);
    auto equipment=[&](int index,Point center,float size,float degrees,C tint=C::White){
        if(GearArt && (index==6 || index==7)){
            const float insetU=1.f/GearArt->GetSizeX(),insetV=1.f/GearArt->GetSizeY();
            DrawTexture(GearArt.Get(),ox+(center.x-size*.5f)*s,oy+(center.y-size*.5f)*s,
                size*s,size*s,(index-6)*.5f+insetU,insetV,.5f-2*insetU,1-2*insetV,
                tint,BLEND_Translucent,1.f,false,degrees,FVector2D(.5,.5));
            return true;
        }
        if(!EquipmentArt) return false;
        const float cell=1.f/3.f,insetU=1.f/EquipmentArt->GetSizeX(),insetV=1.f/EquipmentArt->GetSizeY();
        DrawTexture(EquipmentArt.Get(),ox+(center.x-size*.5f)*s,oy+(center.y-size*.5f)*s,
            size*s,size*s,(index%3)*cell+insetU,(index/3)*cell+insetV,
            cell-2*insetU,cell-2*insetV,tint,BLEND_Translucent,1.f,false,degrees,FVector2D(.5,.5));
        return true;
    };
    auto crossingArt=[&](Point center,Point axis,bool jump,float size=1.f){
        Point side{-axis.y,axis.x};
        const C shell=jump?gold:cyan;
        line(center-axis*(24*size)+side*(3*size),center+axis*(24*size)+side*(3*size),ink,34*size);
        line(center-axis*(24*size),center+axis*(24*size),shell,31*size);
        line(center-axis*(22*size),center+axis*(22*size),jump?C(.32,.19,.07):C(.10,.16,.20),25*size);
        if(jump){
            // Grated metal, longitudinal rails and an elevated lip.
            for(int rung=-16;rung<=16;rung+=6){
                Point q=center+axis*(rung*size);
                line(q-side*(11*size),q+side*(11*size),edge,1.7f*size);
            }
            for(float sign:{-1.f,1.f}) line(center-axis*(22*size)+side*(sign*13*size),
                center+axis*(22*size)+side*(sign*13*size),gold,2.5f*size);
        } else {
            // Rounded pipe shell with steel bands; center stripe catches light.
            line(center-axis*(20*size),center+axis*(20*size),C(.19,.34,.46),13*size);
            line(center-axis*(19*size)-side*(4*size),center+axis*(19*size)-side*(4*size),C(.32,.54,.66),2*size);
            for(float sign:{-1.f,1.f}){
                Point q=center+axis*(sign*20*size);
                line(q-side*(15*size),q+side*(15*size),cyan,3*size);
                disc(q,4*size,ink);
            }
        }
    };
    // Draw only objects the player actually placed, with no preset socket marks.
    auto placedAddon=[&](const Crossing& site,bool jump){
        const Point center=BoardMap::toView(site.center()),axis=site.axis();
        const float orientation=std::atan2(axis.y,axis.x)*180.f/Pi;
        if(!equipment(jump?6:7,center,78.f*mapScale,orientation+(jump && !GearArt?29.f:0.f)))
            crossingArt(center,axis,jump,mapScale);
        if(!jump && Game.pulling()){
            const float pulse=16.f+8.f*std::sin(Game.time*12);
            circle(center,pulse*mapScale,cyan);
        }
    };
    if(Game.ramp>=0 && !(GearDrag.active && GearDrag.moving && GearDrag.jump)) placedAddon(Game.rampSite,true);
    if(Game.pipe>=0 && !(GearDrag.active && GearDrag.moving && !GearDrag.jump)) placedAddon(Game.pipeSite,false);
    const Point startMarker=BoardMap::toView(Start),exitMarker=BoardMap::toView(Goal);
    if(build){
        circle(startMarker,20*mapScale,C(.31,.47,.46));
    }
    disc(exitMarker,26*mapScale,C(.021,.13,.08));
    disc(exitMarker,23*mapScale,C(.18,.60,.36));
    disc(exitMarker+Point{0,2}*mapScale,18*mapScale,C(.008,.019,.014));
    circle(exitMarker,26*mapScale,C(.29,.65,.42));
    circle(exitMarker,24*mapScale,C(.61,1,.73));
    circle(exitMarker,21*mapScale,mint);
    centered(Game.rescueMode&&!Game.rescueCollected?TEXT("LOCKED"):TEXT("EXIT"),{exitMarker.x-24,exitMarker.y-8,48,16},
        Game.rescueMode&&!Game.rescueCollected?gold:cream,.85f);
    const TCHAR* names[]={TEXT("Sentinel"),TEXT("Watchman"),TEXT("Beacon"),
                          TEXT("Floodlight"),TEXT("Twins"),TEXT("Strobe"),TEXT("Needle"),TEXT("Tracker"),TEXT("Scanner"),TEXT("Pulse")};
    const TCHAR* symbols[]={TEXT("S"),TEXT("W"),TEXT("B"),TEXT("F"),TEXT("T"),TEXT("St"),TEXT("N"),TEXT("Tr"),TEXT("Sc"),TEXT("P")};
    auto towerIcon=[&](int k,Point p,float size,C tint=C::White,bool inventory=false){
        const Tower type=Game.type(k);
        const float heading=(type==Tower::Beacon || type==Tower::Strobe)?0.f:Game.angle(k)*180.f/Pi;
        C artTint=tint;
        if(int(type)>int(Tower::Needle)){
            const C accent=type==Tower::Tracker?C(.96,.56,.23):type==Tower::Scanner?C(.22,.78,.92):C(.93,.39,.77);
            if(inventory){
                disc(p,size*.41f,C(.10,.16,.19));circle(p,size*.40f,accent);
                const float ang=Game.angle(k);
                if(type!=Tower::Pulse){
                    for(float a=-.16f;a<=.16f;a+=.08f){
                        const Point ray{std::cos(ang+a),std::sin(ang+a)};
                        line(p,p+ray*(size*.43f),accent,1.4f);
                    }
                } else circle(p,size*(.17f+.20f*std::fmod(Game.time,3.f)/3),accent);
            }
            if(ExpansionTowerArt){
                const float visual=inventory?size*.88f:std::min(size*2.12f,std::max(size*1.15f,(p.y+4)/.83f));
                const int cell=int(type)-int(Tower::Tracker);
                const float u=(cell+.006f)/3.f;
                const float yOffset=inventory?.60f:.83f;
                DrawTexture(ExpansionTowerArt.Get(),ox+(p.x-visual*.5f)*s,oy+(p.y-visual*yOffset)*s,
                    visual*s,visual*s,u,.003f,.3293f,.994f,Game.lit(k)?tint:C(tint.R*.5f,tint.G*.5f,tint.B*.5f,tint.A),BLEND_Translucent);
            } else {
                disc(p,size*.37f,C(.17,.23,.27));circle(p,size*.36f,accent);
                centered(symbols[int(type)],{p.x-size*.25f,p.y-size*.24f,size*.5f,size*.5f},cream,1.0f);
            }
            return;
        }
        if(!Game.lit(k)) artTint=C(tint.R*.52f,tint.G*.52f,tint.B*.52f,tint.A);
        // Upright miniature tower bodies remain vertical on the slate board.
        // Physics and the visible clipped beam still use their exact heading.
        if(LighthouseArt && !inventory){
            const int cell=int(type);
            const float u=(cell%4)*.25f,v=(cell/4)*.5f;
            const float visual=std::min(size*2.12f,std::max(size*1.15f,(p.y+4)/.83f));
            DrawTexture(LighthouseArt.Get(),ox+(p.x-visual*.5f)*s,oy+(p.y-visual*.83f)*s,
                visual*s,visual*s,u,v,.25f,.5f,artTint,BLEND_Translucent);
            return;
        }
        if(!inventory && type==Tower::Needle && NeedleArt){
            DrawTexture(NeedleArt.Get(),ox+(p.x-size*.5f)*s,oy+(p.y-size*.5f)*s,
                size*s,size*s,0,0,1,1,artTint,BLEND_Translucent,1.f,false,heading,FVector2D(.5,.5));
            return;
        }
        if(!inventory && type!=Tower::Needle && equipment(int(type),p,size,heading,artTint)) return;
        if(LighthouseIcons){
            const int frame=Game.iconFrame(k);
            DrawTexture(LighthouseIcons.Get(),ox+(p.x-size*.5f)*s,oy+(p.y-size*.5f)*s,
                size*s,size*s,(frame%16)/16.f,(frame/16)/32.f,1.f/16,1.f/32,
                tint,BLEND_Translucent,1.f,false,Game.iconRotation(k),FVector2D(.5,.5));
            // Keep the animated GIF behaviour preview visible around the
            // physical model; the inventory is not a static icon.
            if(inventory && LighthouseArt){
                const int cell=int(type);
                const float visual=size*.90f;
                DrawTexture(LighthouseArt.Get(),ox+(p.x-visual*.5f)*s,oy+(p.y-visual*.60f)*s,
                    visual*s,visual*s,(cell%4)*.25f,(cell/4)*.5f,.25f,.5f,artTint,BLEND_Translucent);
            }
        } else if(type==Tower::Needle || !equipment(int(type),p,size,heading,artTint)) {
            disc(p,size*.40f,slate);
            circle(p,size*.40f,edge);
            centered(symbols[int(Game.type(k))],{p.x-size*.5f,p.y-size*.5f,size,size},cream,1.2f);
        }
    };
    for(int k=0;k<stage.count;k++) if(preview.pad[k]>=0){
        Point p=BoardMap::toView(stage.pads[preview.pad[k]]);
        disc(p+Point{2,3}*mapScale,21*mapScale,ink);
        disc(p,17*mapScale,C(.14,.11,.09));
        circle(p,17*mapScale,Game.lit(k)?gold:edge);
        towerIcon(k,p,49*mapScale);
        if(build && Game.fixedHeading(k)){
            // A locked heading is visible at planning time; moving the
            // tower changes the pad but never changes this direction.
            const float heading=Game.angle(k);
            const Point arrowDir{std::cos(heading),std::sin(heading)},arrowSide{-arrowDir.y,arrowDir.x};
            const Point tip=p+arrowDir*(32*mapScale),base=p+arrowDir*(23*mapScale);
            line(base,tip,cream,2.2f);
            line(tip,base+arrowSide*(5*mapScale),cream,2.2f);
            line(tip,base-arrowSide*(5*mapScale),cream,2.2f);
        }
        if(build && Game.selected==k) circle(p,21*mapScale,mint);
    }
    if(Game.reboundPlaced){
        const Point p=BoardMap::toView(Game.reboundSite);disc(p,15,ink);
        circle(p,14,C(.70,.45,.98));circle(p,10,C(.70,.45,.98));
        line(p-Point{7,2},p+Point{0,-7},cream,2);line(p+Point{0,-7},p+Point{7,2},cream,2);
    }
    for(int i=0;i<Rewards.cellCount;i++) if(!Rewards.cells[i].taken && Rewards.cells[i].revealed){
        const Point p=BoardMap::toView(Rewards.cells[i].pos);
        const C gleam=Rewards.cells[i].secret?C(.72,.45,1):C(.21,.95,.94);
        const float radius=7.0f+1.2f*std::sin(Game.time*5+i);
        disc(p,9.5f,ink);circle(p,10.5f,gleam);
        for(int q=0;q<4;q++){
            const float a=q*Pi/2,b=(q+1)*Pi/2;
            line(p+Point{std::cos(a),std::sin(a)}*radius,p+Point{std::cos(b),std::sin(b)}*radius,gleam,2);
        }
        disc(p,3.3f,gleam);
    }
    if(Game.phase==Phase::Run && CampaignPlaying() && BestGhost.level==Game.level){
        Point ghost{};
        if(BestGhost.at(Game.time,ghost)){
            const Point p=BoardMap::toView(ghost);
            circle(p,7,C(.30,.72,.87));circle(p,5,C(.45,.84,1));
        }
    }
    const C hot(.98,.24,.12),silver(.78,.84,.90);
    const Point ground=BoardMap::toView(Game.ball);
    const float lift=Game.airHeight()*mapScale;
    if(!Game.sheltered() || Game.pulling()){
        const bool flying=Game.airborne();
        disc(ground+Point{2,3}*mapScale,9*mapScale+lift*.075f,C(.005,.008,.014,.85f));
        // Keep the projected sphere inside the board near the top edge,
        // without hiding height: its scale and shadow still show the arc.
        const float visualLift=flying?std::min(lift,std::max(0.f,ground.y-9.f)):0.f;
        const Point marble=ground-Point{0,visualLift};
        const float radius=10*mapScale+lift*.064f;
        const float travelSpeed=Game.velocity.length();
        const Point travelDir=flying?Game.direction:(travelSpeed>1.f?Game.velocity*(1.f/travelSpeed):Point{});
        const C skins[]={C::White,C(.22,.24,.32),C(.95,.61,.35),C(.35,.95,.90),C(.98,.89,.76)};
        const C trails[]={C(.75,.86,1),C(1,.82,.35),C(.32,.82,1),C(1,.44,.17),C(.64,.38,1)};
        const C skin=skins[std::clamp(Extra.skin,0,4)],trail=trails[std::clamp(Extra.trail,0,4)];
        if(Game.phase==Phase::Run && (flying || travelSpeed>160.f || (Extra.trail && travelSpeed>50))){
            const float streak=flying?13.f:FMath::Clamp(travelSpeed*.036f,5.f,14.f);
            // Two subtle translucent echoes indicate fast roll or launch.
            // The actual ball's center and ground shadow remain unambiguous.
            equipment(8,marble-travelDir*(streak*1.65f),radius*2.28f,0.f,C(trail.R,trail.G,trail.B,.08f));
            equipment(8,marble-travelDir*streak,radius*2.28f,0.f,C(trail.R,trail.G,trail.B,.19f));
        }
        if(!flying) circle(ground,10*mapScale+2.0f,C(.56,.75,.76));
        if(Game.bouncePulse>0) circle(ground,11*mapScale+(1-Game.bouncePulse/.25f)*7,trail);
        if(!equipment(8,marble,radius*2.28f,0.f,Game.damage()>0?C(1,.56f,.35f):skin)){
            disc(marble,radius,Game.damage()>0?hot:C(.22,.29,.34));
            disc(marble-Point{1.7f,2.0f},radius*.76f,Game.damage()>0?C(1,.55,.27):Extra.skin?skin:silver);
            disc(marble-Point{3.5f,4.2f},radius*.31f,C::White);
            circle(marble,radius,C(.74,.80,.84));
        }
    } else {
        // A brief trace within the pipe rather than drawing through its shell.
        circle(ground,5*mapScale,C(.12,.63,.85,.6));
    }

    if(Game.rescueMode && Game.rescueCollected && Game.phase==Phase::Run && !Game.sheltered()){
        const float speed=Game.velocity.length();
        const Point dir=speed>5?Game.velocity*(1.f/speed):Point{1,0};
        const Point companion=BoardMap::toView(Game.ball-dir*18);
        if(companion.x>=6 && companion.x<=794 && companion.y>=6 && companion.y<=394){
            disc(companion,6,ink);disc(companion,4.6f,gold);disc(companion-Point{1.3f,1.4f},1.7f,cream);
        }
    }

    // Stage selection belongs to the board header, not to the equipment trays.
    if(build){
        if(CampaignPlaying()){
            button(LandscapeLayout::Previous,TEXT("<"),edge);
            button(LandscapeLayout::Next,TEXT(">"),edge);
        } else if(CreatorPlaytest) button(LandscapeLayout::Previous,TEXT("EDIT"),edge);
    }
    rounded(LandscapeLayout::Chapter,5,panel);
    centered(TEXT("TILTSHADE"),{LandscapeLayout::Chapter.x+2,LandscapeLayout::Chapter.y+1,
        LandscapeLayout::Chapter.w-4,25},cream,1.75f);
    centered(CreatorPlaytest?FString(TEXT("PLAYTEST")):Challenge.active()?FString(ChallengeLabel(Challenge.kind)):
        (Game.level+1)%10==0?FString(TEXT("CHAPTER FINALE")):FString(CampaignChapters[chapter]),{LandscapeLayout::Chapter.x+2,
        LandscapeLayout::Chapter.y+25,LandscapeLayout::Chapter.w-4,15},gold,1.f);
    const int stars=Stock.hasCleared(Game.level)?std::max(1,Stock.records[Game.level].stars()):0;
    header(Game.phase==Phase::Run?Box{290,-48,434,42}:LandscapeLayout::Stage,
        CreatorPlaytest?FString(TEXT("NO-GEAR CUSTOM PLAYTEST")):Challenge.kind==ChallengeKind::Weekly?
            FString::Printf(TEXT("GAUNTLET %d / 5  |  %s"),std::clamp(Challenge.index+(Game.phase==Phase::Won&&!ChallengeFinished&&!ChallengeFailed?0:1),1,5),UTF8_TO_TCHAR(stage.name)):
            FString::Printf(TEXT("%02d / 60   %s%s"),Game.level+1,UTF8_TO_TCHAR(stage.name),
            build?(PreviewFrozen?TEXT("  | FROZEN"):TEXT("  | LIVE")):
            stars==3?TEXT("  ***"):stars==2?TEXT("  **"):stars==1?TEXT("  *"):TEXT("")),cream);
    if(Game.phase!=Phase::Run) button(LandscapeLayout::Menu,TEXT("MENU"),edge);
    if(build){
        header(LandscapeLayout::LightsHeader,Drag.replacing>=0?TEXT("SWAP LIGHT"):Drag.target>=0?TEXT("SNAPPED"):
            Drag.moving && Drag.source>=0?TEXT("DROP TO RETURN"):FString::Printf(TEXT("PLACE %d/%d"),Game.placedCount(),stage.required),mint);
        if(gearAllowed) button(ModuleSwitch,GearPage?TEXT("SPECIAL  >"):TEXT("GEAR  >"),edge);
        else header(LandscapeLayout::SuppliesHeader,TEXT("GEAR FREE"),cream);
        // One continuous background per rail; the individual controls read
        // as a collection instead of separate decorative frames.
        plate({-164,-4,158,408},10);
        plate({806,-4,158,408},10);
        for(int i=0;i<stage.count;i++){
            const Box b=LandscapeLayout::tower(stage.count,i);
            const bool placed=Game.pad[i]>=0;
            const bool fixedHeading=Game.fixedHeading(i);
            card(b,Game.selected==i,!placed);
            const C previewTint=placed?C(.56,.56,.56,1):C::White;
            if(b.w>100){
                // Wide rows keep the animated preview at
                // left, name and stock/placement state at right.
                const float sz=std::min(68.f,b.h-14);
                towerIcon(i,{b.x+38,b.y+b.h*.5f},sz,previewTint,true);
                centered(names[int(Game.type(i))],{b.x+75,b.y+b.h*.5f-21,b.w-79,23},placed?muted:cream,1.15f);
                chip({b.x+79,b.y+b.h*.5f+5,b.w-86,20},placed?TEXT("PLACED"):fixedHeading?TEXT("FIXED"):Game.type(i)==Tower::Tracker?TEXT("TRACKS"):Game.type(i)==Tower::Scanner?TEXT("SWEEPS"):Game.type(i)==Tower::Pulse?TEXT("RINGS"):TEXT("OPTION"),!placed);
            } else {
                const float sz=std::min(b.w-12,b.h-44);
                towerIcon(i,{b.x+b.w*.5f,b.y+(b.h-26)*.5f+4},sz,previewTint,true);
                centered(names[int(Game.type(i))],{b.x+2,b.y+b.h-25,b.w-4,22},placed?muted:cream,1.1f);
                const float chipWidth=placed?std::min(64.f,b.w-12):27.f;
                chip({b.x+b.w-chipWidth-5,b.y+5,chipWidth,17},placed?TEXT("PLACED"):TEXT("1"),!placed);
                if(fixedHeading && (!placed || b.w>100)) chip({b.x+4,b.y+5,b.w>100?43.f:30.f,17},TEXT("FIXED"),false);
            }
        }
        if(CampaignPlaying()){
            const unsigned earned=Extra.records[Game.level].medals;
            if(earned){
                card({320,4,160,27});
                centered(FString::Printf(TEXT("%s H  %s S  %s C"),earned&1?TEXT("*"):TEXT("-"),earned&2?TEXT("*"):TEXT("-"),earned&4?TEXT("*"):TEXT("-")),{320,4,160,27},gold,1.0f);
            }
        }
        if(!gearAllowed){
            card(LandscapeLayout::Ramp);
            centered(TEXT("NO UPGRADES"),{810,14,150,37},mint,1.3f);
            centered(TEXT("Use lights and skill"),{810,62,150,39},muted,1.12f);
            card(LandscapeLayout::Pipe);
            centered(FString::Printf(TEXT("CELLS %d"),Rewards.cellCount),{810,130,150,33},cyan,1.25f);
            centered(TEXT("Optional detours"),{810,169,150,29},muted,1.1f);
            card(LandscapeLayout::Refill);
            centered(Game.rescueMode?TEXT("RESCUE FIRST"):TEXT("BEAT THE MAZE"),{810,246,150,32},gold,1.12f);
            centered(Game.rescueMode?TEXT("Activate the plate"):TEXT("No stock consumed"),{810,284,150,28},muted,1.05f);
        } else if(GearPage){
            card(LandscapeLayout::Ramp,BlackoutArmed,Extra.blackouts>0);
            centered(TEXT("BLACKOUT"),{810,12,150,32},Extra.blackouts?gold:muted,1.4f);
            centered(FString::Printf(TEXT("%d   /   %s"),Extra.blackouts,BlackoutArmed?TEXT("ARMED"):TEXT("TAP TO ARM")),{810,49,150,28},cream,1.1f);
            centered(TEXT("3s near a lighthouse"),{810,81,150,25},muted,1.05f);
            card(ReboundButton,PlacingRebound||Game.reboundPlaced,Extra.rebounds>0);
            centered(TEXT("REBOUND"),{810,128,150,32},C(.72,.45,1),1.4f);
            centered(FString::Printf(TEXT("%d   /   %s"),Extra.rebounds,Game.reboundPlaced?TEXT("PLACED"):TEXT("TAP TO PLACE")),{810,165,150,28},cream,1.1f);
            centered(TEXT("Spring toward exit"),{810,197,150,25},muted,1.05f);
            card(LandscapeLayout::Refill);
            centered(PlacingRebound?TEXT("TAP CLEAR FLOOR"):TEXT("EARN OR BUY"),{810,243,150,33},mint,1.25f);
            centered(PlacingRebound?TEXT("Spring redirects speed"):TEXT("Workshop / credits"),{810,282,150,28},muted,1.1f);
        } else {
        for(int j=0;j<2;j++){
            const bool jump=j==0;
            const int units=jump?available.ramps:available.pipes;
            const bool equipped=(jump?Game.ramp:Game.pipe)>=0;
            const Box b=jump?LandscapeLayout::Ramp:LandscapeLayout::Pipe;
            card(b,GearDrag.active && GearDrag.jump==jump,units>0);
            const Point itemPosition{b.x+b.w*.5f,b.y+46};
            if(!equipment(jump?6:7,itemPosition,83,0.f)) crossingArt(itemPosition,{1,0},jump,1.5f);
            centered(FString::Printf(TEXT("%s  %s"),jump?TEXT("Ramp"):TEXT("Pipe"),
                UTF8_TO_TCHAR(ExpansionProgress::variantName(jump,jump?Extra.rampStyle:Extra.pipeStyle))),
                {b.x,b.y+78,b.w,25},units?cream:muted,1.45f);
            chip({b.x+b.w-35,b.y+5,30,19},FString::Printf(TEXT("%d"),units),units>0);
            if(equipped) chip({b.x+6,b.y+5,76,19},TEXT("PLACED"),true);
            else if(units>0) chip({b.x+6,b.y+5,48,19},TEXT("DRAG"),false);
        }
        const Box refill=LandscapeLayout::Refill;
        card(refill);
        if(GearDrag.active){
            const Point drop=BoardMap::toView(GearDrag.cursor);
            const bool remove=!GearDrag.fromTray && (LandscapeLayout::Ramp.contains(drop) || LandscapeLayout::Pipe.contains(drop));
            centered(remove?TEXT("DROP TO REMOVE"):GearDrag.valid?TEXT("DROP TO PLACE"):TEXT("DRAG TO PLACE"),
                {refill.x,refill.y+12,refill.w,27},GearDrag.valid || remove?mint:cream,1.25f);
            centered(remove?TEXT("Returns to stock"):TEXT("Clear floor or wall"),{refill.x,refill.y+40,refill.w,30},muted,1.12f);
        } else if(Stock.needsRefill()){
            const int remaining=static_cast<int>(Stock.nextSupplyIn(now));
            centered(TEXT("NEXT SUPPLY"),{refill.x,refill.y+7,refill.w,23},muted,1.15f);
            centered(FString::Printf(TEXT("%02d:%02d"),remaining/60,remaining%60),
                {refill.x,refill.y+30,refill.w,36},mint,2.f);
            const float progress=1.f-FMath::Clamp(float(remaining)/float(SupplyProgress::Interval),0.f,1.f);
            box({refill.x+13,refill.y+75,refill.w-26,4},steel);
            box({refill.x+13,refill.y+75,(refill.w-26)*progress,4},mint);
        } else {
            centered(TEXT("SUPPLIES FULL"),{refill.x,refill.y+16,refill.w,26},cream,1.12f);
            centered(TEXT("Ready to use"),{refill.x,refill.y+43,refill.w,29},muted,1.25f);
        }
        }
        button(LandscapeLayout::Play,Game.ready()?TEXT("PLAY"):FString::Printf(TEXT("%d LIGHTS LEFT"),Game.remaining()),
            mint,Game.ready(),true);
    } else {
        const bool won=Game.phase==Phase::Won,paused=Game.phase==Phase::Paused,lost=Game.phase==Phase::Lost;
        header(LandscapeLayout::LightsHeader,TEXT("STATUS"),muted);
        if(won || lost) header(LandscapeLayout::SuppliesHeader,TEXT("RESULT"),cream);
        plate({-164,-4,158,408},10);
        plate({806,-4,158,408},10);
        card({-160,4,150,112},false);
        centered(TEXT("HEALTH"),{-160,8,150,27},cream,1.2f);
        centered(FString::Printf(TEXT("%d HP"),Game.health>0?std::max(1,int(Game.health)):0),{-160,35,150,45},Game.health<35?hot:mint,2.0f);
        box({-148,92,126,10},slate);
        box({-148,92,126*Game.health*.01f,10},Game.health<35?hot:mint);
        card({-160,124,150,75},false);
        centered(FString::Printf(TEXT("PAR %.1fs"),Rewards.speedTarget),{-160,127,150,24},cream,1.15f);
        centered(FString::Printf(TEXT("%.1fs"),Game.time),{-160,153,150,38},mint,1.6f);
        card({-160,207,150,110},false);
        centered(FString::Printf(TEXT("SCORE %d"),Rewards.score),{-160,210,150,30},mint,1.35f);
        centered(FString::Printf(TEXT("CELLS %d / %d"),Rewards.collected,Rewards.cellCount),{-160,243,150,23},cyan,1.2f);
        centered(FString::Printf(TEXT("SHADOW %.1fs"),Rewards.shadowStreak),{-160,267,150,23},muted,1.05f);
        centered(FString::Printf(TEXT("NEAR %d | TRICKS %d"),Rewards.nearMisses,Rewards.tricks),{-160,291,150,22},gold,1.02f);
        if(Game.phase==Phase::Run && Rewards.eventSeconds>0){
            card({245,4,310,43},true);
            centered(Rewards.lastEvent==RewardEvent::ShadowChain?FString::Printf(TEXT("SHADOW CHAIN  ×%d"),Rewards.multiplier()):
                FString::Printf(TEXT("%s  +%d"),UTF8_TO_TCHAR(Rewards.eventTitle()),Rewards.lastPoints),{245,4,310,43},mint,1.5f);
        }
        if(Game.phase==Phase::Run && Game.rescueMode){
            card({810,62,150,64});
            centered(Game.rescueCollected?TEXT("RESCUED"):TEXT("FIND MARBLE"),{810,64,150,28},Game.rescueCollected?mint:gold,1.25f);
            centered(TEXT("Then reach exit"),{810,92,150,23},muted,1.05f);
        }
        if(Game.phase==Phase::Run && gearAllowed && BlackoutArmed){
            button(BlackoutButton,Game.blackoutRemaining>0?FString::Printf(TEXT("DARK %.1fs"),Game.blackoutRemaining):
                Game.usedBlackout?FString(TEXT("USED")):FString(TEXT("BLACKOUT")),gold,!Game.usedBlackout);
        }
        if(Game.phase==Phase::Run && CampaignPlaying() && BestGhost.durationMilliseconds){
            card({810,140,150,60});
            centered(TEXT("GHOST BEST"),{810,141,150,23},muted,1.05f);
            centered(FString::Printf(TEXT("%.1fs"),BestGhost.durationMilliseconds/1000.f),{810,166,150,30},gold,1.4f);
        }
        if(Game.phase==Phase::Run && Challenge.hasTarget()){
            card({810,140,150,60});
            centered(TEXT("TARGET"),{810,141,150,23},muted,1.05f);
            centered(FString::Printf(TEXT("%.1fs"),Challenge.targetMilliseconds/1000.f),{810,166,150,30},gold,1.4f);
        }
        button(LandscapeLayout::Rebuild,CreatorPlaytest && won?TEXT("EDIT MAP"):TEXT("REBUILD"),edge);
        button(LandscapeLayout::Retry,Challenge.active() && (won||lost)?TEXT("RESTART"):TEXT("RETRY"),edge);
        if(!won && !lost) button(LandscapeLayout::Pause,paused?TEXT("RESUME"):TEXT("PAUSE"),gold);
        if(!lost) button(LandscapeLayout::Action,won?(CreatorPlaytest?TEXT("EDIT MAP"):ChallengeFinished||ChallengeFailed?TEXT("MODES"):TEXT("NEXT MAZE")):paused?TEXT("RESUME"):TEXT("RECENTER"),mint,true,won || paused);
        if(won || paused || lost){
            card({173,92,454,216},true);
            const FString result=won?
                CreatorPlaytest?(Creator.certified?FString(TEXT("PLAYTEST VERIFIED")):FString(TEXT("CUSTOM RUN COMPLETE"))):
                ChallengeFailed?FString(TEXT("TARGET MISSED")):ChallengeFinished?FString(TEXT("CHALLENGE COMPLETE")):
                FString::Printf(TEXT("ESCAPED  /  %d STARS"),Game.health>=100?3:Game.health>=50?2:1):
                paused?FString(TEXT("PAUSED")):FString(TEXT("HEALTH DEPLETED"));
            centered(result,{173,99,454,48},cream,2.f);
            centered(FString::Printf(TEXT("%.1fs   |   %d points   |   %d cells"),Game.time,Rewards.score,Rewards.collected),{173,150,454,34},mint,1.4f);
            if(won){
                const unsigned mask=Rewards.medalMask(Game);
                centered(FString::Printf(TEXT("%s HEALTH     %s SPEED     %s CELLS"),
                    mask&1?TEXT("*"):TEXT("-"),mask&2?TEXT("*"):TEXT("-"),mask&4?TEXT("*"):TEXT("-")),{173,188,454,30},gold,1.15f);
                centered(CreatorPlaytest?TEXT("Return to editor and copy your certified code."):
                    ChallengeFailed?TEXT("Try again to beat the shared target."):
                    FString::Printf(TEXT("+%d CREDITS   /   %s"),LastCredits,PersonalBest?TEXT("PERSONAL BEST"):TEXT("CLEAR")),{173,227,454,30},cream,1.25f);
                centered(SaveFailed||ExtraSaveFailed?TEXT("SAVE RETRY PENDING"):TEXT("Replay to master all three goals"),{173,262,454,29},muted,1.1f);
            } else if(lost){
                const int culprit=Game.lastDamageTower;
                centered(culprit>=0 && culprit<stage.count?FString::Printf(TEXT("Caught by %s"),names[int(Game.type(culprit))]):FString(TEXT("You ran out of health")),
                    {173,202,454,34},gold,1.4f);
                centered(TEXT("Retry instantly, or rebuild your light placement."),{173,246,454,42},cream,1.15f);
            } else centered(TEXT("Resume when you're ready."),{173,210,454,38},cream,1.25f);
        }

    }
    if(GearDrag.active && GearDrag.moving){
        const Point center=BoardMap::toView(GearDrag.valid?GearDrag.candidate.center():GearDrag.cursor);
        const Point axis=GearDrag.valid?GearDrag.candidate.axis():Point{1,0};
        const float heading=std::atan2(axis.y,axis.x)*180.f/Pi;
        const C mark=GearDrag.valid?mint:hot;
        if(GearDrag.valid && GearDrag.jump){
            // A temporary maximum-reach guide makes the longer ramp launch
            // legible without adding any permanent placement sockets.
            for(float sign:{-1.f,1.f}){
                const Point dir=axis*sign;
                const float reach=Game.rampReach(GearDrag.candidate,dir,Game.rampMaxReach())*mapScale;
                for(float dist=22*mapScale;dist<reach-3;dist+=10){
                    line(center+dir*dist,center+dir*std::min(dist+5.f,reach),C(.32,.68,.58),1.4f);
                }
                circle(center+dir*reach,4.2f,mint);
            }
        }
        const C ghostTint=GearDrag.valid?C(1,1,1,.70f):C(1,.34f,.30f,.70f);
        if(!equipment(GearDrag.jump?6:7,center,75.f*mapScale,heading+(GearDrag.jump && !GearArt?29.f:0.f),ghostTint))
            crossingArt(center,axis,GearDrag.jump,mapScale);
        circle(center,25*mapScale,mark);
    }
    if(Drag.moving){
        if(Drag.target>=0){
            const Point snapped=BoardMap::toView(stage.pads[Drag.target]);
            circle(snapped,25*mapScale,mint);
            circle(snapped,29*mapScale,mint);
            const Point finger=BoardMap::toView(Drag.cursor);
            if((finger-snapped).length()>29*mapScale){
                const Point dir=(finger-snapped)*(1/(finger-snapped).length());
                line(snapped+dir*(29*mapScale),finger,mint,1.4f);
            }
        } else {
            Point ghost=BoardMap::toView(Drag.cursor);
            disc(ghost,20*mapScale,ink); circle(ghost,21*mapScale,gold);
            towerIcon(Drag.tower,ghost,53*mapScale,C(1,1,1,.85f));
        }
    }
}

