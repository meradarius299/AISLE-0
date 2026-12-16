#include "CameraZoom.hpp"
#include "Checkpoint07.hpp"
#include "Immersion.hpp"
#include "TownCollision.hpp"
#include <cassert>
#include <chrono>
#include <iostream>

using namespace gps;
using S=Shift;
using V=glm::vec3;
static const V eye(-5.25f,1.65f,0), up(0,1,0);
static const auto view=glm::lookAt(eye,eye+V(1,-1,0),up);
static TownCollision town(42);
static station::Entrance entrance;

static S fullBag() {
    S s;
    s.hasCard=s.closed=s.complete=s.hasTorch=s.lit=s.spare=s.tookCells=true;
    for(int i=0;i<3;i++) s.quest.fuses[i]=s.quest.slips[i]=true;
    s.quest.badge=s.picked[0]=s.picked[1]=true;
    s.doses=2;
    return s;
}

static void dropAndTake(int slot,int fps) {
    auto s=fullBag();
    s.toggleInventory();
    s.select(slot);
    const auto id=s.inventory().items[slot];
    assert(s.dropSelected(view,town,3));
    assert(!s.inventoryOpen && !s.present(id) && s.inventory().count==11);
    if(id==S::Torch) assert(!s.lit && !s.hasTorch);
    auto& d=s.drops[id];
    assert(d.active() && !d.settled());
    const V goal=d.end;
    const auto aim=glm::lookAt(eye,goal,up);
    s.toggleInventory();
    s.update(.08f,eye,aim,entrance,3);
    assert(d.age==.08f);
    s.toggleInventory();
    int hits=0;
    for(int i=0;i<fps*2;i++) {
        s.update(1.f/fps,eye,aim,entrance,3);
        if(d.impact) hits++;
        assert(d.pose()[3].y>=goal.y-.00001f);
        if(!d.settled()) assert(s.focus!=id);
    }
    assert(hits==1 && d.settled() && s.focus==id);
    s.usePressed=true;
    s.update(.016f,eye,aim,entrance,3);
    assert(s.pickup==id && !d.active() && !s.present(id) && s.inventory().count==12);
    assert(glm::distance(V(s.pickupPose[3]),goal)<.001f);
    if(id==S::Torch) assert(s.hasTorch && !s.lit && s.charge==40);
    s.usePressed=true;
    s.update(.016f,eye,aim,entrance,3);
    assert(s.pickup==S::Nothing && s.inventory().count==12);
}

int main() {
    for(int fps:{10,60,144}) {
        for(int i=0;i<12;i++) dropAndTake(i,fps);
        CameraZoom zoom;
        zoom.scroll(5);
        for(int i=0;i<fps;i++) zoom.advance(1.f/fps);
        assert(zoom.fov(58)<32 && zoom.sensitivity(58)<.51f);
        zoom.scroll(-9);
        for(int i=0;i<fps;i++) zoom.advance(1.f/fps);
        assert(zoom.fov(58)>58 && zoom.fov(100)<=110);
        zoom.target=0;
        zoom.advance(1);
        assert(zoom.fov(58)==58);
    }
    const auto path=std::filesystem::temp_directory_path()/("aisle-drop-"+std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    auto s=fullBag();
    s.toggleInventory();
    s.select(1);
    const V wall(14.86,1.84,2.1);
    assert(!s.dropSelected(glm::lookAt(wall,wall-V(1,0,0),up),town,3));
    assert(s.inventoryOpen && s.lit);
    assert(s.dropSelected(view,town,3));
    s.toggleInventory();
    s.select(0);
    assert(s.dropSelected(view,town,3));
    assert(glm::distance(s.drops[S::Torch].end,s.drops[S::Card].end)>.34f);
    assert(save07::save(s,path));
    S restored;
    assert(save07::load(restored,path));
    assert(!restored.hasCard && !restored.hasTorch && restored.inventory().count==10);
    assert(restored.drops[S::Torch].settled() && restored.visibleDrop(S::Card));
    s=fullBag();
    s.lift.below=true;s.lift.depth=18;
    const V below(20.31,1.84-18,3.8);
    const auto down=glm::lookAt(below,below+V(0,-1,-1),up);
    s.toggleInventory();s.select(5);
    assert(s.dropSelected(down,town,3));
    s.quest.installed=2;
    assert(s.quest.held()==0 && s.drops[S::FuseC].active());
    assert(save07::save(s,path));
    assert(save07::load(restored,path) && !restored.visibleDrop(S::FuseC));
    restored.lift.below=true;restored.lift.depth=18;
    restored.usePressed=true;
    restored.update(.016f,below,glm::lookAt(below,s.drops[S::FuseC].end-V(0,18,0),up),entrance,3);
    assert(restored.quest.held()==1 && !restored.drops[S::FuseC].active());
    restored.focus=S::Breaker;
    restored.interact();
    assert(restored.lift.power && restored.quest.held()==0);
    // Thin items must settle above both rugs, including after a checkpoint.
    for(bool brick:{false,true}) {
        s=fullBag();
        s.lift.brick=s.lift.below=s.lift.visitedBrick=s.lift.power=brick;
        s.lift.depth=brick?15.f:0.f;
        s.quest.installed=brick?3:0;
        const V at=brick?V(20,1.84f-15,3.3f):V(15,1.84f,1.3f);
        const auto look=glm::lookAt(at,at+V(0,-1,-1),up);
        s.toggleInventory();
        s.select(brick?3:6);
        assert(s.dropSelected(look,town,3));
        const auto& d=s.drops[S::Slip1];
        assert(d.active() && d.end.y>(brick?.21131f:.201f));
        assert(save07::save(s,path,{at,{0,0,-1},true}));
        save07::Viewpoint respawn;
        assert(save07::load(restored,path,&respawn));
        assert(restored.visibleDrop(S::Slip1) && restored.drops[S::Slip1].settled());
        restored.usePressed=true;
        restored.update(.016f,at,glm::lookAt(at,d.end-V(0,s.lift.depth,0),up),entrance,3);
        assert(restored.pickup==S::Slip1 && restored.quest.slips[0]);
    }
    // Loading at the crossing must not put the only key behind the locked door.
    s=fullBag();
    s.lift.inCabin=true;
    const V cabin(20.31,1.84,10);
    s.toggleInventory();
    assert(s.dropSelected(glm::lookAt(cabin,cabin+V(0,-1,1),up),town,3));
    assert(s.drops[S::Card].area==DroppedItem::Cabin && !s.hasCard);
    assert(save07::save(s,path) && save07::load(restored,path));
    assert(restored.hasCard && !restored.drops[S::Card].active());
    s=fullBag();
    s.toggleInventory();
    s.select(3);
    assert(s.dropSelected(view,town,3));
    s.lift.below=true;
    s.recoverInaccessible();
    assert(s.quest.held()==2);
    s.smiler.seen=true;
    s.recoverInaccessible();
    assert(s.quest.held()==3 && !s.drops[S::FuseA].active());
    std::ofstream(path)<<"AISLE07v4 0 0 0 0 1 0 0 35 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -1 END";
    assert(save07::load(restored,path) && restored.hasTorch && restored.charge==35);
    std::filesystem::remove(path);
    std::cout<<"Drop, recover, collision, save, zoom and timing OK\n";
}
