#include "Checkpoint07.hpp"
#include <cassert>
#include <chrono>
#include <iostream>

using namespace gps;
using V=glm::vec3;
using D=Descent;

static void itinerary(int fps) {
    Shift s;
    auto& l=s.lift;
    l.inCabin=s.hasCard=s.closed=s.complete=true;
    const float dt=1.f/fps;
    auto panel=[&] {
        s.focus=Shift::Lift;
        s.interact();
        assert(l.panelOpen() && !l.busy() && s.paused());
        for(int unavailable:{-1,D::Last+1,l.currentFloor()})
            assert(!s.chooseFloor(unavailable) && l.panelOpen() && !l.busy());
        for(int floor=1;floor<=D::Last;floor++) if(D::extra(floor)) {
            if(l.visitedBrick) assert(s.canTravel(floor));
            else assert(!s.chooseFloor(floor) && l.panelOpen() && !l.busy());
        }
    };
    auto ride=[&](int floor) {
        const float initial=l.depth;
        const int from=l.currentFloor();
        assert(s.chooseFloor(floor) && !l.panelOpen() && !s.paused());
        assert(!s.chooseFloor(0) && !l.start(6,false));
        s.toggleInventory();
        for(int frame=0;frame<7*fps && l.busy();frame++) {
            assert(!s.paused());
            const float previous=l.depth;
            l.advance(dt,s.slide);
            if(l.phase==D::Travel) assert(s.slide==0 && l.currentFloor()==from);
            assert(floor>from?l.depth>=previous:l.depth<=previous);
        }
        assert(!l.busy() && l.currentFloor()==floor && l.depth==floor*3 && initial!=l.depth);
        s.toggleInventory();
    };
    panel();
    assert(!s.chooseFloor(5));
    ride(6);
    s.smiler.seen=true;
    panel();
    assert(!s.chooseFloor(0) && !s.chooseFloor(5));
    l.selection=-1;
    for(int i=0;i<3;i++) {
        s.quest.fuses[i]=true;
        s.focus=Shift::Breaker;
        s.interact();
        assert(!s.canTravel(5) && s.canTravel(0)==(i==2));
    }
    panel();
    ride(0);
    panel();
    assert(!s.chooseFloor(5) && !s.chooseFloor(6));
    l.selection=-1;
    l.autoDoor(dt,V(20.31,1.84,7),s.slide);
    assert(!l.inCabin && !l.unlocked());
    s.focus=Shift::Reader;
    s.interact();
    l.autoDoor(dt,V(20.31,1.84,10),s.slide);
    panel();
    assert(s.canTravel(5) && s.canTravel(6));
    ride(5);
    assert(l.visitedBrick && l.brick && !l.inB6());
    panel();ride(6);
    assert(!l.brick && l.inB6() && l.power);
    panel();ride(5);
    panel();ride(0);
    assert(l.surface() && l.visitedBrick);
}

int main() {
    for(int fps:{10,60,144}) itinerary(fps);
    const auto path=std::filesystem::temp_directory_path()/("aisle-lift-"+std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    // Old B7 checkpoint, a flashlight on the rug and a global eye position.
    std::ofstream(path)<<"AISLE07v5\n1 1 0 1 1 0 0 52 0 1 0 3 0\n"
        <<"1 1 1 0 0 0 0 1 0 0 0 0 0 1 1 0 1 20 -19.16 2 0 0 -1 1\n"
        <<"1 3 20 .261 1 0\nEND\n";
    Shift s;
    save07::Viewpoint view;
    assert(save07::load(s,path,&view));
    assert(s.lift.currentFloor()==5 && s.lift.depth==15 && std::abs(view.eye.y+13.16f)<.001f);
    assert(s.visibleDrop(Shift::Torch) && !s.hasTorch);
    assert(save07::save(s,path,view) && save07::load(s,path,&view));
    assert(std::abs(view.eye.y+13.16f)<.001f && s.visibleDrop(Shift::Torch));
    assert(save07::load(s,path) && s.lift.surface() && s.lift.returned && !s.visibleDrop(Shift::Torch));
    std::filesystem::remove(path);
    std::cout<<"Lift routes, interlocks and legacy B7 checkpoint OK\n";
}
