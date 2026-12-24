#pragma once
#include "Maze.h"

namespace Shade {
// Board coordinates remain independent of the display dimensions. Drawing and
// hit-testing use exactly these same rectangles and inverse transform.
struct LandscapeLayout {
    float scale, ox, oy;
    LandscapeLayout(float width,float height)
        :scale(std::min(width*(width>2.f*height?.86f:.90f)/1120.f,height*.92f/452.f)),
         ox(width*.5f-400*scale),oy(height*.5f-174*scale) {}
    Point screen(Point p) const { return {ox+p.x*scale,oy+p.y*scale}; }
    Point board(Point p) const { return {(p.x-ox)/scale,(p.y-oy)/scale}; }
    // Separate the stage navigation from the inventory rails.
    static constexpr Box Previous{0,-48,70,42}, Next{730,-48,70,42};
    static constexpr Box Chapter{76,-48,208,42}, Stage{290,-48,328,42}, Menu{624,-48,100,42};
    static constexpr Box LightsHeader{-160,-48,150,42}, SuppliesHeader{810,-48,150,42};
    static constexpr Box Pause=SuppliesHeader;
    static constexpr Box Ramp{810,4,150,108}, Pipe{810,120,150,108};
    static constexpr Box Refill{810,236,150,90};
    static constexpr Box Play{810,334,150,66};
    static constexpr Box Rebuild{-160,330,150,70};
    static constexpr Box Retry{810,330,150,70};
    static constexpr Box Action{810,245,150,70};
    static Box tower(int count,int index) {
        const int columns=count<=4?1:2;
        const int rows=(count+columns-1)/columns;
        const bool lastWide=columns==2 && count%2 && index==count-1;
        const float w=lastWide?146.f:150.f/columns-4.f,h=396.f/rows-4.f;
        return {-160+(index%columns)*150.f/columns,
                2+(index/columns)*396.f/rows,w,h};
    }
};
// Keep the full larger world visible in the existing landscape board viewport.
// Input uses the inverse projection, while menu hit areas remain unchanged.
struct BoardMap {
    static constexpr float Scale=800.f/WorldWidth;
    static Point toView(Point p){return p*Scale;}
    static Point toWorld(Point p){return p*(1.f/Scale);}
    static Box toView(Box b){return {b.x*Scale,b.y*Scale,b.w*Scale,b.h*Scale};}
};
struct TitleLayout {
    float scale,cx,cy;
    TitleLayout(float w,float h)
        :scale(std::min(w/1120.f,h/500.f)),cx(w*.5f),cy(h*.5f){}
    Point screen(Point p) const { return {cx+p.x*scale,cy+p.y*scale}; }
    Point local(Point p) const { return {(p.x-cx)/scale,(p.y-cy)/scale}; }
    static constexpr Box Hero{-520,-205,508,410}, Panel{20,-205,500,410};
    static constexpr Box Play{48,-76,444,65}, Chapters{48,0,218,53}, Modes{274,0,218,53},
        Workshop{48,61,218,53}, Sensitivity{274,61,218,53}, Creator{48,122,218,54}, Community{274,122,218,54};
    static Box extraCard(int index){ return {-520+(index%3)*350.f,-115+(index/3)*155.f,340,140}; }
    static constexpr Box Back{350,-205,170,58};
    static Box chapterCard(int index){
        return {-520+(index%3)*350.f,-105+(index/3)*151.f,340,139};
    }
};
}

