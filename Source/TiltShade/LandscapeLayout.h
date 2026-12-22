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
    static constexpr Box Previous{-160,-48,55,42}, Next{-99,-48,55,42};
    static constexpr Box Chapter{0,-48,260,42};
    static constexpr Box Pause{810,-48,150,42};
    static constexpr Box Ramp{810,4,150,108}, Pipe{810,120,150,108};
    static constexpr Box Play{810,335,150,65};
    static constexpr Box Rebuild{-160,330,150,70};
    static constexpr Box Retry{810,330,150,70};
    static constexpr Box Action{810,245,150,70};
    static Box tower(int count,int index) {
        const int columns=count<=3?1:2;
        const int rows=(count+columns-1)/columns;
        const float w=150.f/columns-4.f,h=396.f/rows-4.f;
        return {-160+(index%columns)*150.f/columns,
                2+(index/columns)*396.f/rows,w,h};
    }
};
}
