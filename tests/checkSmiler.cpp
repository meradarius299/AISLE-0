#include "Checkpoint07.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <cassert>
#include <chrono>
#include <iostream>

using namespace gps;
using V=glm::vec3;

int main() {
    const auto slot=std::filesystem::temp_directory_path()/("aisle-smiler-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    station::Entrance entrance;
    const V tree=b6::treeBase, approach=tree+V(0,0,1.7f);
    assert(!Descent::freeAt(tree,0,.25f) && Descent::freeAt(approach,0,.25f));
    auto stop=Descent::move(approach,tree-V(0,0,1.7f),0,.25f);
    assert(stop.z>=tree.z+b6::tree.hz+.25f && stop.z<tree.z+b6::tree.hz+.31f);

    for(int fps:{10,30,60,144}) {
        Shift s;
        s.complete=s.hasCard=s.closed=s.lift.below=s.hasTorch=s.lit=true;
        s.lift.depth=Descent::drop;
        const V hall(20.31f,1.84f,.13f),front(0,0,-1);
        auto step=[&](V from,V direction) {
            from.y-=s.lift.depth;
            s.update(1.f/fps,from,glm::lookAt(from,from+direction,V(0,1,0)),entrance,3);
        };
        auto walk=[&](int seconds) {
            for(int i=0;i<fps*seconds;i++) step(hall,front);
        };
        V fuse=Shift::bounds(Shift::FuseA).center;
        V desk(fuse.x,1.84f,fuse.z+.9f);
        auto safeAtDesk=[&](int seconds) {
            for(int i=0;i<fps*seconds;i++) {
                step(desk,fuse-desk);
                assert(!s.smiler.active() && !s.smiler.seen && !s.hunter.active);
            }
        };
        safeAtDesk(3);
        assert(s.call==Shift::Call::Silent);
        walk(1);
        safeAtDesk(12);
        assert(s.call==Shift::Call::Ringing);
        V phone=Shift::bounds(Shift::Phone).center;
        V caller=phone+V(1,.2f,0);
        s.usePressed=true;
        step(caller,phone-caller);
        assert(s.call==Shift::Call::Answered);
        safeAtDesk(9);
        assert(s.call==Shift::Call::Answered);
        safeAtDesk(6);
        assert(s.call==Shift::Call::Finished);
        s.menuPaused=true;
        safeAtDesk(8);
        s.menuPaused=false;
        walk(1);
        assert(!s.smiler.active());
        step(desk,{0,-1,-.05f});
        assert(s.smiler.active() && s.smiler.elapsed<=.101f && !s.quest.collected());
        s.usePressed=true;step(desk,fuse-desk);
        assert(s.quest.held()==1);
        walk(1);
        assert(!s.smiler.seen && !s.beamOn() && s.lit);
        s.toggleJournal();
        const float frozen=s.smiler.elapsed,charge=s.charge;
        walk(2);
        assert(s.smiler.elapsed==frozen && s.charge==charge);
        s.toggleJournal();
        walk(1);
        assert(s.smiler.seen && s.smiler.obscured() && !s.beamOn());
        s.toggleInventory(); walk(3);
        assert(s.smiler.seen && !s.smiler.active() && s.beamOn() && s.quest.held()==1);
        s.toggleInventory();
        walk(2);
        assert(!s.hunter.active);
        walk(2);
        assert(s.hunter.active && !s.hunter.caught && s.fear>40);
        assert(save07::save(s,slot));
        Shift restored;
        assert(save07::load(restored,slot) && restored.smiler.seen && !restored.lift.below);
        s=restored;
        s.lift.below=true;s.lift.depth=Descent::drop;
        walk(1);assert(!s.smiler.active() && s.smiler.seen && !s.hunter.active);
        walk(6);assert(s.hunter.active);
        s.smiler={};s.hunter={};s.call=Shift::Call::Ringing;
        step({20.31f,1.84f,-3.f},front);assert(!s.smiler.active() && s.call==Shift::Call::Ringing);
        assert(!s.smiler.seen);
        s.lift.power=true;walk(6);assert(!s.smiler.active() && !s.smiler.seen);
        s.lift.power=s.lift.below=false;s.lift.depth=0;walk(6);
        assert(!s.smiler.active() && !s.smiler.seen);
    }
    // Older checkpoints unlock the encounter when the player next explores B6.
    for(int version:{1,2}) {
        std::ofstream(slot)<<"AISLE07v"<<version<<" 1 1 0 1 1 0 0 40 1 1 0 0 0 1 0 0 0 0 0 "
                           <<(version==2?"2 ":"")<<"END\n";
        Shift old;
        assert(save07::load(old,slot) && !old.lift.below && !old.smiler.seen && old.quest.held()==1);
    }
    std::filesystem::remove(slot);
    std::cout<<"Smiler OK at 10/30/60/144 FPS, geometry, phone priority, pause, recovery and saves.\n";
}
