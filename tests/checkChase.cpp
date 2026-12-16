#include "Checkpoint07.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <cassert>
#include <chrono>
#include <iostream>

using namespace gps;
using V=glm::vec3;

int main() {
    const auto slot=std::filesystem::temp_directory_path()/("aisle-chase-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    station::Entrance entrance;
    for(int fps:{10,60,144}) {
        const float dt=1.f/fps;
        Shift s;
        s.lift.below=s.hasCard=s.closed=s.complete=true;
        s.lift.depth=Descent::drop;
        s.call=Shift::Call::Finished;
        auto frame=[&](V at,Shift::Target use=Shift::Nothing) {
            s.usePressed=use!=Shift::Nothing;
            auto to=s.usePressed?Shift::bounds(use).center:at+V(0,0,-1);
            at.y-=s.lift.depth;to.y-=s.lift.depth;
            s.update(dt,at,glm::lookAt(at,to,V(0,1,0)),entrance,3);
        };
        const V front(20.31,1.84,5.1), panel(24.31,1.84,-14.12);
        for(int i=0;i<fps*7;i++) frame(front);
        assert(!s.smiler.active());
        for(auto id:{Shift::MedicineA,Shift::MedicineB}) {
            V eye=Shift::bounds(id).center;
            eye.z+=.89f;eye.y=1.84f;
            frame(eye,id);
            assert(!s.present(id));
        }
        assert(s.doses==2 && s.smiler.active());
        for(int i=0;i<fps*8;i++) {
            frame(panel);
            assert(!s.hunter.active);
        }
        for(int i=0;i<fps && !s.hunter.active;i++) frame(panel);
        assert(s.hunter.active && s.hunter.pos.z>9.f && s.fear>=45);
        float before=s.fear;
        s.medicinePressed=true;
        frame(panel);
        assert(s.doses==1 && s.fear<before-40 && s.calm>0);
        const V savedEye=panel-V(0,18,0);
        assert(save07::save(s,slot,{savedEye,{0,0,-1},true}));
        s.toggleJournal();
        const auto frozen=s.hunter.pos;
        frame(panel);
        assert(s.hunter.pos==frozen);
        s.toggleJournal();
        s.toggleInventory();
        assert(!s.paused());
        for(int t=0;t<fps*35 && !s.hunter.caught;t++) {
            frame(panel);
            assert(Descent::freeAt(s.hunter.pos,s.slide,.16f));
        }
        if(!s.hunter.caught) std::cerr<<"Stuck "<<s.hunter.pos.x<<" "<<s.hunter.pos.z<<"\n";
        assert(s.hunter.caught && s.paused() && s.fear==100);
        assert(!save07::save(s,slot));
        save07::Viewpoint view;
        assert(save07::load(s,slot,&view) && view.valid && view.eye==savedEye && s.lift.inB6());
        assert(!s.hunter.caught && s.doses==1 && s.picked[0] && s.picked[1]);
        for(int i=0;i<fps*7 && !s.hunter.active;i++) frame(panel);
        assert(s.hunter.active);
        for(auto& fuse:s.quest.fuses) fuse=true;
        for(int i=0;i<3;i++) {
            frame(panel,Shift::Breaker);
            assert(s.hunter.active==(i<2));
        }
        assert(s.lift.power && !s.hunter.active);
        const V cab(20.31,1.84,10), reader(21.05,1.84,7.45);
        auto ride=[&](int floor) {
            frame(cab);
            frame(cab,Shift::Lift);
            assert(s.lift.panelOpen() && s.chooseFloor(floor));
            assert(s.lift.busy());
            for(int i=0;i<fps*7 && s.lift.busy();i++) s.lift.advance(dt,s.slide);
            assert(!s.lift.busy());
        };
        ride(Descent::Ground);
        assert(s.lift.returned && !s.lift.below);
        frame(reader);
        frame(reader,Shift::Reader);
        assert(s.lift.unlocked());
        ride(Descent::Brick);
        assert(s.lift.brick && s.lift.below && s.lift.depth==15 && s.lift.visitedBrick);
        assert(!s.present(Shift::MedicineA) && !s.present(Shift::Badge));
        auto toRoom=Descent::move(cab,{20.31,1.84,1},1,.25f,true);
        assert(std::abs(toRoom.z-1)<.01f);
        assert(Descent::move(toRoom,{20.31,1.84,-4},1,.25f,true).z>-2.f);
        assert(!Descent::freeAt({16.12,1.84,-1.47},1,.25f,true));
        assert(!Descent::freeAt({22.86,1.84,-1.17},1,.25f,true));
        assert(!Descent::freeAt({22.7,1.84,5.51},1,.25f,true));
        assert(save07::save(s,slot,{toRoom-V(0,15,0),{0,0,-1},true}));
        assert(save07::load(s,slot,&view) && s.lift.brick && s.lift.depth==15);
        ride(Descent::Ground);
        assert(!s.lift.below && s.lift.visitedBrick && !s.lift.brick);
        std::cout<<fps<<" FPS OK\n";
    }
    std::filesystem::remove(slot);
}
