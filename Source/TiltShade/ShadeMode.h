#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "TowerDrag.h"
#include "AddonDrag.h"
#include "CampaignProgress.h"
#include "RunClock.h"
#include "RunRewards.h"
#include "ExpansionProgress.h"
#include "ChallengeModes.h"
#include "LevelCreator.h"
#include "CommunityBoard.h"
#include "ShadeMode.generated.h"

UCLASS()
class AShadeMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AShadeMode();
};

UCLASS()
class AShadeHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
private:
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> Street;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> LighthouseIcons;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> TitleStreet;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> EquipmentArt;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> NeedleArt;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> ChapterArt;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> WhiteArt;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> WallArt;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> FloorArt;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> SlateArt;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> MetalArt;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> LighthouseArt;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> ExpansionTowerArt;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> GearArt;
    bool ShowingTitle=true,ShowingChapters=false;
    bool TriedStreet=false,LoadedBoardArt=false;
    void DrawTitleScreen();
    Shade::Maze Game;
    Shade::CampaignProgress Stock;
    Shade::RunRewards Rewards;
    Shade::ExpansionProgress Extra;
    Shade::ChallengeSession Challenge;
    Shade::GhostTrack Recording,BestGhost;
    Shade::LevelCreator Creator;
    Shade::CommunityBoard Community;
    Shade::CompetitionReceipt LastReceipt;
    int ExtraScreen=0; // 1 modes, 2 workshop, 3 community
    int CreatorTool=0, CreatorPad=0;
    int64 ChallengePeriod=0;
    int ChallengeScore=0, LastCredits=0;
    bool EditingMap=false, CreatorPlaytest=false, PreviewFrozen=false;
    bool ChallengeFinished=false, ChallengeFailed=false, GearPage=false, PlacingRebound=false, BlackoutArmed=false;
    bool ExtraSaveFailed=false, HasReceipt=false, HasCreatorDraft=false;
    FString Notice;
    std::string LastRouteCode,LastCreatorDraft;
    void LoadExtra();
    void SaveExtra();
    void LoadGhost();
    void SaveGhost();
    void ConfigureBoard(bool special=false);
    void LoadCreator();
    void SaveCreator();
    void LoadCommunity();
    void SaveCommunity();
    void RestoreCampaign();
    bool CampaignPlaying() const;
    void BeginChallenge(Shade::ChallengeKind mode,int64 now);
    void EnterCreator(bool reset);
    void FinishRun(int64 now);

    Shade::RunClock Clock;
    Shade::TiltInput Motion;
    int LastReward=0;
    int64 LastSupplyRefresh=0,LastSaveAttempt=0;
    bool PersonalBest=false;
    bool SaveFailed=false;
    void LoadStock();
    void SaveStock();
    Shade::TowerDrag Drag;
    Shade::AddonDrag GearDrag;
    bool DragTouch=false,GearDragTouch=false;
    bool Held=false,TouchWasDown=false,SuppressMouse=false;
    int LastWidth=0,LastHeight=0;
    double LastFrameSeconds=0;
};

