#pragma once
#include "Shift.hpp"
#include <fstream>
#include <filesystem>
#include <iomanip>

namespace gps::save07 {
// Manual loading starts at the crossing. A catch restores the viewpoint as well.
struct Viewpoint {
    glm::vec3 eye{},forward{0,0,-1};
    bool valid=false;
};
// Validate the temporary file before replacing the current save.
inline bool load(Shift& out,const std::filesystem::path& path,Viewpoint* respawn=nullptr) {
    std::ifstream f(path);
    Shift s;
    auto& q=s.quest;
    std::string tag,tail;
    int ending=-1;
    int phone=0;
    bool scanned=false, savedBelow=false;
    if(!(f>>tag)) return false;
    const bool allFloors=tag=="AISLE07v12";
    const bool fullMaps=allFloors || tag=="AISLE07v11";
    const bool layered=fullMaps || tag=="AISLE07v10";
    const auto hasLayers=[&](int floor) {
        if(floor==Descent::Mansion) return layered;
        if(floor==Descent::Hospital || floor==Descent::Pool) return fullMaps;
        return allFloors && Descent::extra(floor);
    };
    if(!layered && (tag.size()!=9 || tag.substr(0,8)!="AISLE07v" || tag[8]<'1' || tag[8]>'9')) return false;
    const bool expanded=layered || tag=="AISLE07v9";
    const bool brickKey=expanded || tag=="AISLE07v8";
    const bool vinyl=brickKey || tag=="AISLE07v7";
    const bool floors=vinyl || tag=="AISLE07v6";
    const bool drops=floors || tag=="AISLE07v5";
    f>>s.hasCard>>s.closed>>scanned>>s.complete>>s.hasTorch>>s.tookCells
     >>s.spare>>s.charge>>s.lit>>savedBelow>>q.badge>>q.installed>>ending;
    for(bool& value:q.fuses) f>>value;
    for(bool& value:q.slips) f>>value;
    if(tag!="AISLE07v1") f>>phone;
    Viewpoint point;
    bool brick=false, inside=false;
    if(tag=="AISLE07v3" || tag=="AISLE07v4" || drops) f>>s.smiler.seen;
    if(tag=="AISLE07v4" || drops) {
        f>>s.picked[0]>>s.picked[1]>>s.doses>>s.fear>>s.calm>>s.lift.visitedBrick>>brick>>inside
         >>point.valid>>point.eye.x>>point.eye.y>>point.eye.z
         >>point.forward.x>>point.forward.y>>point.forward.z;
        if(!f || (brick && (!savedBelow || !s.lift.visitedBrick)) ||
           (s.lift.visitedBrick && q.installed!=3) || s.doses<0 ||
           s.doses>int(s.picked[0])+int(s.picked[1]) || !(s.fear>=0 && s.fear<=100) ||
           !(s.calm>=0 && s.calm<=8) || ((s.picked[0] || s.picked[1] || inside) && !s.complete) ||
           !(glm::length(point.eye)<(layered && savedBelow?340.f:100.f) && glm::length(point.forward)>.99f &&
             glm::length(point.forward)<1.01f && std::abs(point.forward.y)<.99999f)) return false;
    }
    if(s.smiler.seen && !s.complete) return false;
    if(phone<0 || phone>2 || (phone && (!s.complete || q.installed==3)) ||
       (phone==1 && !savedBelow)) return false;
    if(!std::isfinite(s.charge) || s.charge<0 || s.charge>100 ||
       (s.spare && !s.tookCells) || (s.lit && (!s.hasTorch || s.charge==0)) ||
       ((scanned || s.complete) && !(s.hasCard && s.closed)) ||
       (savedBelow && !s.complete) || q.installed<0 || q.held()<0 ||
       ((q.badge || q.slips[1] || q.slips[2] || q.collected()) && !s.complete) ||
       ending<0 || ending>2 || (ending!=0 && q.installed!=3) ||
       (ending==2 && !q.evidence())) return false;
    q.ending=static_cast<Quest07::Ending>(ending);
    // Keep the new shift's surface lift and locked door, even for old B6 saves.
    // An unanswered phone waits for the player to leave the lift room again.
    s.call=phone==2 ? Shift::Call::Finished : Shift::Call::Silent;
    s.lift.power=q.installed==3;
    bool returned=!savedBelow || brick;
    if(floors && (!(f>>returned) || (returned && !s.lift.power))) return false;
    if(vinyl) {
        if(!(f>>s.tookBrickCells>>s.brickSpare>>s.hasVinyl>>s.recordPlaced) ||
           (s.brickSpare && !s.tookBrickCells) || (s.hasVinyl && s.recordPlaced) ||
           ((s.tookBrickCells || s.hasVinyl || s.recordPlaced) && !s.lift.visitedBrick)) return false;
    }
    if(brickKey && (!(f>>s.hasBrickKey) || (s.hasBrickKey && !s.lift.visitedBrick))) return false;
    int extraFloor=0;
    if(expanded && (!(f>>extraFloor) || (extraFloor && (!Descent::extra(extraFloor) ||
       !s.lift.visitedBrick || !savedBelow || brick)))) return false;
    float supportY=station::floorY;
    if(hasLayers(extraFloor) && (!(f>>supportY) || !std::isfinite(supportY))) return false;
    // The brick room moved up two storeys. Only the player uses global Y.
    if(!floors && brick && point.valid) point.eye.y+=Descent::floorDepth(7)-Descent::floorDepth(Descent::Brick);
    s.lift.returned=s.lift.power;
    if(drops) {
        int count;
        if(!(f>>count) || count<0 || count>s.inventory().count) return false;
        for(int i=0;i<count;i++) {
            int index,area;
            DroppedItem d;
            if(!(f>>index>>area>>d.end.x>>d.end.y>>d.end.z>>d.yaw) ||
               index<0 || index>=Shift::EndTargets || s.drops[index].active() ||
               area<DroppedItem::Surface || area>(expanded?DroppedItem::B10:DroppedItem::Cabin) ||
               (area!=DroppedItem::Surface && !s.complete) ||
               ((area==DroppedItem::B5 || area>DroppedItem::Cabin) && !s.lift.visitedBrick) ||
               !std::isfinite(d.yaw) || !(glm::length(d.end)<(DroppedItem::layeredFloor(area)?340.f:55.f)) ||
               !(DroppedItem::layeredFloor(area) ? d.end.y>-95.f && d.end.y<40.f : d.end.y>=0 && d.end.y<.31f)) return false;
            const auto id=Shift::Target(index);
            // A dose is interchangeable with the other bottle once collected.
            if(id==Shift::MedicineA || id==Shift::MedicineB) {
                if(!s.picked[id-Shift::MedicineA] || s.doses<1) return false;
            } else if(id>=Shift::FuseA && id<=Shift::FuseC) {
                if(!q.fuses[id-Shift::FuseA] || q.held()<1) return false;
            } else if(!s.inventory().contains(id)) return false;
            d.area=DroppedItem::Area(area);
            // Items from older, cropped scenes stay in the bag.
            const int map=DroppedItem::layeredFloor(area);
            if(map && (!hasLayers(map) || !floorNav::at(map,d.end,d.end.y,.16f))) continue;
            s.carry(id,false);
            s.drops[index]=d;
        }
    }
    if(!(f>>tail) || tail!="END" || (f>>tag)) return false;
    if(respawn) {
        *respawn=point;
        if(point.valid) {
            s.lift.below=savedBelow;
            s.lift.brick=brick;
            s.lift.extraFloor=extraFloor;
            s.lift.depth=Descent::floorDepth(s.lift.currentFloor());
            if(Descent::layered(extraFloor) && !inside) {
                const auto* layer=hasLayers(extraFloor)?floorNav::at(extraFloor,point.eye,supportY):nullptr;
                if(layer) s.lift.support=*layer;
                else {
                    point.eye={20.31f,station::floorY+1.65f-s.lift.depth,7.65f};
                    point.forward={0,0,-1};
                    *respawn=point;
                }
            }
            s.lift.inCabin=inside;
            s.lift.returned=s.lift.power && (returned || !savedBelow || s.lift.visitedBrick);
            s.lift.exiting=inside && !savedBelow;
            if(scanned || (std::abs(point.eye.z-8.76f)<.4f && std::abs(point.eye.x-20.31f)<1.f)) {
                s.slide=1;
                s.lift.scanCard();
            }
            if(phone==1) s.call=Shift::Call::Ringing;
            s.hunter.grace=2.5f;
        }
    }
    s.recoverInaccessible();
    out=s;
    return true;
}
inline bool save(const Shift& live,const std::filesystem::path& path,Viewpoint point={}) {
    if(live.lift.busy() || live.lift.panelOpen() || live.hunter.caught) return false;
    // Keep the gathered totals in the legacy fields. Record which of those
    // items are on the floor separately, settling in-flight items on load.
    Shift s=live;
    int count=0;
    for(int i=0;i<Shift::EndTargets;i++) if(live.drops[i].active()) {
        s.carry(Shift::Target(i),true);
        ++count;
    }
    const auto& q=s.quest;
    auto temp=path;temp+=".tmp";
    std::ofstream f(temp);
    if(!f) return false;
    f<<std::setprecision(9)<<"AISLE07v12\n"<<s.hasCard<<' '<<s.closed<<' '<<s.lift.unlocked()<<' '
     <<s.complete<<' '<<s.hasTorch<<' '<<s.tookCells<<' '<<s.spare<<' '<<s.charge<<' '
     <<s.lit<<' '<<s.lift.below<<' '<<q.badge<<' '<<q.installed<<' '<<int(q.ending)<<'\n';
    for(bool v:q.fuses) f<<v<<' ';
    for(bool v:q.slips) f<<v<<' ';
    // A partial recording must still be available after reloading the checkpoint.
    int phone=s.call==Shift::Call::Silent?0:s.call==Shift::Call::Finished?2:1;
    f<<phone<<' '<<s.smiler.seen<<' '<<s.picked[0]<<' '<<s.picked[1]<<' '<<s.doses<<' '
     <<s.fear<<' '<<s.calm<<' '<<s.lift.visitedBrick<<' '<<s.lift.brick<<' '<<s.lift.inCabin
     <<' '<<point.valid<<' '<<point.eye.x<<' '<<point.eye.y<<' '<<point.eye.z
     <<' '<<point.forward.x<<' '<<point.forward.y<<' '<<point.forward.z<<' '<<s.lift.returned
     <<' '<<s.tookBrickCells<<' '<<s.brickSpare<<' '<<s.hasVinyl<<' '<<s.recordPlaced
     <<' '<<s.hasBrickKey<<' '<<s.lift.extraFloor;
    if(Descent::layered(s.lift.extraFloor)) f<<' '<<s.lift.support.surface;
    f<<' '<<count<<'\n';
    for(int i=0;i<Shift::EndTargets;i++) if(live.drops[i].active()) {
        const auto& d=live.drops[i];
        f<<i<<' '<<int(d.area)<<' '<<d.end.x<<' '<<d.end.y<<' '<<d.end.z<<' '<<d.yaw<<'\n';
    }
    f<<"END\n"; f.close();
    Shift scratch;
    if(!f || !load(scratch,temp)) return false;
    std::error_code error;
    std::filesystem::rename(temp,path,error);
    return !error;
}
}
