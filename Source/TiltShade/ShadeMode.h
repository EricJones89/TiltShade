#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "TowerDrag.h"
#include "AddonDrag.h"
#include "CampaignProgress.h"
#include "RunClock.h"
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
    TObjectPtr<UTexture2D> GearArt;
    bool ShowingTitle=true,ShowingChapters=false;
    bool TriedStreet=false,LoadedBoardArt=false;
    void DrawTitleScreen();
    Shade::Maze Game;
    Shade::CampaignProgress Stock;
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

