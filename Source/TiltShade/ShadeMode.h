#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "Maze.h"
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
    bool TriedStreet=false;
    Shade::Maze Game;
    bool Held=false, Calibrated=false;
    FVector Neutral=FVector::ZeroVector;
};
