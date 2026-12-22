#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "TowerDrag.h"
#include "SupplyProgress.h"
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
    TObjectPtr<UTexture2D> ChapterArt;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> WhiteArt;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> WallArt;
    bool ShowingTitle=true;
    bool TriedStreet=false;
    void DrawTitleScreen();
    Shade::Maze Game;
    Shade::SupplyProgress Stock;
    int LastReward=0;
    int64 LastSupplyRefresh=0;
    bool ChooseRamp=true, SaveFailed=false;
    void LoadStock();
    void SaveStock();
    Shade::TowerDrag Drag;
    bool DragTouch=false;
    bool Held=false, Calibrated=false;
    FVector Neutral=FVector::ZeroVector;
};
