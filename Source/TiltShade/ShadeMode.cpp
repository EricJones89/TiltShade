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
    centered(TEXT("Choose your lights. Find a way through."),24,580,27,muted);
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
        WallArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/Wall.png"));
        FloorArt=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Street/Floors.jpg"));
        for(UTexture2D* texture:{EquipmentArt.Get(),ChapterArt.Get(),TitleStreet.Get(),Street.Get(),LighthouseIcons.Get(),WallArt.Get(),FloorArt.Get()}){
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
    const Point worldTap=BoardMap::toWorld(tap);
    const Supplies available{Stock.ramps,Stock.pipes,true};
    auto changeLevel=[&](int delta){
        int index=(Game.level+delta+LevelCount)%LevelCount;
        Game=Maze{};
        Game.level=index;
        Game.reset(false);
        Drag=TowerDrag{}; GearDrag.cancel();
        Calibrated=false;
    };

    if(down && !Held) {
        if(Game.phase==Phase::Build) {
            if(LandscapeLayout::Previous.contains(tap)) changeLevel(-1);
            else if(LandscapeLayout::Next.contains(tap)) changeLevel(1);
            else if(LandscapeLayout::Chapter.contains(tap)) changeLevel(10-Game.level%10);
            else if(LandscapeLayout::Ramp.contains(tap)){
                if(GearDrag.begin(Game,true,true,worldTap,available)) GearDragTouch=touch;
            } else if(LandscapeLayout::Pipe.contains(tap)){
                if(GearDrag.begin(Game,false,true,worldTap,available)) GearDragTouch=touch;
            }
            else if(LandscapeLayout::Play.contains(tap) && Game.ready()) {
                Game.reset(true); Calibrated=false;
            } else {
                bool trayHit=false;
                for(int k=0;k<Game.board().count;k++)
                    if(LandscapeLayout::tower(Game.board().count,k).contains(tap)){
                        Drag.begin(Game,k,worldTap,true); DragTouch=touch; trayHit=true; break;
                    }
                if(!trayHit && Box{0,0,800,400}.contains(tap)){
                    // No sockets: pick up an already-placed upgrade or
                    // place/move a lighthouse. New upgrades originate in the tray.
                    float nearest=45;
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
    if(FloorArt){
        // Chapter-specific flat floor surfaces: no decorative props within
        // the navigable area that could be mistaken for collision objects.
        const float u=(chapter%2)*.5f,v=(chapter/2)*(1.f/3.f);
        const float du=3.f/FloorArt->GetSizeX(),dv=3.f/FloorArt->GetSizeY();
        DrawTexture(FloorArt.Get(),ox,oy,800*s,400*s,u+du,v+dv,.5f-2*du,1.f/3.f-2*dv,
            C::White,BLEND_Translucent,1.f,false,(Game.level%2)?180.f:0.f,FVector2D(.5,.5));
        box({0,0,800,400},C(road[chapter].R,road[chapter].G,road[chapter].B,.24f));
    } else box({0,0,800,400},C(road[chapter].R,road[chapter].G,road[chapter].B,ChapterArt ? .61f : Street ? .80f : 1.f));
    // Chapter-specific perimeter treatment, preserving all collision geometry.
    for(int x=5;x<795;x+=25){
        if(chapter==0 || chapter==2 || chapter==5) box({float(x),-4,10,3},edge);
        else if(chapter==1 || chapter==3) box({float(x),402,16,2},edge);
        else box({float(x),-3,3,3},cream);
    }
    constexpr float mapScale=BoardMap::Scale;
    Maze preview=Game;
    if(Drag.moving && (Drag.target>=0 || Box{-160,0,150,400}.contains(BoardMap::toView(Drag.cursor)))) {
        if(Drag.replacing>=0) preview.pad[Drag.replacing]=-1;
        preview.pad[Drag.tower]=Drag.target;
    }
    for(int i=0;i<stage.padCount();i++){
        Point p=BoardMap::toView(stage.pads[i]);
        disc(p,17*mapScale,C(.035,.027,.022)); circle(p,17*mapScale,edge);
        circle(p,13*mapScale,C(.17,.16,.13)); 
        for(int b=0;b<4;b++){
            float a=b*Pi/2; disc(p+Point{std::cos(a),std::sin(a)}*(15*mapScale),1.6f*mapScale,cream);
        }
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
    for(int k=0;k<stage.count;k++) if(preview.pad[k]>=0 && Game.lit(k)){
        const Point origin=stage.pads[preview.pad[k]];
        const float spread=Game.width(k),maxRange=Game.range(k);
        const int rayCount=FMath::Clamp(FMath::CeilToInt(spread*85*mapScale),24,300);
        const int beams=Game.type(k)==Tower::Twins?2:1;
        TArray<FCanvasUVTri> mesh;
        mesh.Reserve(rayCount*3*beams);
        const C light(1.f,.63f,.20f,.32f);
        auto tint=[&](float distance){
            return C(light.R,light.G,light.B,FMath::Lerp(.36f,.09f,FMath::Clamp(distance/maxRange,0.f,1.f)));
        };
        auto boundedReach=[&](Point dir){
            float limit=preview.reach(k,dir);
            if(dir.x>0.0001f) limit=std::min(limit,(WorldWidth-origin.x)/dir.x);
            if(dir.x<-.0001f) limit=std::min(limit,-origin.x/dir.x);
            if(dir.y>0.0001f) limit=std::min(limit,(WorldHeight-origin.y)/dir.y);
            if(dir.y<-.0001f) limit=std::min(limit,-origin.y/dir.y);
            return std::max(0.f,limit);
        };
        for(int beam=0;beam<beams;beam++){
            const float startAngle=Game.angle(k)+beam*Pi-spread*.5f;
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
    }
    // Batch shadow silhouettes first so adjoining wall sections read as
    // continuous structures, not a row of separately shadowed tiles.
    for(Box worldWall:Levels[Game.level].walls) if(worldWall.w && worldWall.h){
        const Box shadow=BoardMap::toView(worldWall);
        box({shadow.x+2.5f,shadow.y+3.f,shadow.w,shadow.h},C(.002,.004,.006,.58f));
    }
    for(Box worldWall:Levels[Game.level].walls) if(worldWall.w && worldWall.h){
        const Box wall=BoardMap::toView(worldWall);
        const bool horizontal=wall.w>=wall.h;
        const Point center{wall.x+wall.w*.5f,wall.y+wall.h*.5f};
        // A crisp silhouette and low cast shadow stay just outside the real
        // collision footprint. The art is rotated, not stretched sideways.
        box(wall,C(.072,.092,.112));
        if(WallArt){
            const float length=horizontal?wall.w:wall.h,thickness=horizontal?wall.h:wall.w;
            DrawTexture(WallArt.Get(),ox+(center.x-length*.5f)*s,oy+(center.y-thickness*.5f)*s,
                length*s,thickness*s,0,0,1,1,C::White,BLEND_Translucent,1.f,false,horizontal?0.f:90.f,FVector2D(.5,.5));
        } else {
            box({wall.x+1,wall.y+1,std::max(0.f,wall.w-2),std::max(0.f,wall.h-2)},C(.29,.34,.39));
        }
        // One thin continuous rim, consistent on all backgrounds. No
        // overhanging masonry or hazard stripes that obscure the path.
        const C rim(.53f+.16f*edge.R,.58f+.15f*edge.G,.61f+.14f*edge.B);
        if(horizontal){
            box({wall.x,wall.y,wall.w,1.f},rim);
            box({wall.x,wall.y+wall.h-1,wall.w,1.f},C(.035,.055,.072));
        } else {
            box({wall.x,wall.y,1.f,wall.h},rim);
            box({wall.x+wall.w-1,wall.y,1.f,wall.h},C(.035,.055,.072));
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
    // Draw only objects the player actually placed, with no preset socket marks.
    auto placedAddon=[&](const Crossing& site,bool jump){
        const Point center=BoardMap::toView(site.center()),axis=site.axis();
        const float orientation=std::atan2(axis.y,axis.x)*180.f/Pi;
        crossingArt(center,axis,jump,mapScale);
        equipment(jump?6:7,center,66.f*mapScale,orientation+(jump?29.f:0.f));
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
    disc(exitMarker,24*mapScale,C(.025,.19,.13));
    circle(exitMarker,25*mapScale,mint); circle(exitMarker,19*mapScale,mint);
    centered(TEXT("EXIT"),{exitMarker.x-22,exitMarker.y-10,44,20},cream,1.f);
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
        Point p=BoardMap::toView(stage.pads[preview.pad[k]]);
        disc(p+Point{2,3}*mapScale,21*mapScale,ink);
        disc(p,17*mapScale,C(.14,.11,.09));
        circle(p,17*mapScale,Game.lit(k)?gold:edge);
        towerIcon(k,p,49*mapScale);
        if(build && Game.type(k)==Tower::Sentinel){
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
        if(Game.phase==Phase::Run && (flying || travelSpeed>160.f)){
            const float streak=flying?13.f:FMath::Clamp(travelSpeed*.036f,5.f,14.f);
            // Two subtle translucent echoes indicate fast roll or launch.
            // The actual ball's center and ground shadow remain unambiguous.
            equipment(8,marble-travelDir*(streak*1.65f),radius*2.28f,0.f,C(.75,.86,1,.08f));
            equipment(8,marble-travelDir*streak,radius*2.28f,0.f,C(.82,.91,1,.19f));
        }
        if(!flying) circle(ground,10*mapScale+2.0f,C(.56,.75,.76));
        if(!equipment(8,marble,radius*2.28f,0.f,Game.damage()>0?C(1,.56f,.35f):C::White)){
            disc(marble,radius,Game.damage()>0?hot:C(.22,.29,.34));
            disc(marble-Point{1.7f,2.0f},radius*.76f,Game.damage()>0?C(1,.55,.27):silver);
            disc(marble-Point{3.5f,4.2f},radius*.31f,C::White);
            circle(marble,radius,C(.74,.80,.84));
        }
    } else {
        // A brief trace within the pipe rather than drawing through its shell.
        circle(ground,5*mapScale,C(.12,.63,.85,.6));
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
        header(LandscapeLayout::LightsHeader,Drag.replacing>=0?TEXT("SWAP LIGHT"):Drag.moving && Drag.source>=0?TEXT("DROP TO RETURN"):
            FString::Printf(TEXT("PLACE %d/%d"),Game.placedCount(),stage.required),mint);
        header(LandscapeLayout::SuppliesHeader,TEXT("OPTIONAL GEAR"),cream);
        // One continuous background per rail; the individual controls read
        // as a collection instead of separate decorative frames.
        box({-160,0,150,400},panel);
        box({810,0,150,400},panel);
        for(int i=0;i<stage.count;i++){
            const Box b=LandscapeLayout::tower(stage.count,i);
            const bool placed=Game.pad[i]>=0;
            const bool fixedHeading=Game.type(i)==Tower::Sentinel;
            card(b,Game.selected==i,!placed);
            const C previewTint=placed?C(.56,.56,.56,1):C::White;
            if(stage.count==4){
                // Four lights fit best as wide rows: animated preview at
                // left, name and stock/placement state at right.
                const float sz=std::min(68.f,b.h-14);
                towerIcon(i,{b.x+38,b.y+b.h*.5f},sz,previewTint,true);
                centered(names[int(Game.type(i))],{b.x+75,b.y+b.h*.5f-21,b.w-79,23},placed?muted:cream,1.15f);
                chip({b.x+79,b.y+b.h*.5f+5,b.w-86,20},placed?TEXT("PLACED"):fixedHeading?TEXT("FIXED"):TEXT("OPTION"),!placed);
            } else {
                const float sz=std::min(b.w-12,b.h-44);
                towerIcon(i,{b.x+b.w*.5f,b.y+(b.h-26)*.5f+4},sz,previewTint,true);
                centered(names[int(Game.type(i))],{b.x+2,b.y+b.h-25,b.w-4,22},placed?muted:cream,1.1f);
                const float chipWidth=placed?std::min(64.f,b.w-12):27.f;
                chip({b.x+b.w-chipWidth-5,b.y+5,chipWidth,17},placed?TEXT("PLACED"):TEXT("1"),!placed);
                if(fixedHeading && (!placed || b.w>100)) chip({b.x+4,b.y+5,b.w>100?43.f:30.f,17},TEXT("FIXED"),false);
            }
        }
        for(int j=0;j<2;j++){
            const bool jump=j==0;
            const int units=jump?Stock.ramps:Stock.pipes;
            const bool equipped=(jump?Game.ramp:Game.pipe)>=0;
            const Box b=jump?LandscapeLayout::Ramp:LandscapeLayout::Pipe;
            card(b,GearDrag.active && GearDrag.jump==jump,units>0);
            const Point itemPosition{b.x+b.w*.5f,b.y+46};
            if(!equipment(jump?6:7,itemPosition,83,0.f)) crossingArt(itemPosition,{1,0},jump,1.5f);
            centered(jump?TEXT("Ramp"):TEXT("Pipe"),{b.x,b.y+78,b.w,25},units?cream:muted,1.45f);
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
                const float reach=Game.rampReach(GearDrag.candidate,dir,126.f)*mapScale;
                for(float dist=22*mapScale;dist<reach-3;dist+=10){
                    line(center+dir*dist,center+dir*std::min(dist+5.f,reach),C(.32,.68,.58),1.4f);
                }
                circle(center+dir*reach,4.2f,mint);
            }
        }
        const C ghostTint=GearDrag.valid?C(1,1,1,.70f):C(1,.34f,.30f,.70f);
        if(!equipment(GearDrag.jump?6:7,center,75.f*mapScale,heading+(GearDrag.jump?29.f:0.f),ghostTint))
            crossingArt(center,axis,GearDrag.jump,mapScale);
        circle(center,25*mapScale,mark);
    }
    if(Drag.moving){
        if(Drag.target>=0) circle(BoardMap::toView(stage.pads[Drag.target]),25*mapScale,mint);
        else {
            Point ghost=BoardMap::toView(Drag.cursor);
            disc(ghost,20*mapScale,ink); circle(ghost,21*mapScale,gold);
            towerIcon(Drag.tower,ghost,53*mapScale,C(1,1,1,.85f));
        }
    }
}

