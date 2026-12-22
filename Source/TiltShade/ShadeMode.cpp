#include "ShadeMode.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Canvas.h"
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

namespace { constexpr Shade::Box PlayButton{-125,91,250,76}; }

void AShadeHUD::LoadStock()
{
    TArray<uint8> bytes;
    if(UGameplayStatics::LoadDataFromSlot(bytes,TEXT("TiltShadeSupplies"),0)
        && bytes.Num()==6 && bytes[0]==1 && bytes[5]<=1){
        int ramps=bytes[1]+256*bytes[2], pipes=bytes[3]+256*bytes[4];
        if(ramps<=999 && pipes<=999) Stock={ramps,pipes,bytes[5]!=0};
    }
    ChooseRamp=Stock.ramps>0;
}

void AShadeHUD::SaveStock()
{
    TArray<uint8> bytes={1,uint8(Stock.ramps),uint8(Stock.ramps>>8),
        uint8(Stock.pipes),uint8(Stock.pipes>>8),uint8(Stock.nextRamp)};
    SaveFailed=!UGameplayStatics::SaveDataToSlot(bytes,TEXT("TiltShadeSupplies"),0);
}

void AShadeHUD::DrawTitleScreen()
{
    const float w=Canvas->SizeX, h=Canvas->SizeY;
    const float unit=FMath::Min(w/900.f,h/540.f);
    const float cx=w*.5f, cy=h*.5f;
    const FLinearColor night(.006f,.012f,.022f), cream(1,.87f,.58f), amber(1,.48f,.045f);
    DrawRect(night,0,0,w,h);
    if(TitleStreet){
        const float cover=FMath::Max(w/TitleStreet->GetSizeX(),h/TitleStreet->GetSizeY());
        const float tw=TitleStreet->GetSizeX()*cover, th=TitleStreet->GetSizeY()*cover;
        DrawTexture(TitleStreet.Get(),cx-tw*.5f,cy-th*.5f,tw,th,0,0,1,1);
        DrawRect(FLinearColor(.004f,.009f,.018f,.65f),0,0,w,h);
    }
    auto centered=[&](const FString& text,float y,float span,float height,FLinearColor color){
        float widthPx=0,heightPx=0;
        GetTextSize(text,widthPx,heightPx,nullptr,1.f);
        if(widthPx<=0 || heightPx<=0) return;
        const float scale=unit*FMath::Min(span/widthPx,height/heightPx);
        DrawText(text,color,cx-widthPx*scale*.5f,cy+y*unit-heightPx*scale*.5f,nullptr,scale);
    };
    centered(TEXT("E A S T   1 4 T H   S T     /     N Y C     1 9 7 6"),-136,390,21,cream);
    for(int stripe=0;stripe<3;stripe++){
        const FLinearColor paint[]={amber,FLinearColor(.93f,.19f,.03f),FLinearColor(.52f,.05f,.02f)};
        DrawRect(paint[stripe],cx-292*unit,cy+(1+6*stripe)*unit,584*unit,5*unit);
    }
    centered(TEXT("TILTSHADE"),-61,590,112,night);
    centered(TEXT("TILTSHADE"),-67,590,112,cream);
    centered(TEXT("Place the lights. Escape through the shadows."),49,490,25,FLinearColor::White);
    DrawRect(night,cx-125*unit,cy+97*unit,250*unit,76*unit);
    DrawRect(amber,cx+PlayButton.x*unit,cy+PlayButton.y*unit,PlayButton.w*unit,PlayButton.h*unit);
    centered(TEXT("Play"),129,150,43,night);
    centered(TEXT("CAMPAIGN    /    60 MAZES"),198,280,19,cream);
}

