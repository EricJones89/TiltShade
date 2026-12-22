#include "ShadeMode.h"
#include "LandscapeLayout.h"
#include "Misc/DateTime.h"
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
    TArray<uint8> bytes;
    if(UGameplayStatics::LoadDataFromSlot(bytes,TEXT("TiltShadeSupplies"),0)){
        if((bytes.Num()==6 && bytes[0]==1) || (bytes.Num()==21 && bytes[0]==2)){
            const int ramps=bytes[1]+256*bytes[2],pipes=bytes[3]+256*bytes[4];
            if(ramps<=Shade::SupplyProgress::MaxStock && pipes<=Shade::SupplyProgress::MaxStock){
                Stock.ramps=ramps; Stock.pipes=pipes;
                if(bytes[0]==2){
                    uint64 timer=0,cleared=0;
                    for(int i=0;i<8;i++){
                        timer|=uint64(bytes[5+i])<<(8*i);
                        cleared|=uint64(bytes[13+i])<<(8*i);
                    }
                    if(timer<=253402300799ULL) Stock.refillAt=int64(timer);
                    Stock.cleared=cleared&((uint64(1)<<60)-1);
                }
            }
        }
    }
    ChooseRamp=Stock.ramps>0;
}

void AShadeHUD::SaveStock()
{
    TArray<uint8> bytes={2,uint8(Stock.ramps),uint8(Stock.ramps>>8),
        uint8(Stock.pipes),uint8(Stock.pipes>>8)};
    for(int i=0;i<8;i++) bytes.Add(uint8(uint64(Stock.refillAt)>>(8*i)));
    for(int i=0;i<8;i++) bytes.Add(uint8(Stock.cleared>>(8*i)));
    SaveFailed=!UGameplayStatics::SaveDataToSlot(bytes,TEXT("TiltShadeSupplies"),0);
}

