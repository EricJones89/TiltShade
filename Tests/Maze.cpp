#include "../Source/TiltShade/Maze.h"
#include <cassert>
using namespace Shade;
int main(){
    Maze m;
    m.reset(true);
    assert(m.phase==Phase::Build);
    m.place(0); m.place(1); m.place(3);
    assert(m.ready());
    m.ball={145,80}; assert(m.damage()==20);
    m.ball={240,80}; assert(m.damage()==0);
    m.place(0); assert(m.aim==1);
    m.place(1); assert(m.spin==-1);
    m.reset(true);
    m.place(4); assert(m.pad[1]==1);
    for(int i=0;i<120;i++) m.step({1,0},1.f/120);
    assert(m.ball.x<170);
    m.ball=Pads[0]; m.velocity={}; m.health=.05f;
    m.step({},.008f); assert(m.phase==Phase::Lost);
    m.reset(false); m.selected=2; m.place(5);
    m.ball={490,215}; assert(m.damage()==0);
    m.ball={490,240}; assert(m.damage()==20);
    m.reset(true);
    for(Point target: {Point{140,340},Point{235,340},Point{235,65},Point{450,65},
                       Point{450,345},Point{670,345},Goal}){
        for(int i=0;i<600 && m.phase==Phase::Run;i++){
            Point delta=target-m.ball;
            Point control=delta*.05f-m.velocity*.009f;
            m.step(control*(1/std::max(1.f,control.length())),1.f/120);
            if(delta.length()<3 && m.velocity.length()<10) break;
        }
    }
    assert(m.phase==Phase::Won);
}
