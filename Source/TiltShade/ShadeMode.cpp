#include "ShadeMode.h"
#include "Engine/Canvas.h"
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

void AShadeHUD::DrawHUD()
{
    Super::DrawHUD();
    using namespace Shade;
    if(!Canvas || !PlayerOwner) return;
    auto& pc=*PlayerOwner;
    pc.bShowMouseCursor=true;
    float s=FMath::Min(Canvas->SizeX/850.f,Canvas->SizeY/544.f);
    if(s<=0) return;
    float ox=Canvas->SizeX*.5f-400*s, oy=Canvas->SizeY*.5f-200*s;
    float x=0,y=0;
    bool down=false;
    pc.GetInputTouchState(ETouchIndex::Touch1,x,y,down);
    if(!down) down=pc.IsInputKeyDown(EKeys::LeftMouseButton) && pc.GetMousePosition(x,y);
    Point tap{(x-ox)/s,(y-oy)/s};
    if(down && !Held) {
        if(Game.phase==Phase::Build) {
            for(int i=0;i<7;i++) if((tap-Pads[i]).length()<36) Game.place(i);
            if(tap.y>405 && tap.x>=0 && tap.x<540) Game.selected=int(tap.x/180);
            if(tap.y>405 && tap.x>=550 && Game.ready()) { Game.reset(true); Calibrated=false; }
        } else if(tap.y>405) {
            if(tap.x<250) Game.reset(false);
            else if(tap.x>550) { Game.reset(true); Calibrated=false; }
            else Calibrated=false;
        }
    }
    Held=down;
    FVector tilt,rotation,gravity,acceleration;
    pc.GetInputMotionState(tilt,rotation,gravity,acceleration);
    if(!Calibrated && !gravity.IsNearlyZero()) { Neutral=gravity; Calibrated=true; }
    Point input{};
    if(Calibrated && !gravity.IsNearlyZero())
        input={float((gravity.X-Neutral.X)*4),float((Neutral.Y-gravity.Y)*4)};
    auto key=[&](FKey k){return pc.IsInputKeyDown(k)?1.f:0.f;};
    input.x+=key(EKeys::Right)-key(EKeys::Left);
    input.y+=key(EKeys::Down)-key(EKeys::Up);
    input=input*(1/std::max(1.f,input.length()));
    float dt=FMath::Min(.1f,GetWorld()->GetDeltaSeconds());
    int count=FMath::Max(1,FMath::CeilToInt(dt*120));
    for(int i=0;i<count;i++) Game.step(input,dt/count);

    using C=FLinearColor;
    C ink(.005,.012,.028),sea(.013,.035,.07),mint(.15,1,.76),gold(1,.58,.12),slate(.09,.18,.28);
    auto box=[&](Box b,C c){ DrawRect(c,ox+b.x*s,oy+b.y*s,b.w*s,b.h*s); };
    auto line=[&](Point a,Point b,C c,float w){
        DrawLine(ox+a.x*s,oy+a.y*s,ox+b.x*s,oy+b.y*s,c,w*s);
    };
    auto label=[&](FString t,float a,float b,C c){
        DrawText(t,c,ox+a*s,oy+b*s,nullptr,1.35f*s);
    };
    auto circle=[&](Point p,float r,C c){
        for(int i=0;i<32;i++){
            float a=i*Pi/16,b=(i+1)*Pi/16;
            line(p+Point{std::cos(a),std::sin(a)}*r,p+Point{std::cos(b),std::sin(b)}*r,c,2);
        }
    };
    DrawRect(ink,0,0,Canvas->SizeX,Canvas->SizeY);
    box({0,0,800,400},sea);
    for(int i=0;i<7;i++) circle(Pads[i],17,slate);
    for(int k=0;k<3;k++) if(Game.pad[k]>=0) {
        Point p=Pads[Game.pad[k]];
        int rays=int(Game.width(k)*Game.range(k)/2);
        for(int j=0;j<=rays;j++){
            float a=Game.angle(k)+Game.width(k)*(float(j)/rays-.5f);
            Point d{std::cos(a),std::sin(a)};
            line(p,p+d*Game.reach(k,d),C(.42,.19,.035),2.4f);
        }
    }
    for(Box b:Walls) { box(b,slate); box({b.x,b.y,3,b.h},C(.23,.38,.49)); }
    box(Pipe,ink);
    label(TEXT("PIPE"),468,187,mint);
    box(Ramp,slate);
    label(TEXT(">>>"),275,60,mint);
    circle(Goal,26,mint);
    label(TEXT("EXIT"),716,50,mint);
    for(int k=0;k<3;k++) if(Game.pad[k]>=0){
        Point p=Pads[Game.pad[k]];
        circle(p,14,gold);
        label(k==0?TEXT("S"):k==1?TEXT("W"):TEXT("B"),p.x-6,p.y-10,C::White);
    }
    C marble=Game.damage()>0?C::Red:C::White;
    for(int i=1;i<=10;i++) circle(Game.ball,i,marble);
    bool build=Game.phase==Phase::Build;
    label(TEXT("TILTSHADE"),0,-48,mint);
    if(build){
        label(TEXT("Tap a pad to place. Tap S to turn or W to reverse."),160,-48,C::White);
        const TCHAR* names[]={TEXT("Sentinel"),TEXT("Watchman"),TEXT("Beacon")};
        for(int i=0;i<3;i++){
            box({180.f*i,410,170,52},Game.selected==i?mint:slate);
            label(FString(names[i])+(Game.pad[i]>=0?TEXT(" +"):TEXT("")),180*i+14,425,Game.selected==i?ink:C::White);
        }
        label(Game.ready()?TEXT("PLAY  >"):TEXT("Place all three"),595,425,gold);
    } else {
        label(Game.phase==Phase::Won?TEXT("ESCAPED"):Game.phase==Phase::Lost?TEXT("EXTINGUISHED"):TEXT("Reach the green exit"),170,-48,C::White);
        box({520,-44,280,14},slate);
        box({520,-44,Game.health*2.8f,14},marble);
        label(TEXT("Rebuild"),12,425,mint);
        label(TEXT("Recenter"),350,425,mint);
        label(TEXT("Retry"),700,425,mint);
    }
}