void AShadeHUD::DrawTitleScreen()
{
    using namespace Shade;
    const float w=Canvas->SizeX,h=Canvas->SizeY;
    const TitleLayout title(w,h);
    const float unit=title.scale,cx=title.cx,cy=title.cy;
    if(unit<=0) return;
    const FLinearColor night(.006f,.012f,.022f), cream(.96f,.94f,.88f),
        muted(.68f,.72f,.74f),amber(1,.64f,.24f),mint(.22f,.95f,.70f);
    DrawRect(night,0,0,w,h);
    if(TitleStreet){
        const float cover=FMath::Max(w/TitleStreet->GetSizeX(),h/TitleStreet->GetSizeY());
        const float tw=TitleStreet->GetSizeX()*cover,th=TitleStreet->GetSizeY()*cover;
        DrawTexture(TitleStreet.Get(),cx-tw*.5f,cy-th*.5f,tw,th,0,0,1,1);
    }
    // Cinematic backdrop, one restrained focal panel and a single action.
    DrawRect(FLinearColor(.004f,.008f,.014f,.62f),0,0,w,h);
    auto fill=[&](Box b,FLinearColor color){
        const float left=FMath::RoundToFloat(cx+b.x*unit),top=FMath::RoundToFloat(cy+b.y*unit);
        const float right=FMath::RoundToFloat(cx+(b.x+b.w)*unit),bottom=FMath::RoundToFloat(cy+(b.y+b.h)*unit);
        if(right>left && bottom>top) DrawRect(color,left,top,right-left,bottom-top);
    };
    fill({-340,-202,680,394},FLinearColor(.012f,.020f,.030f,.76f));
    fill({-340,-202,680,1},FLinearColor(.35f,.40f,.44f,.6f));
    fill({-340,191,680,1},FLinearColor(.35f,.40f,.44f,.6f));
    auto centered=[&](const FString& text,float localY,float span,float height,FLinearColor color){
        float widthPx=0,heightPx=0;
        UFont* font=MenuFont();
        GetTextSize(text,widthPx,heightPx,font,1.f);
        if(widthPx<=0 || heightPx<=0) return;
        const float zoom=unit*FMath::Min(span/widthPx,height/heightPx);
        SharpText(Canvas,text,font,color,cx-widthPx*zoom*.5f,cy+localY*unit-heightPx*zoom*.5f,zoom,color.R>.15f);
    };
    centered(TEXT("NEW YORK  /  1976"),-157,360,24,amber);
    centered(TEXT("TILTSHADE"),-78,600,96,cream);
    fill({-70,-16,140,3},amber);
    centered(TEXT("Place the lights. Escape the shadows."),24,580,27,muted);
    const Box play=TitleLayout::Play;
    fill({play.x+3,play.y+4,play.w,play.h},night);
    fill(play,mint);
    fill({play.x+1,play.y+1,play.w-2,2},FLinearColor(.72f,1.f,.87f,.75f));
    centered(TEXT("PLAY CAMPAIGN"),play.y+play.h*.5f,play.w-26,34,night);
    int clearedCount=0;
    for(int levelIndex=0;levelIndex<LevelCount;levelIndex++) if(Stock.hasCleared(levelIndex)) ++clearedCount;
    centered(FString::Printf(TEXT("6 CHAPTERS  /  %d OF %d MAZES CLEARED"),clearedCount,LevelCount),
        170,550,20,muted);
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
        EquipmentArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/Equipment.png"));
        ChapterArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/Chapters.jpg"));
        WhiteArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/White.png"));
        for(UTexture2D* texture:{EquipmentArt.Get(),ChapterArt.Get(),TitleStreet.Get(),Street.Get(),LighthouseIcons.Get()}){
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
    float pointerX=0,pointerY=0;
    bool down=false;
    pc.GetInputTouchState(ETouchIndex::Touch1,pointerX,pointerY,down);
    const bool touch=down;
    const bool mouseValid=!touch && pc.GetMousePosition(pointerX,pointerY);
    if(mouseValid) down=pc.IsInputKeyDown(EKeys::LeftMouseButton);
    if(ShowingTitle){
        DrawTitleScreen();
        const TitleLayout title(Canvas->SizeX,Canvas->SizeY);
        const Point pointer=title.local({pointerX,pointerY});
        if((down && !Held && TitleLayout::Play.contains(pointer)) || pc.WasInputKeyJustPressed(EKeys::Enter)){
            Game=Maze{};
            ShowingTitle=false;
            TitleStreet=nullptr;
        }
        // Consume this press until release so it cannot place a tower.
        Held=down;
        return;
    }
    Point tap=layout.board({pointerX,pointerY});
    auto changeLevel=[&](int delta){
        int index=(Game.level+delta+LevelCount)%LevelCount;
        Game=Maze{};
        Game.level=index;
        Game.reset(false);
        Calibrated=false;
    };

    if(down && !Held) {
        if(Game.phase==Phase::Build) {
            if(LandscapeLayout::Previous.contains(tap)) changeLevel(-1);
            else if(LandscapeLayout::Next.contains(tap)) changeLevel(1);
            else if(LandscapeLayout::Chapter.contains(tap)) changeLevel(10-Game.level%10);
            else if(LandscapeLayout::Ramp.contains(tap)) ChooseRamp=true;
            else if(LandscapeLayout::Pipe.contains(tap)) ChooseRamp=false;
            else if(LandscapeLayout::Play.contains(tap) && Game.ready()) {
                Game.reset(true); Calibrated=false;
            } else {
                bool trayHit=false;
                for(int k=0;k<Game.board().count;k++)
                    if(LandscapeLayout::tower(Game.board().count,k).contains(tap)){
                        Drag.begin(Game,k,tap,true); DragTouch=touch; trayHit=true; break;
                    }
                if(!trayHit && Box{0,0,800,400}.contains(tap)){
                    // Prefer the closest of competing sockets and pads.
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
                    if(site>=0){
                        if(site==Game.ramp) Game.ramp=-1;
                        else if(site==Game.pipe) Game.pipe=-1;
                        else {
                            Game.equip(site,ChooseRamp,Supplies{Stock.ramps,Stock.pipes,true});
                            if(Game.ramp>=0 && Game.pipe<0 && Stock.pipes) ChooseRamp=false;
                            else if(Game.pipe>=0 && Game.ramp<0 && Stock.ramps) ChooseRamp=true;
                        }
                    } else if(pad>=0){
                        for(int k=0;k<Game.board().count;k++)
                            if(Game.pad[k]==pad) Drag.begin(Game,k,tap,false);
                        if(Drag.tower<0) Game.place(pad);
                        DragTouch=touch;
                    }
                }
            }
        } else if(LandscapeLayout::Pause.contains(tap)){
            if(Game.phase==Phase::Run) Game.phase=Phase::Paused;
            else if(Game.phase==Phase::Paused) Game.phase=Phase::Run;
        } else if(LandscapeLayout::Rebuild.contains(tap)){
            Game.reset(false);
        } else if(LandscapeLayout::Retry.contains(tap)){
            Game.reset(true); Calibrated=false;
        } else if(LandscapeLayout::Action.contains(tap)){
            if(Game.phase==Phase::Won) changeLevel(1);
            else if(Game.phase==Phase::Paused) { Game.phase=Phase::Run; Calibrated=false; }
            else if(Game.phase==Phase::Run) Calibrated=false;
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
        LastReward=Stock.hasCleared(Game.level)?0:((Game.level+1)%10==0?3:1);
        Stock.finish(Game.level,Game.usedRamp,Game.usedPipe,now);
        if(!Stock.ramps) Game.ramp=-1;
        if(!Stock.pipes) Game.pipe=-1;
        ChooseRamp=Stock.ramps>0;
        SaveStock();
    }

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
    const TCHAR* chapters[]={TEXT("BREAKWATER"),TEXT("GLASS SOUND"),TEXT("LANTERN KEYS"),
        TEXT("STORM COAST"),TEXT("MIDNIGHT STRAIT"),TEXT("ECLIPSE")};
    const C road[]={C(.048,.055,.056),C(.032,.067,.079),C(.08,.055,.04),
        C(.052,.063,.074),C(.024,.031,.06),C(.062,.031,.055)};
    const C trim[]={C(.55,.42,.26),C(.32,.62,.68),C(.80,.46,.19),
        C(.43,.56,.68),C(.39,.41,.68),C(.68,.34,.47)};
    const C concrete[]={C(.37,.35,.30),C(.34,.43,.44),C(.51,.38,.26),
        C(.34,.40,.45),C(.28,.32,.43),C(.44,.30,.38)};
    const int chapter=FMath::Clamp(Game.level/10,0,5);
    const C edge=trim[chapter], cream(1,.9,.72),panel(.027,.034,.041);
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
    const C muted(.63,.69,.73),surface(.038,.054,.071),steel(.17,.23,.29);
    auto card=[&](Box b,bool active=false,bool enabled=true){
        // Nearly flat steel panels with a single border and selective accent.
        box(b,active?gold:steel);
        box({b.x+1,b.y+1,b.w-2,b.h-2},enabled?surface:panel);
        if(active) box({b.x+1,b.y+1,3,b.h-2},gold);
    };
    auto button=[&](Box b,FString t,C color,bool enabled=true,bool primary=false){
        card(b,false,enabled);
        if(primary && enabled){
            box({b.x+2,b.y+2,b.w-4,b.h-4},color);
            box({b.x+3,b.y+3,b.w-6,1},C(1,1,1,.40f));
        }
        centered(t,b,primary && enabled?ink:enabled?cream:muted,1.65f);
    };
    auto header=[&](Box b,FString title,C color){
        box(b,panel);
        box({b.x,b.y+b.h-2,b.w,2},steel);
        centered(title,b,color,1.35f);
    };
    auto chip=[&](Box b,FString value,bool emphasized){
        box(b,emphasized?C(.09,.23,.21):C(.060,.079,.098));
        centered(value,b,emphasized?mint:muted,1.12f);
    };
    auto disc=[&](Point p,float r,C color){
        for(float dy=-r;dy<=r;dy+=1.4f){
            float half=std::sqrt(std::max(0.f,r*r-dy*dy));
            line({p.x-half,p.y+dy},{p.x+half,p.y+dy},color,1.5f);
        }
    };
    DrawRect(ink,0,0,Canvas->SizeX,Canvas->SizeY);
    if(ChapterArt){
        // Six padded, equally sized tiles: two columns, three rows.
        const float u=(chapter%2)*.5f,v=(chapter/2)*(1.f/3.f);
        const float du=1.f/ChapterArt->GetSizeX(),dv=1.f/ChapterArt->GetSizeY();
        DrawTexture(ChapterArt.Get(),ox-100*s,oy-72*s,1000*s,544*s,u+du,v+dv,.5f-2*du,1.f/3.f-2*dv);
        box({-176,-48,1152,448},C(.008,.010,.014,.22f));
    } else if(Street){
        DrawTexture(Street.Get(),ox-100*s,oy-200*s,1000*s,670*s,0,0,1,1,C::White);
        box({-176,-48,1152,448},C(edge.R*.35f,edge.G*.35f,edge.B*.35f,.15f));
        box({-176,-48,1152,448},C(.008,.01,.015,.28));
    }
    box({-5,-5,810,5},edge); box({-5,400,810,5},edge);
    box({-5,0,5,400},edge); box({800,0,5,400},edge);
    box({0,0,800,400},C(road[chapter].R,road[chapter].G,road[chapter].B,ChapterArt ? .61f : Street ? .80f : 1.f));
    // Small inlaid seams on the road. They are intentionally dim and never
    // encroach on UI or obscure the hazard overlay.
    for(int x=20;x<800;x+=80) line({float(x),0},{float(x),400},C(.018,.022,.025,.18),.7f);
    for(int y=40;y<400;y+=80) line({0,float(y)},{800,float(y)},C(.018,.022,.025,.18),.7f);
    // Chapter-specific perimeter treatment, preserving all collision geometry.
    for(int x=5;x<795;x+=25){
        if(chapter==0 || chapter==2 || chapter==5) box({float(x),-4,10,3},edge);
        else if(chapter==1 || chapter==3) box({float(x),402,16,2},edge);
        else box({float(x),-3,3,3},cream);
    }
    Maze preview=Game;
    if(Drag.moving) preview.pad[Drag.tower]=Drag.target;
    for(int i=0;i<stage.count+4;i++){
        Point p=stage.pads[i];
        disc(p,17,C(.035,.027,.022)); circle(p,17,edge);
        circle(p,13,C(.17,.16,.13)); 
        for(int b=0;b<4;b++){
            float a=b*Pi/2; disc(p+Point{std::cos(a),std::sin(a)}*15,1.6f,cream);
        }
    }
    // Canvas lines ignore alpha. Use a single translucent, vertex-colored
    // cone mesh instead. Ray endpoints stay clipped to actual collision walls.
    auto vertex=[&](Point p){return FVector2D(ox+p.x*s,oy+p.y*s);};
    auto tri=[&](TArray<FCanvasUVTri>& mesh,Point a,Point b,Point d,C ac,C bc,C dc){
        FCanvasUVTri t;
        t.V0_Pos=vertex(a); t.V1_Pos=vertex(b); t.V2_Pos=vertex(d);
        t.V0_UV=t.V1_UV=t.V2_UV=FVector2D(.5f,.5f);
        t.V0_Color=ac; t.V1_Color=bc; t.V2_Color=dc;
        mesh.Add(t);
    };
    for(int k=0;k<stage.count;k++) if(preview.pad[k]>=0 && Game.lit(k)){
        const Point origin=stage.pads[preview.pad[k]];
        const float spread=Game.width(k),maxRange=Game.range(k);
        const int rayCount=FMath::Clamp(FMath::CeilToInt(spread*85),24,360);
        const int beams=Game.type(k)==Tower::Twins?2:1;
        TArray<FCanvasUVTri> mesh;
        mesh.Reserve(rayCount*3*beams);
        const C light(1.f,.63f,.20f,.32f);
        auto tint=[&](float distance){
            return C(light.R,light.G,light.B,FMath::Lerp(.36f,.09f,FMath::Clamp(distance/maxRange,0.f,1.f)));
        };
        for(int beam=0;beam<beams;beam++){
            for(int ray=0;ray<rayCount;ray++){
                const float a=Game.angle(k)+beam*Pi+spread*(float(ray)/rayCount-.5f);
                const float nextA=a+spread/rayCount;
                const Point d0{std::cos(a),std::sin(a)},d1{std::cos(nextA),std::sin(nextA)};
                const float len0=preview.reach(k,d0),len1=preview.reach(k,d1);
                const Point mid0=origin+d0*(len0*.55f),mid1=origin+d1*(len1*.55f);
                const Point far0=origin+d0*len0,far1=origin+d1*len1;
                const C midTint0=tint(len0*.55f),midTint1=tint(len1*.55f);
                tri(mesh,origin,mid0,mid1,light,midTint0,midTint1);
                tri(mesh,mid0,far0,far1,midTint0,tint(len0),tint(len1));
                tri(mesh,mid0,far1,mid1,midTint0,tint(len1),midTint1);
            }
        }
        if(WhiteArt && WhiteArt->GetResource()){
            FCanvasTriangleItem item(mesh,WhiteArt->GetResource());
            item.BlendMode=SE_BLEND_Translucent;
            Canvas->DrawItem(item);
        } else Canvas->K2_DrawTriangle(nullptr,mesh);
    }
    for(Box b:Levels[Game.level].walls) if(b.w && b.h) {
        box({b.x+3,b.y+4,b.w,b.h},C(.003,.005,.007,.8));
        box(b,C(.10,.105,.11));
        box({b.x+1,b.y+1,std::max(0.f,b.w-2),std::max(0.f,b.h-2)},concrete[chapter]);
        box({b.x+1,b.y+1,std::max(0.f,b.w-2),1.8f},edge);
        box({b.x+1,b.y+b.h-3,std::max(0.f,b.w-2),2},slate);
        const bool horizontal=b.w>b.h;
        for(float a=12;a<(horizontal?b.w:b.h)-7;a+=24){
            if(horizontal) line({b.x+a,b.y+3},{b.x+a,b.y+b.h-3},C(.09,.10,.11),1.2f);
            else line({b.x+3,b.y+a},{b.x+b.w-3,b.y+a},C(.09,.10,.11),1.2f);
        }
    }
    bool build=Game.phase==Phase::Build;
    C cyan(.08,.65,1);
    auto equipment=[&](int index,Point center,float size,float degrees,C tint=C::White){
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
    for(int i=0;i<4;i++){
        Point center=stage.sites[i].center(),axis=stage.sites[i].axis(),side{-axis.y,axis.x};
        if(i!=Game.ramp && i!=Game.pipe){
            line(center-axis*25,center+axis*25,slate,25);
            line(center-axis*25,center+axis*25,ink,19);
            if(build){
                disc(center,14,ink); circle(center,14,mint);
                line(center-axis*8,center+axis*8,mint,2);
                line(center-side*8,center+side*8,mint,2);
            }
        } else {
            crossingArt(center,axis,i==Game.ramp);
            const float orientation=std::atan2(axis.y,axis.x)*180.f/Pi;
            equipment(i==Game.ramp?6:7,center,60.f,orientation+(i==Game.ramp?29.f:0.f));
            if(build) circle(center,18,i==Game.ramp?gold:cyan);
            if(i==Game.pipe && Game.pulling()){
                const float pulse=16.f+8.f*std::sin(Game.time*12);
                circle(center,pulse,cyan);
            }
        }
    }
    disc(Goal,24,C(.025,.19,.13));
    circle(Goal,25,mint); circle(Goal,19,mint);
    centered(TEXT("EXIT"),{Goal.x-25,Goal.y-11,50,22},cream,1.1f);
    const TCHAR* names[]={TEXT("Sentinel"),TEXT("Watchman"),TEXT("Beacon"),
                          TEXT("Floodlight"),TEXT("Twins"),TEXT("Strobe")};
    const TCHAR* symbols[]={TEXT("S"),TEXT("W"),TEXT("B"),TEXT("F"),TEXT("T"),TEXT("St")};
    auto towerIcon=[&](int k,Point p,float size,C tint=C::White,bool inventory=false){
        const Tower type=Game.type(k);
        const float heading=(type==Tower::Beacon || type==Tower::Strobe)?0.f:Game.angle(k)*180.f/Pi;
        C artTint=tint;
        if(!Game.lit(k)) artTint=C(tint.R*.52f,tint.G*.52f,tint.B*.52f,tint.A);
        // Inventory keeps the original animated coverage GIF/atlas preview;
        // the level and dragged object use the physical equipment sprite.
        if(!inventory && equipment(int(type),p,size,heading,artTint)) return;
        if(LighthouseIcons){
            const int frame=Game.iconFrame(k);
            DrawTexture(LighthouseIcons.Get(),ox+(p.x-size*.5f)*s,oy+(p.y-size*.5f)*s,
                size*s,size*s,(frame%16)/16.f,(frame/16)/32.f,1.f/16,1.f/32,
                tint,BLEND_Translucent,1.f,false,Game.iconRotation(k),FVector2D(.5,.5));
        } else if(!equipment(int(type),p,size,heading,artTint)) {
            disc(p,size*.40f,slate);
            circle(p,size*.40f,edge);
            centered(symbols[int(Game.type(k))],{p.x-size*.5f,p.y-size*.5f,size,size},cream,1.2f);
        }
    };
    for(int k=0;k<stage.count;k++) if(preview.pad[k]>=0){
        Point p=stage.pads[preview.pad[k]];
        disc(p+Point{2,3},21,ink);
        disc(p,17,C(.14,.11,.09));
        circle(p,17,Game.lit(k)?gold:edge);
        towerIcon(k,p,49);
        if(build && Game.selected==k) circle(p,21,mint);
    }
    const C hot(.98,.24,.12),silver(.78,.84,.90);
    const float lift=Game.airHeight();
    if(!Game.sheltered() || Game.pulling()){
        disc(Game.ball+Point{2,3},9+lift*.07f,C(.005,.008,.014,.85f));
        const Point marble=Game.ball-Point{0,lift};
        const float radius=10+lift*.045f;
        if(!equipment(8,marble,radius*2.28f,0.f,Game.damage()>0?C(1,.56f,.35f):C::White)){
            disc(marble,radius,Game.damage()>0?hot:C(.22,.29,.34));
            disc(marble-Point{1.7f,2.0f},radius*.76f,Game.damage()>0?C(1,.55,.27):silver);
            disc(marble-Point{3.5f,4.2f},radius*.31f,C::White);
            circle(marble,radius,C(.74,.80,.84));
        }
    } else {
        // A brief trace within the pipe rather than drawing through its shell.
        circle(Game.ball,5,C(.12,.63,.85,.6));
    }

    // Stage selection belongs to the board header, not to the equipment trays.
    if(build){
        button(LandscapeLayout::Previous,TEXT("<"),edge);
        button(LandscapeLayout::Next,TEXT(">"),edge);
    }
    header(LandscapeLayout::Chapter,FString(chapters[chapter]),gold);
    header(LandscapeLayout::Stage,FString::Printf(TEXT("%02d / 60   %s%s"),Game.level+1,
        UTF8_TO_TCHAR(stage.name),Stock.hasCleared(Game.level)?TEXT("  *"):TEXT("")),cream);
    if(build){
        header(LandscapeLayout::LightsHeader,FString::Printf(TEXT("LIGHTS  %d/%d"),
            stage.count-Game.remaining(),stage.count),mint);
        header(LandscapeLayout::SuppliesHeader,TEXT("SUPPLIES"),cream);
        // One continuous background per rail; the individual controls read
        // as a collection instead of separate decorative frames.
        box({-160,0,150,400},panel);
        box({810,0,150,400},panel);
        for(int i=0;i<stage.count;i++){
            const Box b=LandscapeLayout::tower(stage.count,i);
            const bool placed=Game.pad[i]>=0;
            card(b,Game.selected==i,!placed);
            const C previewTint=placed?C(.56,.56,.56,1):C::White;
            if(stage.count==4){
                // Four lights fit best as wide rows: animated preview at
                // left, name and stock/placement state at right.
                const float sz=std::min(68.f,b.h-14);
                towerIcon(i,{b.x+38,b.y+b.h*.5f},sz,previewTint,true);
                centered(names[int(Game.type(i))],{b.x+75,b.y+b.h*.5f-21,b.w-79,23},placed?muted:cream,1.15f);
                chip({b.x+79,b.y+b.h*.5f+5,b.w-86,20},placed?TEXT("PLACED"):TEXT("1"),!placed);
            } else {
                const float sz=std::min(b.w-12,b.h-44);
                towerIcon(i,{b.x+b.w*.5f,b.y+(b.h-26)*.5f+4},sz,previewTint,true);
                centered(names[int(Game.type(i))],{b.x+2,b.y+b.h-25,b.w-4,22},placed?muted:cream,1.1f);
                const float chipWidth=placed?std::min(64.f,b.w-12):27.f;
                chip({b.x+b.w-chipWidth-5,b.y+5,chipWidth,17},placed?TEXT("PLACED"):TEXT("1"),!placed);
            }
        }
        for(int j=0;j<2;j++){
            const bool jump=j==0;
            const int units=jump?Stock.ramps:Stock.pipes;
            const bool equipped=(jump?Game.ramp:Game.pipe)>=0;
            const Box b=jump?LandscapeLayout::Ramp:LandscapeLayout::Pipe;
            card(b,ChooseRamp==jump,units>0);
            const Point itemPosition{b.x+b.w*.5f,b.y+46};
            if(!equipment(jump?6:7,itemPosition,83,0.f)) crossingArt(itemPosition,{1,0},jump,1.5f);
            centered(jump?TEXT("Ramp"):TEXT("Pipe"),{b.x,b.y+78,b.w,25},units?cream:muted,1.45f);
            chip({b.x+b.w-35,b.y+5,30,19},FString::Printf(TEXT("%d"),units),units>0);
            if(equipped) chip({b.x+6,b.y+5,76,19},TEXT("EQUIPPED"),true);
        }
        const Box refill=LandscapeLayout::Refill;
        card(refill);
        if(Stock.needsRefill()){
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
        button(LandscapeLayout::Play,Game.ready()?TEXT("PLAY"):FString::Printf(TEXT("%d LIGHTS LEFT"),Game.remaining()),
            mint,Game.ready(),true);
    } else {
        const bool won=Game.phase==Phase::Won,paused=Game.phase==Phase::Paused,lost=Game.phase==Phase::Lost;
        header(LandscapeLayout::LightsHeader,TEXT("STATUS"),muted);
        if(won || lost) header(LandscapeLayout::SuppliesHeader,TEXT("RESULT"),cream);
        box({-160,0,150,400},panel);
        box({810,0,150,400},panel);
        card({-160,4,150,112},false);
        centered(TEXT("HEALTH"),{-160,8,150,27},cream,1.2f);
        centered(FString::Printf(TEXT("%d HP"),FMath::CeilToInt(Game.health)),{-160,35,150,45},Game.health<35?hot:mint,2.0f);
        box({-148,92,126,10},slate);
        box({-148,92,126*Game.health*.01f,10},Game.health<35?hot:mint);
        card({-160,124,150,75},false);
        centered(TEXT("TIME"),{-160,127,150,24},cream,1.15f);
        centered(FString::Printf(TEXT("%.1fs"),Game.time),{-160,153,150,38},mint,1.6f);
        button(LandscapeLayout::Rebuild,TEXT("REBUILD"),edge);
        button(LandscapeLayout::Retry,TEXT("RETRY"),edge);
        if(!won && !lost) button(LandscapeLayout::Pause,paused?TEXT("RESUME"):TEXT("PAUSE"),gold);
        if(!lost) button(LandscapeLayout::Action,won?TEXT("NEXT MAZE"):paused?TEXT("RESUME"):TEXT("RECENTER"),mint,true,won || paused);
        if(won || paused || lost){
            card({190,118,420,162},true);
            const FString result=won?FString::Printf(TEXT("ESCAPED  /  %d STARS"),Game.health>=100?3:Game.health>=50?2:1):
                paused?TEXT("PAUSED"):TEXT("HEALTH DEPLETED");
            centered(result,{190,125,420,50},cream,2.f);
            centered(FString::Printf(TEXT("%.1f seconds"),Game.time),{190,175,420,36},mint,1.5f);
            if(won){
                centered(SaveFailed?TEXT("Inventory save failed"):LastReward==3?TEXT("CHAPTER BONUS"):
                    LastReward?TEXT("FIRST CLEAR BONUS"):TEXT("REPLAY COMPLETE"),{190,210,420,28},gold,1.3f);
                centered(FString::Printf(TEXT("Ramps %d  /  Pipes %d"),Stock.ramps,Stock.pipes),
                    {190,240,420,30},cream,1.3f);
            }
        }
    }
    if(Drag.moving){
        if(Drag.target>=0) circle(stage.pads[Drag.target],25,mint);
        else {
            Point ghost=Drag.cursor;
            disc(ghost,20,ink); circle(ghost,21,gold);
            towerIcon(Drag.tower,ghost,53,C(1,1,1,.85f));
        }
    }
}
