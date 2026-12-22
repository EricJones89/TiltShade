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
        verify(LandscapeLayout::Previous); verify(LandscapeLayout::Next);
        verify(LandscapeLayout::Chapter); verify(LandscapeLayout::Pause);
        verify(LandscapeLayout::Ramp); verify(LandscapeLayout::Pipe);
        verify(LandscapeLayout::Play);
        for(int n=3;n<=6;n++) for(int i=0;i<n;i++){
            Box b=LandscapeLayout::tower(n,i); verify(b);
            assert(b.x+b.w<0 && b.y>=0 && b.y+b.h<=400);
            for(int j=0;j<i;j++){
                Box c=LandscapeLayout::tower(n,j);
                assert(b.x+b.w<=c.x || c.x+c.w<=b.x || b.y+b.h<=c.y || c.y+c.h<=b.y);
            }
        }
    }
}
