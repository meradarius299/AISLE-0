#include "Shift.hpp"
#include <cassert>
#include <iostream>

using namespace gps;
using V=glm::vec3;
using State=Pursuit::State;

int main() {
    // Sight, near grabs and sound across the thin divider west of desk B.
    Pursuit guard;
    guard.active=true;
    guard.pos={11.07f,.19f,-6.85f};
    guard.yaw=1.570796f;
    const V behind{11.74f,.19f,-6.85f};
    assert(!guard.sees(behind,1,false,true));
    guard.update(.016f,behind,1);
    assert(!guard.caught);
    assert(!guard.hear({18.4f,.19f,-6.85f},13.f,1));
    assert(guard.hear(behind,13.f,1));
    assert(guard.state==State::Investigate && guard.lastKnown==behind);
    assert(!B6Navigation::clear({20.31f,.19f,9.3f},{20.31f,.19f,8.f},0,.08f));
    assert(B6Navigation::clear({20.31f,.19f,9.3f},{20.31f,.19f,8.f},1,.08f));

    // The top of desk A hides the crouched player even with the torch on.
    guard.pos={24.56f,.19f,4.5f};
    guard.yaw=3.141593f;
    const V desk{24.56f,.19f,1.65f};
    assert(guard.sees(desk,1,false,false));
    assert(!guard.sees(desk,1,true,true));
    guard.pos={13.f,.19f,-14.5f};
    guard.yaw=1.570796f;
    assert(!guard.sees({10.f,.19f,-14.5f},1,false,true));
    assert(!guard.sees({25.f,.19f,-14.5f},1,false,false));
    assert(guard.sees({25.f,.19f,-14.5f},1,false,true));
    assert(!guard.sees({20.f,.19f,-14.5f},1,true,false));

    for(int fps:{10,60,144}) {
        const float dt=1.f/fps;
        // Two different silent escapes must yield the same search path.
        Pursuit a;
        a.active=true;
        a.pos={20.31f,.19f,5.25f};
        const V sight{20.31f,.19f,1.45f};
        a.update(dt,sight,1);
        assert(a.chasing() && a.visible);
        Pursuit b=a;
        bool investigated=false,scanned=false;
        for(int i=0;i<fps*11;i++) {
            a.update(dt,{23.8f,.19f,-10.65f},1,true,false);
            b.update(dt,{26.5f,.19f,-11.3f},1,true,false);
            assert(!a.visible && !b.visible && !a.caught && !b.caught);
            assert(a.pos==b.pos && a.state==b.state && a.lastKnown==sight);
            investigated|=a.state==State::Investigate;
            scanned|=a.state==State::Search;
        }
        assert(investigated && scanned && a.state==State::Patrol);
        a.pos={20.31f,.19f,5.25f};
        a.yaw=3.141593f;
        a.update(dt,sight,1);
        assert(a.chasing());

        // Follow a noise around the real wall. The player can leave silently.
        Pursuit h;
        h.active=true;
        h.pos={12.45f,.19f,-6.85f};
        const V clue{10.2f,.19f,-6.85f};
        assert(!B6Navigation::clear(h.pos,clue,1,.17f));
        assert(h.hear(clue,13,1));
        for(int i=0;i<fps*20 && h.state==State::Investigate;i++) {
            h.update(dt,{31.f,.19f,-14.f},1);
            assert(Descent::freeAt(h.pos,1,.17f));
        }
        assert(h.state==State::Search && glm::length(h.pos-clue)<.25f);
    }

    // One full patrol, including both desk aisles and the path past the panel.
    Pursuit h;
    h.active=true;
    int passed=0;
    for(int frame=0;frame<60*90 && passed<int(std::size(h.patrol));++frame) {
        const int before=h.patrolIndex;
        h.update(1.f/60,{60,0,60},1);
        if(h.patrolIndex!=before) {
            assert(glm::length(h.pos-h.patrol[before])<.24f);
            ++passed;
        }
    }
    assert(passed==int(std::size(h.patrol)));
    std::cout<<"B6 sight, hearing, A*, search, escape and reacquisition OK\n";
}
