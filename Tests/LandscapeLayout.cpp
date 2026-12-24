#include "../Source/TiltShade/LandscapeLayout.h"
#include <cassert>
int main(){
    using namespace Shade;
    for(Point screen: {Point{1920,1080},Point{2532,1170},Point{844,390},Point{568,320}}){
        LandscapeLayout layout(screen.x,screen.y);
        auto verify=[&](Box b){
            Point p=layout.screen({b.x,b.y}),q=layout.screen({b.x+b.w,b.y+b.h});
            assert(p.x>=screen.x*.045f && p.y>=0 && q.x<=screen.x*.955f && q.y<=screen.y);
            Point middle{b.x+b.w/2,b.y+b.h/2};
            assert((layout.board(layout.screen(middle))-middle).length()<.01f);
        };
        verify({0,0,800,400});
        const Point projected=BoardMap::toView(Point{WorldWidth,WorldHeight});
        assert(std::abs(projected.x-800)<.01f && std::abs(projected.y-400)<.01f);
        const Point worldPoint{WorldWidth*.35f,WorldHeight*.61f};
        const Point onScreen=layout.screen(BoardMap::toView(worldPoint));
        assert((BoardMap::toWorld(layout.board(onScreen))-worldPoint).length()<.01f);
        verify(LandscapeLayout::Previous); verify(LandscapeLayout::Next);
        verify(LandscapeLayout::Chapter); verify(LandscapeLayout::Stage); verify(LandscapeLayout::Menu); verify(LandscapeLayout::Pause);
        verify(LandscapeLayout::LightsHeader); verify(LandscapeLayout::SuppliesHeader);
        verify(LandscapeLayout::Ramp); verify(LandscapeLayout::Pipe);
        verify(LandscapeLayout::Play); verify(LandscapeLayout::Refill);
        const auto noOverlap=[](Box a,Box b){return a.x+a.w<=b.x || b.x+b.w<=a.x || a.y+a.h<=b.y || b.y+b.h<=a.y;};
        const Box top[]={LandscapeLayout::LightsHeader,LandscapeLayout::Previous,LandscapeLayout::Chapter,
            LandscapeLayout::Stage,LandscapeLayout::Menu,LandscapeLayout::Next,LandscapeLayout::SuppliesHeader};
        for(int i=0;i<7;i++) for(int j=0;j<i;j++) assert(noOverlap(top[i],top[j]));
        assert(noOverlap(LandscapeLayout::Refill,LandscapeLayout::Play));
        TitleLayout title(screen.x,screen.y);
        const Box play=TitleLayout::Play;
        const Point tl=title.screen({play.x,play.y}),br=title.screen({play.x+play.w,play.y+play.h});
        assert(tl.x>=0 && tl.y>=0 && br.x<=screen.x && br.y<=screen.y);
        assert(play.contains(title.local(title.screen({play.x+play.w*.5f,play.y+play.h*.5f}))));
        const auto settings=TitleLayout::Sensitivity;
        assert(noOverlap(settings,play) && title.screen({settings.x,settings.y+settings.h}).y<=screen.y);
        assert(noOverlap(TitleLayout::Chapters,play) && noOverlap(TitleLayout::Chapters,settings));
        for(Box b:{TitleLayout::Hero,TitleLayout::Panel,TitleLayout::Play,TitleLayout::Chapters,
                   TitleLayout::Sensitivity,TitleLayout::Back}){
            const Point a=title.screen({b.x,b.y}),z=title.screen({b.x+b.w,b.y+b.h});
            assert(a.x>=0 && a.y>=0 && z.x<=screen.x && z.y<=screen.y);
        }
        const Box titleButtons[]={TitleLayout::Play,TitleLayout::Chapters,TitleLayout::Modes,
            TitleLayout::Workshop,TitleLayout::Sensitivity,TitleLayout::Creator,TitleLayout::Community};
        for(int i=0;i<7;i++){
            const auto card=titleButtons[i];
            const Point a=title.screen({card.x,card.y}),z=title.screen({card.x+card.w,card.y+card.h});
            assert(a.x>=0 && a.y>=0 && z.x<=screen.x && z.y<=screen.y);
            for(int j=0;j<i;j++) assert(noOverlap(card,titleButtons[j]));
        }
        for(int c=0;c<6;c++){
            const auto card=TitleLayout::extraCard(c);
            const Point a=title.screen({card.x,card.y}),z=title.screen({card.x+card.w,card.y+card.h});
            assert(a.x>=0 && a.y>=0 && z.x<=screen.x && z.y<=screen.y && noOverlap(card,TitleLayout::Back));
            for(int j=0;j<c;j++) assert(noOverlap(card,TitleLayout::extraCard(j)));
        }
        for(int c=0;c<6;c++){
            const auto card=TitleLayout::chapterCard(c);
            const Point a=title.screen({card.x,card.y}),z=title.screen({card.x+card.w,card.y+card.h});
            assert(a.x>=0 && a.y>=0 && z.x<=screen.x && z.y<=screen.y && noOverlap(card,TitleLayout::Back));
            for(int j=0;j<c;j++) assert(noOverlap(card,TitleLayout::chapterCard(j)));
        }
        for(int n=3;n<=MaxTowerTypes;n++) for(int i=0;i<n;i++){
            Box b=LandscapeLayout::tower(n,i); verify(b);
            assert(b.x+b.w<0 && b.y>=0 && b.y+b.h<=400);
            for(int j=0;j<i;j++){
                Box c=LandscapeLayout::tower(n,j);
                assert(b.x+b.w<=c.x || c.x+c.w<=b.x || b.y+b.h<=c.y || c.y+c.h<=b.y);
            }
        }
    }
}