void AShadeHUD::DrawHUD()
{
    Super::DrawHUD();
    using namespace Shade;
    if(!Canvas || !PlayerOwner) return;
    auto& pc=*PlayerOwner;
    pc.bShowMouseCursor=true;
    if(!TriedStreet){
        TriedStreet=true;
        LoadStock();
        TitleStreet=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/Title.png"));
        LighthouseIcons=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/LighthouseIcons.png"));
        Street=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/East14.png"));
    }
    // Street plate spans (-100,-200) to (900,470) in board coordinates.
    float s=FMath::Min(Canvas->SizeX/870.f,Canvas->SizeY/670.f);
    if(s<=0) return;
    float ox=Canvas->SizeX*.5f-400*s, oy=Canvas->SizeY*.5f-135*s;
    float x=0,y=0;
    bool down=false;
    pc.GetInputTouchState(ETouchIndex::Touch1,x,y,down);
    const bool touch=down;
    const bool mouseValid=!touch && pc.GetMousePosition(x,y);
    if(mouseValid) down=pc.IsInputKeyDown(EKeys::LeftMouseButton);
    if(ShowingTitle){
        DrawTitleScreen();
        const float unit=FMath::Min(Canvas->SizeX/900.f,Canvas->SizeY/540.f);
        const Point pointer{(x-Canvas->SizeX*.5f)/unit,(y-Canvas->SizeY*.5f)/unit};
        if((down && !Held && PlayButton.contains(pointer)) || pc.WasInputKeyJustPressed(EKeys::Enter)){
            Game=Maze{};
            ShowingTitle=false;
            TitleStreet=nullptr;
        }
        // Consume this press until release so it cannot place a tower.
        Held=down;
        return;
    }
    Point tap{(x-ox)/s,(y-oy)/s};
    auto changeLevel=[&](int delta){
        int index=(Game.level+delta+LevelCount)%LevelCount;
        Game=Maze{};
        Game.level=index;
        Game.reset(false);
        Calibrated=false;
    };

    if(down && !Held) {
        if(Game.phase==Phase::Build) {
            if(tap.y< -140 && tap.x<220) changeLevel(tap.x<110?-1:1);
            if(tap.y< -140 && tap.x>=220 && tap.x<440) changeLevel(10-Game.level%10);
            // A wall socket and a tower pad can be just 50 units apart.
            float nearest=36;
            int pad=-1, site=-1;
            for(int i=0;i<Game.board().count+4;i++){
                float distance=(tap-Game.board().pads[i]).length();
                if(distance<nearest) { nearest=distance; pad=i; }
            }
            for(int i=0;i<4;i++){
                float distance=(tap-Game.board().sites[i].center()).length();
                if(distance<nearest) { nearest=distance; site=i; }
            }
            if(tap.y>=-139 && tap.y<=-84 && tap.x>=405 && tap.x<805)
                ChooseRamp=tap.x<605;
            if(site>=0){
                if(site==Game.ramp) Game.ramp=-1;
                else if(site==Game.pipe) Game.pipe=-1;
                else {
                    Game.equip(site,ChooseRamp,Stock);
                    if(Game.ramp>=0 && Game.pipe<0 && Stock.pipes) ChooseRamp=false;
                    else if(Game.pipe>=0 && Game.ramp<0 && Stock.ramps) ChooseRamp=true;
                }
            }
            else if(pad>=0){
                for(int k=0;k<Game.board().count;k++)
                    if(Game.pad[k]==pad) Drag.begin(Game,k,tap,false);
                if(Drag.tower<0) Game.place(pad);
            }
            if(tap.y>405 && tap.x>=0 && tap.x<600) Drag.begin(Game,int(tap.x*Game.board().count/600),tap,true);
            DragTouch=touch;
            if(tap.y>405 && tap.x>=600 && Game.ready()) { Game.reset(true); Calibrated=false; }
        } else if(tap.y< -140 && Game.phase==Phase::Run) {
            Game.phase=Phase::Paused;
        } else if(tap.y>405) {
            if(tap.x<250) Game.reset(false);
            else if(tap.x>550) { Game.reset(true); Calibrated=false; }
            else if(Game.phase==Phase::Won) changeLevel(1);
            else {
                if(Game.phase==Phase::Paused) Game.phase=Phase::Run;
                Calibrated=false;
            }
        }
    }
    if(Drag.tower>=0){
        // Touch release has no reliable coordinates. Retain its last contact.
        if(DragTouch && !touch) Drag.release(Game);
        else if(!DragTouch && !mouseValid) Drag=TowerDrag{};
        else {
            Drag.update(Game,tap);
            if(!down) Drag.release(Game);
        }
    }
    Held=down;
    const auto& stage=Game.board();
    float slot=600.f/stage.count;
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
    const bool wasRunning=Game.phase==Phase::Run;
    for(int i=0;i<count;i++) Game.step(input,dt/count);
    if(wasRunning && Game.phase==Phase::Won){
        Stock.finish(Game.usedRamp,Game.usedPipe);
        if(!Stock.ramps) Game.ramp=-1;
        if(!Stock.pipes) Game.pipe=-1;
        ChooseRamp=Stock.ramps>0;
        SaveStock();
    }

    using C=FLinearColor;
    C ink(.005,.012,.028),sea(.013,.035,.07),mint(.15,1,.76),gold(1,.58,.12),slate(.09,.18,.28);
    auto box=[&](Box b,C c){ DrawRect(c,ox+b.x*s,oy+b.y*s,b.w*s,b.h*s); };
    auto line=[&](Point a,Point b,C c,float w){
        DrawLine(ox+a.x*s,oy+a.y*s,ox+b.x*s,oy+b.y*s,c,w*s);
    };
    auto label=[&](FString t,float a,float b,C c){
        DrawText(t,c,ox+a*s,oy+b*s,nullptr,1.25f*s);
    };
    auto circle=[&](Point p,float r,C c){
        for(int i=0;i<32;i++){
            float a=i*Pi/16,b=(i+1)*Pi/16;
            line(p+Point{std::cos(a),std::sin(a)}*r,p+Point{std::cos(b),std::sin(b)}*r,c,2);
        }
    };
    DrawRect(ink,0,0,Canvas->SizeX,Canvas->SizeY);
    if(Street){
        DrawTexture(Street.Get(),ox-100*s,oy-200*s,1000*s,670*s,0,0,1,1);
        box({0,0,800,400},C(.006,.01,.018,.32));
    } else box({0,0,800,400},sea);
    box({-100,-200,1000,42},ink);
    box({-100,-158,1000,2},gold);
    box({-100,405,1000,65},ink);
    box({-100,405,1000,2},gold);
    for(float edge:{0.f,400.f}) line({0,edge},{800,edge},gold,2);
    for(float edge:{0.f,800.f}) line({edge,0},{edge,400},gold,2);
    Maze preview=Game;
    if(Drag.moving) preview.pad[Drag.tower]=Drag.target;
    for(int i=0;i<stage.count+4;i++) circle(stage.pads[i],17,C(.53,.58,.53));
    for(int k=0;k<stage.count;k++) if(preview.pad[k]>=0 && Game.lit(k)) {
        Point p=stage.pads[preview.pad[k]];
        int rays=int(Game.width(k)*Game.range(k)/2);
        int beams=Game.type(k)==Tower::Twins?2:1;
        for(int beam=0;beam<beams;beam++) for(int j=0;j<=rays;j++){
            float a=Game.angle(k)+beam*Pi+Game.width(k)*(float(j)/rays-.5f);
            Point d{std::cos(a),std::sin(a)};
            line(p,p+d*preview.reach(k,d),C(.42,.19,.035),2.4f);
        }
    }
    for(Box b:Levels[Game.level].walls) if(b.w) {
        // Concrete road barriers with alternating reflective paint.
        box({b.x+3,b.y+4,b.w,b.h},C(.006,.004,.003,.65));
        box(b,C(.23,.19,.15));
        box({b.x+2,b.y+2,b.w-4,b.h-5},C(.50,.42,.31));
        for(int j=0;j<5;j++){
            float a=j*20.f+4;
            Box stripe=b.w>b.h?Box{b.x+a,b.y+4,11,6}:Box{b.x+4,b.y+a,6,11};
            box(stripe,j%2?ink:C(.95,.23,.035));
        }
    }
    bool build=Game.phase==Phase::Build;
    C cyan(.08,.65,1);
    for(int i=0;i<4;i++){
        Point center=stage.sites[i].center(), axis=stage.sites[i].axis();
        Point side{-axis.y,axis.x};
        if(i!=Game.ramp && i!=Game.pipe){
            line(center-axis*25,center+axis*25,slate,25);
            line(center-axis*25,center+axis*25,ink,19);
            if(build){
                box({center.x-14,center.y-14,28,28},ink);
                line(center-axis*9,center+axis*9,mint,3);
                line(center-side*9,center+side*9,mint,3);
            }
            continue;
        }
        bool jump=i==Game.ramp;
        line(center-axis*25,center+axis*25,jump?gold:cyan,31);
        line(center-axis*25,center+axis*25,ink,25);
        for(float sign:{-1.f,1.f}){
            Point edge=center+axis*(sign*19);
            line(edge-side*13,edge+side*13,jump?gold:cyan,4);
        }
        label(jump?TEXT("R"):TEXT("P"),center.x-6,center.y-10,jump?gold:cyan);
    }
    circle(Goal,26,mint);
    label(TEXT("EXIT"),716,50,mint);
    const TCHAR* names[]={TEXT("Sentinel"),TEXT("Watchman"),TEXT("Beacon"),
                          TEXT("Floodlight"),TEXT("Twins"),TEXT("Strobe")};
    const TCHAR* symbols[]={TEXT("S"),TEXT("W"),TEXT("B"),TEXT("F"),TEXT("T"),TEXT("St")};
    for(int k=0;k<stage.count;k++) if(preview.pad[k]>=0){
        Point p=stage.pads[preview.pad[k]];
        box({p.x-12,p.y-12,24,24},ink);
        circle(p,16,Game.lit(k)?gold:slate);
        if(Game.phase==Phase::Build && Game.selected==k) circle(p,21,mint);
        label(symbols[int(Game.type(k))],p.x-6,p.y-10,C::White);
    }
    C marble=Game.damage()>0?C::Red:C::White;
    float lift=Game.airborne()?std::sin(Game.progress*Pi):0.f;
    if(Game.airborne()) circle(Game.ball,9,ink);
    if(Game.sheltered()) circle(Game.ball,9,cyan);
    else for(int i=1;i<=10+4*lift;i++) circle(Game.ball-Point{0,12*lift},i,marble);

    if(build){
        label(FString::Printf(TEXT("<    %02d / 60    >"),Game.level+1),23,-188,mint);
        label(FString(UTF8_TO_TCHAR(stage.name)),225,-188,gold);
        label(TEXT("Tap + to equip. Tap R/P to undo"),445,-188,C::White);
        box({0,-139,800,55},ink);
        label(FString::Printf(TEXT("Lights   %d / %d placed"),stage.count-Game.remaining(),stage.count),14,-123,mint);
        for(int j=0;j<2;j++){
            bool jump=j==0;
            int units=jump?Stock.ramps:Stock.pipes;
            bool equipped=(jump?Game.ramp:Game.pipe)>=0;
            float left=405.f+200*j;
            box({left,-136,192,49},ChooseRamp==jump?slate:ink);
            label(FString::Printf(TEXT("%s  x%d%s"),jump?TEXT("Ramp"):TEXT("Pipe"),units,
                equipped?TEXT("  ON"):TEXT("")),left+9,-123,units?(jump?gold:cyan):C::White);
        }

        // Keep full-width touch targets even when six towers share the tray.
        for(int i=0;i<stage.count;i++){
            float left=slot*i, center=left+(slot-4)*.5f;
            bool selected=Game.selected==i;
            box({left,409,slot-4,58},selected?mint:slate);
            if(Game.pad[i]>=0) box({left,464,slot-4,3},gold);
            if(LighthouseIcons){
                int frame=Game.iconFrame(i);
                const float iconDegrees=Game.iconRotation(i);
                DrawTexture(LighthouseIcons.Get(),ox+(center-19)*s,oy+409*s,38*s,38*s,
                    (frame%16)/16.f,(frame/16)/32.f,1.f/16,1.f/32,C::White,
                    BLEND_Translucent,1.f,false,iconDegrees,FVector2D(.5,.5));
            }
            label(Game.pad[i]>=0?TEXT("0"):TEXT("1"),left+5,414,selected?ink:C::White);
            FString name=names[int(Game.type(i))];
            float w=0,h=0;
            GetTextSize(name,w,h,nullptr,1.f);
            float scale=s*FMath::Min(1.15f,FMath::Min((slot-10)/FMath::Max(w,1.f),16/FMath::Max(h,1.f)));
            DrawText(name,selected?ink:C::White,ox+center*s-w*scale*.5f,
                     oy+(LighthouseIcons?455:437)*s-h*scale*.5f,nullptr,scale);
        }
        label(Game.ready()?FString(TEXT("PLAY  >")):FString::Printf(TEXT("%d lights left"),Game.remaining()),620,425,gold);
    } else {
        bool won=Game.phase==Phase::Won;
        bool paused=Game.phase==Phase::Paused;
        label(FString::Printf(TEXT("TILTSHADE   /   %02d"),Game.level+1),0,-188,mint);
        label(won?TEXT("ESCAPED"):Game.phase==Phase::Lost?TEXT("EXTINGUISHED"):
              paused?TEXT("PAUSED"):TEXT("Pause  II"),235,-188,C::White);
        label(FString::Printf(TEXT("%d HP"),FMath::CeilToInt(Game.health)),415,-188,marble);
        box({520,-184,280,14},slate);
        box({520,-184,Game.health*2.8f,14},marble);
        if(won || paused || Game.phase==Phase::Lost){
            box({220,150,360,100},ink);
            FString result=won?FString::Printf(TEXT("Escaped   /   %d stars"),Game.health>=100?3:Game.health>=50?2:1):
                paused?TEXT("Paused"):TEXT("Health depleted");
            label(result,286,174,gold);
            label(FString::Printf(TEXT("%.1f seconds"),Game.time),329,208,mint);
            if(won){
                box({170,250,460,45},ink);
                label(SaveFailed?FString(TEXT("Inventory save failed")):
                    FString::Printf(TEXT("+1 %s   |   Ramps %d   Pipes %d"),
                        Stock.nextRamp?TEXT("pipe"):TEXT("ramp"),Stock.ramps,Stock.pipes),195,260,gold);
            }
        }
        label(TEXT("Rebuild"),12,425,mint);
        if(Game.phase!=Phase::Lost)
            label(won?(Game.level==LevelCount-1?TEXT("First maze"):TEXT("Next maze")):
                  paused?TEXT("Resume"):TEXT("Recenter"),350,425,mint);
        label(TEXT("Retry"),700,425,mint);
    }
    if(Drag.moving){
        if(Drag.target>=0) circle(stage.pads[Drag.target],25,mint);
        else {
            Point ghost=Drag.cursor;
            box({ghost.x-15,ghost.y-15,30,30},ink);
            circle(ghost,19,gold);
            label(symbols[int(Game.type(Drag.tower))],ghost.x-6,ghost.y-10,C::White);
        }
    }
}
