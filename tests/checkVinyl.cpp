#include "Checkpoint07.hpp"
#include "TownCollision.hpp"
#include <cassert>
#include <chrono>
#include <iostream>

using namespace gps;
using S=Shift;
using V=glm::vec3;

int main() {
    const auto path=std::filesystem::temp_directory_path()/("aisle-vinyl-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    station::Entrance entry;
    TownCollision town(42);
    S s;
    auto& l=s.lift;
    assert(!s.present(S::Vinyl) && !s.present(S::BrickCells) && !s.present(S::Gramophone));
    assert(!s.present(S::BrickKey));
    s.complete=s.closed=s.hasCard=s.hasTorch=s.tookCells=s.spare=true;
    l.below=l.brick=l.power=l.returned=l.visitedBrick=true;
    l.depth=15;
    for(auto& f:s.quest.fuses) f=true;
    s.quest.installed=3;
    const V down(0,15,0), up(0,1,0), eye(22.8f,1.84f-15,.2f);
    const auto view=glm::lookAt(eye,eye+V(0,-.8f,-1),up);
    auto use=[&](S::Target id) {
        const auto goal=s.interactionBounds(id).center-down;
        const auto look=glm::lookAt(eye,goal,up);
        s.update(.016f,eye,look,entry,3);
        assert(s.focus==id);
        s.usePressed=true;
        s.update(.016f,eye,look,entry,3);
    };
    auto restore=[&] {
        save07::Viewpoint point{eye,{0,0,-1},true};
        assert(save07::save(s,path,point));
        S copy;
        assert(save07::load(copy,path,&point));
        s=copy;
    };
    assert(!s.playingRecord());
    use(S::Gramophone);
    assert(!s.playingRecord() && !s.hasVinyl);
    use(S::Vinyl);
    assert(s.pickup==S::Vinyl && s.hasVinyl && !s.playingRecord() && !s.present(S::Vinyl));
    use(S::BrickCells);
    assert(s.inventory().contains(S::Cells) && s.inventory().contains(S::BrickCells));
    use(S::BrickKey);
    assert(s.pickup==S::BrickKey && s.hasBrickKey && !s.present(S::BrickKey));
    restore();
    assert(s.hasVinyl && !s.playingRecord());
    for(auto id:{S::Vinyl,S::BrickCells,S::BrickKey}) {
        const auto bag=s.inventory();
        assert(bag.contains(id));
        s.toggleInventory();
        s.select(int(std::find(bag.items,bag.items+bag.count,id)-bag.items));
        assert(s.dropSelected(glm::lookAt(eye,eye+V(0,0,1),up),town,3));
        restore();
        assert(s.visibleDrop(id) && !s.present(id) && !s.inventory().contains(id));
        use(id);
        assert(s.inventory().contains(id) && !s.playingRecord());
    }
    for(int count:{1,0}) {
        s.charge=15;
        s.reloadPressed=true;
        s.update(.016f,eye,view,entry,3);
        assert(s.charge==100 && int(s.spare)+int(s.brickSpare)==count);
    }
    use(S::Gramophone);
    assert(s.playingRecord() && !s.hasVinyl && !s.present(S::Gramophone));
    restore();
    assert(s.playingRecord() && !s.present(S::Vinyl) && !s.present(S::BrickCells));
    S manual;
    assert(save07::load(manual,path) && manual.recordPlaced && !manual.playingRecord());
    assert(manual.inventory().contains(S::BrickKey) && !manual.present(S::BrickKey));
    l.phase=Descent::Travel;
    assert(!s.playingRecord());
    l.phase=Descent::Idle;
    l.brick=false;
    assert(!s.playingRecord() && !s.present(S::Gramophone));
    std::filesystem::remove(path);
    std::cout<<"B5 pickup, drop, two battery packs, playback and saves OK\n";
}
