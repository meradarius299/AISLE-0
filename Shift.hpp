#pragma once
#include "Pursuit.hpp"
#include "Footsteps.hpp"
#include "DroppedItem.hpp"
#include "Smiler.hpp"
#include <string>
#include <algorithm>
#include <cmath>
#include <random>

namespace gps {
// 05 | The simulation is independent of GLFW and OpenGL.
struct Shift {
    enum Target { Card, Torch, Cells, Till, Reader, Door, Nothing, Lift, Breaker, Phone,
                  FuseA, FuseB, FuseC, Slip1, Slip2, Slip3, Badge, MedicineA, MedicineB,
                  BrickCells, Vinyl, Gramophone, BrickKey, ServiceLift, EndTargets };
    Quest07 quest;
    Smiler smiler;
    Pursuit hunter;
    Footsteps feet;
    float fear=0, calm=0, deathTime=0;
    bool picked[2]={}, medicinePressed=false;
    int doses=0;
    bool menuPaused=false;
    bool canMove() const { return !menuPaused && !lift.panelOpen() && !hunter.caught && !quest.journal && !quest.debrief; }
    bool paused() const { return !canMove(); }
    void toggleJournal() {
        if(inventoryOpen || quest.debrief) return;
        quest.journal=!quest.journal;
        medicinePressed=usePressed=lightPressed=reloadPressed=false;
    }
    enum class Call { Silent, Ringing, Answered, Finished };
    Call call=Call::Silent;
    static constexpr float ringSpacing=.8f, ringPeriod=4.f*ringSpacing;
    float ringTime=0.f;
    float recordingTime=0.f;
    static constexpr float afterMessage=6.f, afterScare=4.f;
    float encounterWait=afterMessage;
    const char* phoneSubtitle() const {
        if(call!=Call::Answered) return "";
        if(recordingTime<1.38f) return "Listen...";
        if(recordingTime<3.65f) return "Find the three fuses.";
        if(recordingTime<6.25f) return "Put them in the electrical panel.";
        return "That will turn the power back on.";
    }
    bool phoneFlash() const {
        return call==Call::Ringing && ringTime<2.f*ringSpacing &&
               std::fmod(ringTime,ringSpacing)<.56f;
    }
    Descent lift;
    struct Bounds { glm::vec3 center, half; };
    static constexpr float reach=2.30f;
    static constexpr float miss=1e6f;
    bool inventoryOpen=false, usePressed=false, lightPressed=false, reloadPressed=false;
    bool hasCard=false, hasTorch=false, tookCells=false, spare=false, lit=false;
    bool tookBrickCells=false, brickSpare=false, hasVinyl=false, recordPlaced=false;
    bool hasBrickKey=false;
    bool inBrickRoom() const { return lift.currentFloor()==Descent::Brick && lift.phase!=Descent::Travel; }
    bool playingRecord() const { return inBrickRoom() && recordPlaced; }
    inline static constexpr glm::vec3 platter{22.95487f,1.360f,-1.17227f};
    bool closed=false, complete=false;
    static constexpr float fullBatterySeconds=300.f;
    static constexpr float lowBatteryPercent=15.f;
    float flickerIn=2.f;
    std::minstd_rand flickerRandom{13};
    bool lowBattery() const { return charge<lowBatteryPercent; }
    // O intrerupere scurta a luminii nu modifica intrerupatorul sau consumul.
    bool beamOn() const {
        return lit && (!lowBattery() || flickerIn>.15f) && !smiler.obscured();
    }
    float charge=40.f, slide=0.f, time=0.f, toastTime=0.f;
    Target focus=Nothing, pickup=Nothing;
    bool marker[EndTargets]={};
    std::string toast;
    // A closing slider cannot grant a second entry without another scan.
    float collisionSlide() const { return lift.unlocked() ? slide : 0.f; }
    void message(const std::string& text,float duration=2.25f) { toast=text; toastTime=duration; }
    using Drop=DroppedItem;
    Drop drops[EndTargets];
    int selection=0;
    std::string bagNotice;
    struct Bag {
        Target items[15]{};
        int count=0;
        void add(Target id) { items[count++]=id; }
        bool contains(Target id) const {
            return std::find(items,items+count,id)!=items+count;
        }
    };
    Bag inventory() const {
        Bag bag;
        if(hasCard) bag.add(Card);
        if(hasTorch) bag.add(Torch);
        if(spare) bag.add(Cells);
        if(brickSpare) bag.add(BrickCells);
        if(hasVinyl) bag.add(Vinyl);
        if(hasBrickKey) bag.add(BrickKey);
        // Fitted fuses and consumed doses have no selectable slot.
        int held=quest.held();
        for(int i=0;i<3 && held>0;i++) if(quest.fuses[i]) {
            bag.add(Target(FuseA+i)); --held;
        }
        for(int i=0;i<3;i++) if(quest.slips[i]) bag.add(Target(Slip1+i));
        if(quest.badge) bag.add(Badge);
        int left=doses;
        for(int i=0;i<2 && left>0;i++) if(picked[i] && !drops[MedicineA+i].active()) {
            bag.add(Target(MedicineA+i)); --left;
        }
        return bag;
    }
    void select(int slot) {
        selection=std::clamp(slot,0,std::max(0,inventory().count-1));
        bagNotice.clear();
    }
    static bool paper(Target id) { return id>=Slip1 && id<=Slip3; }
    static float baseOffset(Target id) {
        if(id==Torch) return .047f;
        if(id==Cells || id==BrickCells) return .0505f;
        if(id==Vinyl) return .0024f;
        if(id==BrickKey) return .0069f;
        if(id==Card) return .0045f;
        if(id==Badge) return .008f;
        if(paper(id)) return .0015f;
        return id>=MedicineA?.089f:.056f;
    }
    Drop::Area floorArea() const {
        if(lift.extraFloor) return Drop::Area(Drop::B1+lift.extraFloor-1-(lift.extraFloor>6?2:0));
        return !lift.below?Drop::Surface:lift.brick?Drop::B5:Drop::B6;
    }
    bool visibleDrop(Target id) const {
        const auto area=drops[id].area;
        return area==Drop::Cabin || (lift.phase!=Descent::Travel && area==floorArea());
    }
    void carry(Target id,bool held) {
        if(id==Torch) { hasTorch=held; if(!held) lit=false; }
        else if(id==Card) hasCard=held;
        else if(id==Cells) spare=held;
        else if(id==BrickCells) brickSpare=held;
        else if(id==Vinyl) hasVinyl=held;
        else if(id==BrickKey) hasBrickKey=held;
        else if(id==Badge) quest.badge=held;
        else if(paper(id)) quest.slips[id-Slip1]=held;
        else if(id>=FuseA && id<=FuseC) quest.fuses[id-FuseA]=held;
        else if(id==MedicineA || id==MedicineB) doses+=held?1:-1;
        if(held) drops[id]={};
    }
    // Only recover items trapped behind a lock they are needed to open.
    void recoverInaccessible() {
        for(int i=0;i<EndTargets;i++) {
            const auto area=drops[i].area;
            if(!drops[i].active()) continue;
            const bool locked=lift.inB6() && !lift.power && (smiler.seen || smiler.active());
            if((i==Card && area!=Drop::Surface && lift.surface() && !lift.inCabin) ||
               (i>=FuseA && i<=FuseC && area==Drop::Surface && locked))
                carry(Target(i),true);
        }
    }
    template<class Town>
    bool dropSelected(const glm::mat4& view,const Town& town,int level) {
        const auto bag=inventory();
        if(!inventoryOpen || !canMove() || selection>=bag.count) return false;
        if(lift.busy()) { bagNotice="Wait for the lift to stop."; return false; }
        if(level<station::firstLevel) { bagNotice="Restore town detail to drop items."; return false; }
        using V=glm::vec3;
        const Target id=bag.items[selection];
        const V eye=V(glm::inverse(view)[3])+V(0,lift.depth,0);
        const V horizontal(-view[0][2],0,-view[2][2]);
        const float length=glm::length(horizontal);
        const V forward=length>.0001f?horizontal/length:V(0,0,-1);
        const auto area=lift.inCabin?Drop::Cabin:floorArea();
        const int map=Drop::layeredFloor(area);
        const auto floorAt=[&](V p) {
            if(map) {
                const auto* layer=floorNav::at(map,p,lift.support.surface);
                return layer?layer->surface:miss;
            }
            // The doormat and the B5 rug stand above the player collision plane.
            if(area==Drop::B5 && p.x>19.057f && p.x<21.512f && p.z>.020f && p.z<3.572f)
                return .21131f;
            if(!lift.surface()) return station::floorY;
            if(p.x>14.405f && p.x<15.405f && std::abs(p.z)<1.18f) return .201f;
            return town.groundHeight(p,level);
        };
        V landing{};
        float distance=0;
        // Sweep along the throw so even thin walls and closed doors block it.
        for(int i=1;i<=23;i++) {
            const float d=.05f*i;
            V p=eye+d*forward;
            const bool free=map ? floorAt(p)!=miss :
                lift.surface()?town.freeAt({p.x,p.z},level):
                Descent::freeAt(p,slide,.25f,lift.brick,lift.extraFloor);
            if(!free) break;
            if(lift.inCabin ? p.z<9.14f :
               (std::abs(p.x-20.31f)<2.13f && p.z>8.38f && p.z<12.f)) break;
            if(lift.surface() && std::abs(p.x-station::doorX)<.24f && std::abs(p.z)<2.4f) continue;
            if(d<.35f) continue;
            bool clear=true;
            for(const auto& item:drops) if(item.area==area &&
                (!map || std::abs(item.end.y-floorAt(p))<.5f) &&
                glm::length(glm::vec2(item.end.x-p.x,item.end.z-p.z))<.35f) clear=false;
            if(!clear) continue;
            p.y=floorAt(p);
            // Don't balance a horizontal model on the edge of a raised curb.
            const float r=id==Torch || id==Vinyl || id==Badge || paper(id) || (id>=FuseA && id<=FuseC)?.16f:.09f;
            for(V side:{V(r,0,0),V(-r,0,0),V(0,0,r),V(0,0,-r)}) {
                const float y=floorAt(p+side);
                if(std::abs(y-p.y)>.028f) clear=false;
                p.y=std::max(y,p.y);
            }
            if(!clear) continue;
            landing=p;
            distance=d;
        }
        if(!distance) { bagNotice="No room to drop here. Face an open space."; return false; }
        auto& item=drops[id];
        item.area=area;
        item.end=landing+V(0,baseOffset(id)+.003f,0);
        item.yaw=std::atan2(forward.x,forward.z)+.37f*float(id+1);
        const float down=glm::clamp(view[1][2],0.f,1.f);
        V start=eye+forward*std::min(.47f-.26f*down,distance*.68f);
        start.y=std::max(item.end.y+.16f,eye.y-.095f-.44f*down);
        item.launch(start,paper(id));
        carry(id,false);
        toggleInventory();
        message("Item dropped. Aim at it and left-click or press E.");
        return true;
    }
    Bounds interactionBounds(Target id) const {
        if(!drops[id].active()) return bounds(id);
        const auto r=id==Torch?.20f:id>=MedicineA && id!=Vinyl?.102f:.166f;
        return {drops[id].end,{r,.10f,r}};
    }
    void aimDrops(glm::vec3 p,glm::vec3 dir,const station::Entrance& entrance) {
        float limit=focus==Nothing?reach:ray(p,dir,bounds(focus));
        for(int i=0;i<EndTargets;i++) {
            const Target id=Target(i);
            if(!visibleDrop(id) || !drops[i].settled()) continue;
            const auto b=interactionBounds(id);
            const auto delta=b.center-p;
            const float d=glm::length(delta);
            if(d<.01f || d>4.2f || glm::dot(delta,dir)<=0.f) continue;
            if(const int map=Drop::layeredFloor(drops[i].area)) {
                if(std::abs(drops[i].end.y-lift.support.surface)>1.45f) continue;
                bool blocked=false;
                for(float t=.04f;t<d;t+=.04f) {
                    if(!floorNav::at(map,p+delta*(t/d),lift.support.surface,1.45f)) {blocked=true;break;}
                }
                if(blocked) continue;
            } else if(lift.below && (lift.brick || lift.extraFloor)) {
                bool blocked=false;
                for(float t=.05f;t<d;t+=.05f)
                    if(!Descent::freeAt(p+delta*(t/d),slide,.01f,lift.brick,lift.extraFloor)) {blocked=true;break;}
                if(blocked) continue;
            } else if(barrier07(p,delta/d,entrance)<d-.004f) continue;
            marker[i]=true;
            const float hit=ray(p,dir,b);
            if(hit<=limit) { limit=hit; focus=id; }
        }
    }
    glm::mat4 pickupPose{1.f};
    void toggleInventory() {
        select(selection);
        inventoryOpen=!inventoryOpen;
        medicinePressed=usePressed=lightPressed=reloadPressed=false;
    }
    static Bounds bounds(Target id) {
        switch(id) {
            // Use each mesh origin as its interaction center.
            // Give small items a few centimeters of extra tolerance.
            case FuseA: case FuseB: case FuseC: {
                auto d=Quest07::desks[id-FuseA];
                return {{d.x-.169f,1.106f,d.z+.10f},{.16f,.068f,.085f}};
            }
            case Slip1: return {{15.123f,1.016f,-2.465f},{.123f,.038f,.079f}};
            case Slip2: return {{21.75f,1.016f,10.80f},{.123f,.038f,.079f}};
            case Slip3: return {{25.689f,1.054f,2.764f},{.123f,.038f,.079f}};
            case Badge: return {{14.639f,1.055f,-5.736f},{.14f,.041f,.108f}};
            case MedicineA: case MedicineB: {
                const auto& d=Quest07::desks[1];
                return {glm::vec3(d.x,.089f,d.z)+b6::bottles[id-MedicineA],{.078f,.105f,.078f}};
            }
            case Lift: return {{20.31f,1.128f,11.672f},{.735f,.248f,.095f}};
            case Breaker: return {{24.31f,1.46f,-15.86f},{.506f,.69f,.18f}};
            case Phone: return {{b6::phone.x,b6::phoneMount.y,b6::phone.z},
                                {b6::phone.hx,.395f,b6::phone.hz}};
            case Card:  return {{20.84f,1.016f,3.6683f},{.139f,.052f,.10f}};
            case Torch: return {{14.964f,1.058f,-2.65f},{.195f,.079f,.088f}};
            case BrickCells:return {{23.465f,1.136f,-.889f},{.11f,.087f,.11f}};
            case Vinyl:return {{22.299f,1.089f,-.914f},{.164f,.042f,.164f}};
            case BrickKey:return {{22.659f,1.092f,-.774f},{.112f,.046f,.078f}};
            case Gramophone:return {{22.87f,1.464f,-1.16f},{.389f,.40f,.308f}};
            case Cells: return {{16.42f,1.076f,-7.12f},{.093f,.082f,.094f}};
            case Till:  return {{16.029f,1.229f,-7.022f},{.203f,.157f,.069f}};
            case Reader:return {{21.16f,1.5f,8.33f},{.144f,.19f,.065f}};
            case Door:  return {{20.31f,1.43f,8.76f},{.64f,1.24f,.059f}};
            default:    return {{0,0,0},{0,0,0}};
        }
    }
    bool present(Target id) const {
        if(id<EndTargets && drops[id].active()) return false;
        switch(id) {
            case Card:return !hasCard;
            case Torch:return !hasTorch;
            case Cells:return !tookCells;
            case BrickCells:return inBrickRoom() && !tookBrickCells;
            case Vinyl:return inBrickRoom() && !hasVinyl && !recordPlaced;
            case BrickKey:return inBrickRoom() && !hasBrickKey;
            case Gramophone:return inBrickRoom() && !recordPlaced;
            case Till:return !closed || (lift.returned && !lift.below && quest.ending==Quest07::None);
            case MedicineA: case MedicineB:return lift.inB6() && !picked[id-MedicineA];
            case FuseA: case FuseB: case FuseC:return lift.inB6() && !quest.fuses[id-FuseA];
            case Slip1:return !lift.below && !quest.slips[0];
            case Slip2:return lift.inCabin && !quest.slips[1];
            case Slip3:return lift.inB6() && !quest.slips[2];
            case Badge:return lift.inB6() && !quest.badge;
            case Reader:case Door:return !lift.unlocked();
            case Phone:return call==Call::Ringing;
            default:return false;
        }
    }
    // Intersect the ray with a pair of planes on each axis.
    // The overlap of all three intervals gives the first visible contact.
    static float ray(glm::vec3 eye, glm::vec3 dir, Bounds b) {
        float nearT=0, farT=miss;
        for(int i=0;i<3;++i) {
            float c=b.center[i]-eye[i], h=b.half[i];
            if(std::abs(dir[i])<1e-6f) {
                if(std::abs(c)>h) return miss;
                continue;
            }
            float a=(c-h)/dir[i], z=(c+h)/dir[i];
            if(a>z) std::swap(a,z);
            nearT=glm::max(nearT,a);
            farT=glm::min(farT,z);
            if(nearT>farT) return miss;
        }
        return nearT;
    }
    float obstacle(glm::vec3 p, glm::vec3 dir,const station::Entrance& entrance) const {
        float best=miss;
        auto block=[&](station::Rect r,float h) {
            best=glm::min(best,ray(p,dir,{{r.x,h*.5f,r.z},{r.hx,h*.5f,r.hz}}));
        };
        for(auto r:station::shell) block(r,3.56f);
        station::fixtures([&](station::Model,float x,float z,float w,float d) {
            block({x,z,w,d},2.30f);
        });
        block(station::counter,1.024f);
        for(int i=0;i<4;i++) block(station::cases[i],i==2?1.83f:1.01f);
        for(int i:{-1,1}) block({station::doorX,entrance.center(i),.036f,.61f},2.61f);
        block(station::service(slide),2.69f);
        return best;
    }
    void aim(glm::vec3 eye,glm::vec3 dir,const station::Entrance& entrance) {
        focus=Nothing;
        float limit=glm::min(reach,obstacle(eye,dir,entrance));
        for(int i=0;i<6;++i) {
            Target id=static_cast<Target>(i);
            if(i<5) marker[i]=false;
            if(!present(id)) continue;
            Bounds b=bounds(id);
            float hit=ray(eye,dir,b);
            if(hit<=limit) { focus=id; limit=hit; }
            // Check visibility up to the item center before drawing its marker.
            if(i<5) {
                const auto d=b.center-eye;
                float dist=glm::length(d);
                if(dist>.01f && dist<4.2f && glm::dot(dir,d)>0.f)
                    marker[i]=obstacle(eye,d/dist,entrance)>dist-.004f;
            }
        }
    }
    // 07 | Test walls and desktops in the same space as the targets.
    float barrier07(glm::vec3 p,glm::vec3 dir,const station::Entrance& entrance) const {
        if(!lift.below) return obstacle(p,dir,entrance);
        float hit=miss;
        auto block=[&](station::Rect b,float height) {
            hit=glm::min(hit,ray(p,dir,{{b.x,height*.5f,b.z},{b.hx,height*.5f,b.hz}}));
        };
        if(lift.inB6()) {
            for(auto b:b6::walls) block(b,2.9f);
            block(b6::tree,2.68f);
            for(auto b:Quest07::desks) {
                block(b,1.048f);
                block({b.x,b.z-.37f,.585f,.033f},1.70f);
            }
        } else if(lift.brick) block({22.86f,-1.17f,.82f,.52f},1.085f);
        for(auto b:station::shell) if(b.z>8.5f) block(b,2.9f);
        block(station::cases[2],1.83f); block(station::cases[3],1.01f);
        block(station::service(slide),2.69f);
        return hit;
    }
    void aim07(glm::vec3 p,glm::vec3 dir,const station::Entrance& entrance) {
        float limit=reach;
        if(focus!=Nothing) limit=glm::min(limit,ray(p,dir,bounds(focus)));
        for(int i=FuseA;i<EndTargets;++i) {
            auto id=static_cast<Target>(i);
            if(!present(id)) continue;
            Bounds b=bounds(id);
            auto d=b.center-p;
            float dist=glm::length(d);
            if(dist<.01f || dist>5.f || glm::dot(d,dir)<=0.f) continue;
            marker[i]=barrier07(p,d/dist,entrance)>dist-.004f;
            if(id==Gramophone && !hasVinyl) marker[i]=false;
            float t=ray(p,dir,b);
            if(t<=limit && t<=barrier07(p,dir,entrance)) { limit=t;focus=id; }
        }
    }
    void encounter(float dt,glm::vec3 p,glm::vec3 dir,const station::Entrance& entrance) {
        calm=glm::max(0.f,calm-dt);
        if(!lift.inB6() || lift.busy() || lift.power) {
            smiler.stop();
            hunter={};
            fear=glm::max(0.f,fear-dt*9.f);
            return;
        }
        // Only count playable time in B6. An interrupted call can be answered again.
        if(call!=Call::Finished) encounterWait=afterMessage;
        const bool ready=call==Call::Finished && encounterWait<=0.f;
        if(call==Call::Finished) encounterWait=glm::max(0.f,encounterWait-dt);

        // Keep the scare in the halls or by desk A, away from the handset.
        const bool zone=(p.x>23.1f && p.z<4.8f) || p.z<-2.25f || p.x<17.5f;
        if(ready && !smiler.seen && !smiler.active() && !lift.inCabin && zone) {
            const glm::vec3 at(p.x,1.63f,p.z);
            const auto forward=std::abs(dir.y)<.9999f?glm::normalize(glm::vec3(dir.x,0,dir.z)):glm::vec3(0,0,-1);
            const float distance=glm::clamp(barrier07(at,forward,entrance)-.48f,1.1f,4.2f);
            smiler.origin=at+distance*forward;
            smiler.elapsed=0;
        }
        if(smiler.active()) {
            const bool hit=smiler.seen;
            smiler.advance(dt);
            if(!hit && smiler.seen) {
                fear=glm::min(100.f,fear+54.f);
                // Remember the impact, not the player's position four seconds later.
                hunter.investigate(p);
            }
            if(!smiler.active()) encounterWait=afterScare;
        } else if(ready && smiler.seen) {
            if(!hunter.active && !lift.inCabin && p.z<8.f) {
                hunter.active=true;
                message("Something left the lift. Break sight and crouch with CTRL.",3.5f);
            }
            if(hunter.active) {
                // Both the player and the creature can trip the door sensor.
                if(hunter.pos.z>7.38f) {
                    lift.holdOpen=.4f;
                    // autoDoor has already advanced the panel this frame.
                }
                hunter.hear(p,feet.noiseRadius,slide);
                hunter.update(dt,p,slide,feet.crouched && !feet.airborne,beamOn());
            }
        }
        const float pressure=hunter.pressure();
        const float rate=calm>0.f?-2.f:hunter.active?pressure*19.f-1.f:(beamOn()?-.7f:1.6f);
        fear=glm::clamp(fear+rate*dt,0.f,100.f);
        if(hunter.caught) fear=100.f;
    }
    bool liftDanger() const { return smiler.active() || smiler.seen; }
    bool canTravel(int floor) const { return lift.available(floor,liftDanger()); }
    bool chooseFloor(int floor) {
        if(!lift.panelOpen() || floor<0 || floor>Descent::Last) return false;
        lift.selection=floor;
        if(!lift.start(floor,liftDanger())) return false;
        if(call!=Call::Finished) call=Call::Silent;
        toastTime=0;
        focus=Nothing;
        return true;
    }
    const char* liftHint() const {
        const int floor=lift.selection;
        if(floor==lift.currentFloor()) return "You are already on this floor.";
        if(Descent::extra(floor) && !lift.visitedBrick) return "Visit B5 to unlock the other floors.";
        if(lift.needsScan()) return "Exit the lift and scan keycard 013 again.";
        if(lift.inB6() && !lift.power && liftDanger()) return "Install all three fuses in B6 to release the lift.";
        if(floor==Descent::Brick && !lift.power) return "Restore power in B6 with all three fuses.";
        if(floor==Descent::Brick && !lift.returned) return "Return to G and scan keycard 013 to unlock B5.";
        return "Click a floor or use the arrow keys and press E.";
    }
    void interact() {
        const bool collectible=focus==Card || focus==Torch || focus==Cells ||
                               (focus>=FuseA && focus<=Vinyl) || focus==BrickKey;
        const bool dropped=collectible && visibleDrop(focus);
        const bool available=collectible && (present(focus) || dropped);
        if(collectible && !available) return;
        if(available) {
            if(dropped) {
                pickupPose=drops[focus].pose();
                drops[focus]={};
            } else {
                pickupPose=glm::translate(glm::mat4(1),bounds(focus).center);
                if(focus==MedicineA || focus==MedicineB)
                    pickupPose=glm::rotate(pickupPose,b6::bottleYaw[focus-MedicineA],glm::vec3(0,1,0));
            }
        }
        switch(focus) {
            case ServiceLift:
                lift.servicePending=true;
                break;
            case MedicineA: case MedicineB:
                picked[focus-MedicineA]=true;
                ++doses;
                message("Medicine collected. Press H to reduce fear.");
                break;
            case Lift:
                if(!lift.inCabin || lift.busy()) break;
                lift.selection=lift.below?Descent::Ground:
                    lift.power && lift.returned?Descent::Brick:Descent::Halls;
                medicinePressed=usePressed=lightPressed=reloadPressed=false;
                break;
            case Phone:
                call=Call::Answered;
                recordingTime=0.f;
                toastTime=0.f;
                break;
            case FuseA: case FuseB: case FuseC:
                quest.fuses[focus-FuseA]=true;
                message("Fuses recovered   /   "+std::to_string(quest.collected())+" of 3"); break;
            case Slip1: case Slip2: case Slip3:
                quest.slips[focus-Slip1]=true;
                message(quest.pieces()==3?"Receipt 013 restored. Open the log with J.":
                        "Receipt 013   /   "+std::to_string(quest.pieces())+" of 3"); break;
            case Badge: quest.badge=true;message("Staff badge 713   /   Mara Vale");break;
            case Breaker:
                if(quest.held()==0) { message("Find a fuse at a maintenance desk. Press J.");break; }
                ++quest.installed;
                lift.power=quest.installed==3;
                if(lift.power) {
                    hunter={};
                    smiler.stop();
                    call=Call::Silent;
                    message("Power restored. Return to lift 013.");
                }
                else message("Fuses installed   /   "+std::to_string(quest.installed)+" of 3");
                break;
            case Card: hasCard=true; message(u8"Keycard 013 added to inventory."); break;
            case Torch: hasTorch=true; message(u8"Flashlight picked up. Press F to turn it on."); break;
            case BrickCells:
                tookBrickCells=brickSpare=true;
                message("AA batteries collected. Press R to reload the flashlight.");
                break;
            case Vinyl:
                hasVinyl=true;
                message("Vinyl record collected. Place it on the gramophone in B5.");
                break;
            case BrickKey:
                hasBrickKey=true;
                message("Old key collected.");
                break;
            case Gramophone:
                if(!present(Gramophone)) break;
                if(!hasVinyl) { message("Find a vinyl record first."); break; }
                hasVinyl=false;
                recordPlaced=true;
                message("The record starts to play.");
                break;
            case Cells: tookCells=spare=true; message(u8"Batteries picked up. Press R to replace them."); break;
            case Till:
                if(closed && lift.returned) { quest.finish(); toastTime=0; }
                else { closed=true; message("Register 02 closed."); }
                break;
            case Reader:
                if(!closed) message(u8"Close register 02 first.");
                else if(!hasCard) message(u8"You need keycard 013.");
                else { lift.scanCard(); message(u8"Access granted. Door opening."); }
                break;
            case Door:message(u8"Use the reader next to the door."); break;
            default:message(u8"Move closer and aim at the object."); break;
        }
        if(available && !present(focus)) pickup=focus;
        if(!present(focus) || quest.debrief) focus=Nothing;
        for(int i=0;i<EndTargets;++i) if(!present(static_cast<Target>(i))) marker[i]=false;
    }
    void update(float dt,glm::vec3 eye,const glm::mat4& view,
                const station::Entrance& entrance,int level,bool grounded=true) {
        if(paused()) return;
        pickup=Nothing;
        for(auto& d:drops) if(d.active()) d.advance(dt);
        time+=dt;
        toastTime=glm::max(0.f,toastTime-dt);
        focus=Nothing;
        if(!lift.below || lift.busy() || lift.power) {
            if(lift.power || call!=Call::Finished) call=Call::Silent;
        } else if(call==Call::Answered) {
            recordingTime+=dt;
            if(recordingTime>=9.3f) call=Call::Finished;
        } else if(call==Call::Silent && b6::pastLiftRoom(eye)) {
            call=Call::Ringing;
            ringTime=0.f;
            message("A phone is ringing back by the lift.");
        } else if(call==Call::Ringing) {
            ringTime=std::fmod(ringTime+dt,ringPeriod);
        }
        if(level>=station::firstLevel) {
            // The third row of the view matrix points away from the viewing direction.
            const auto dir=glm::normalize(-glm::vec3(view[0][2],view[1][2],view[2][2]));
            // The crosshair follows the animated eye. AI and doors use the body.
            const auto sight=glm::vec3(glm::inverse(view)[3]);
            const auto p=sight+glm::vec3(0,lift.depth,0);
            for(bool& visible:marker) visible=false;
            if(!lift.below && !lift.busy()) {
                aim(sight,dir,entrance);
            }
            if(!lift.busy()) {
                if(lift.inCabin && grounded &&
                   p.z>9.20f && p.z<11.63f && std::abs(p.x-20.31f)<1.86f &&
                   ray(p,dir,bounds(Lift))<=reach &&
                   ray(p,dir,bounds(Lift))<ray(p,dir,{{18.93f,1.01f,11.14f},{.375f,.82f,.375f}}))
                    focus=Lift;
                if(lift.below && !lift.power && p.z>-15.76f && ray(p,dir,bounds(Breaker))<=reach)
                    focus=Breaker; // The 2.30 m approach to the panel is unobstructed.
                // The wall phone can only be answered from the front.
                if(present(Phone) && p.x>b6::phoneMount.x && ray(p,dir,bounds(Phone))<=reach)
                    focus=Phone;
                aim07(p,dir,entrance);
                aimDrops(p,dir,entrance);
                if(grounded && focus==Nothing && lift.serviceDestination(eye)) focus=ServiceLift;
                if(usePressed) interact();
                if(lift.panelOpen()) return;
                lift.autoDoor(dt,eye,slide);
                recoverInaccessible();
                if(lift.inCabin && !complete) {
                    complete=true; message("Stockroom 013   /   Freight lift");
                }
            }
            encounter(dt,eye+glm::vec3(0,lift.depth,0),dir,entrance);
            if(hunter.caught) return;
        }
        if(medicinePressed) {
            if(!doses) message("No medicine. Check desk B.");
            else if(fear<=0.f) message("You are already calm.");
            else {
                --doses;
                fear=glm::max(0.f,fear-45.f);
                calm=8.f;
                message("Medicine taken. Fear reduced.");
            }
        }
        if(reloadPressed) {
            if(!hasTorch) message(u8"Look for the flashlight on the crate by the entrance.");
            else if(!spare && !brickSpare) message(u8"No spare batteries.");
            else if(charge>=100.f) message(u8"Battery already full.");
            else {
                if(spare) spare=false;
                else brickSpare=false;
                charge=100;
                message(u8"Batteries replaced.");
            }
        }
        if(lightPressed) {
            if(!hasTorch) message(u8"Pick up the flashlight by the entrance.");
            else if(charge<=0.f) message(u8"Flashlight empty. Press R to replace the batteries.");
            else lit=!lit;
        }
        if(lit) {
            charge=glm::max(0.f,charge-dt*(100.f/fullBatterySeconds));
            if(charge<=0.f) { lit=false; message(u8"Battery depleted."); }
        }
        if(!lowBattery()) flickerIn=2.f;
        else if(lit) {
            flickerIn-=dt;
            if(flickerIn<=0.f)
                flickerIn+=std::uniform_real_distribution<float>(2.5f,5.5f)(flickerRandom);
        }
        medicinePressed=usePressed=lightPressed=reloadPressed=false;
    }
    const char* objective() const {
        if(lift.phase==Descent::Closing) return "Doors closing";
        if(lift.phase==Descent::Travel) {
            if(Descent::extra(lift.destination)) return Descent::names[lift.destination];
            if(lift.destination==Descent::Ground) return "Ascending to G";
            if(lift.destination==Descent::Brick) return lift.ascending()?"Ascending to B5":"Descending to B5";
            return lift.ascending()?"Ascending to B6":"Descending to B6";
        }
        if(lift.phase==Descent::Opening) return lift.below?"B6   /   Backrooms":"G   /   Stockroom 013";
        if(lift.below) {
            if(lift.extraFloor) return lift.inCabin?"Move toward the lift door":Descent::names[lift.extraFloor];
            if(lift.brick) {
                if(lift.inCabin) return "B5   /   Exit the lift";
                if(recordPlaced) return "B5   /   Return to the lift";
                if(hasVinyl) return "B5   /   Play the record";
                return drops[Vinyl].active()?"Recover the dropped record":"B5   /   Find the vinyl record";
            }
            if(lift.power) return "Return to lift 013";
            if(drops[FuseA].active() || drops[FuseB].active() || drops[FuseC].active()) return "Recover the dropped fuse";
            if(quest.collected()==3) return "Install the fuses at the red panel";
            if(!quest.fuses[0]) return "B6   /   Find desk A";
            if(!quest.fuses[1]) return "B6   /   Find desk B";
            return "B6   /   Find desk C";
        }
        if(lift.returned && !lift.visitedBrick) {
            if(lift.exiting) return "Exit the lift";
            if(lift.inCabin) return "Take the lift to B5";
            return lift.unlocked()?"Enter lift 013":"Return to lift 013   /   B5";
        }
        if(lift.returned && !lift.inCabin && !lift.unlocked())
            return quest.ending!=Quest07::None?"Shift complete   /   Free roam":"Clock out at register 02";
        if(lift.exiting && lift.inCabin) return "Exit the lift";
        if(lift.inCabin) return "Use the lift in room 013";
        if(lift.unlocked()) return u8"Enter the stockroom";
        if(!closed) return u8"Close register 02";
        if(!hasCard) return u8"Find keycard 013";
        return u8"Scan your keycard at the stockroom";
    }
    const char* hint() const {
        if(lift.busy()) return "Wait for the doors to open.";
        if(lift.extraFloor==Descent::Mansion)
            return "Climb the main stairs and turn left for the library.";
        if(lift.extraFloor==Descent::Hospital)
            return "Follow the stairs to the wards. The second staircase is at the far end of the hall.";
        if(lift.extraFloor==Descent::Factory)
            return "Use the two staircases along the side of the main hall to reach both galleries.";
        if(lift.extraFloor==Descent::Metro)
            return "Follow the platform to the concourse. The car doors face the platform.";
        if(lift.extraFloor==Descent::Pool)
            return "Cross the pool to the stairs. Follow the service lift markers and press E to travel.";
        if(lift.extraFloor==Descent::Sewer)
            return "Stand on a glowing platform and press E to travel between levels.";
        if(lift.extraFloor) return "Return to the green light to take lift 013.";
        if(lift.below && lift.brick) {
            if(recordPlaced) return "Use the lift panel to return to the store.";
            if(hasVinyl) return "Aim at the gramophone and left-click or press E.";
            return drops[Vinyl].active()?"Collect the record where you dropped it.":"Look on the table by the digital clock.";
        }
        if(!lift.below && lift.returned && !lift.visitedBrick)
            return lift.inCabin && !lift.exiting?"Select B5 on the lift panel.":"Leave the cabin, scan 013 again and use the panel.";
        if(lift.below) return lift.power?"Follow the yellow 013 sign back to the lift.":quest.clue();
        if(lift.returned && !lift.inCabin && !lift.unlocked()) return "Use the middle screen at the checkout.";
        if(lift.exiting && lift.inCabin) return "Approach the door to open it again.";
        if(lift.inCabin) return "Aim below the 013 sign.";
        if(lift.unlocked()) return u8"Step through the doorway.";
        if(!closed) return u8"Turn left as you enter. Use the middle screen.";
        if(drops[Card].active()) return "Look for the keycard where you dropped it.";
        if(!hasCard) return u8"Check the crate at the far end of aisle 4, by the back wall.";
        return u8"The reader is next to the STAFF ONLY door.";
    }
    const char* prompt() const {
        switch(focus) {
            case MedicineA: case MedicineB:return "Collect medicine";
            case Lift:return "Choose floor";
            case FuseA: case FuseB: case FuseC:return "Take fuse";
            case Slip1: case Slip2: case Slip3:return "Take receipt fragment";
            case Badge:return "Take staff badge";
            case Breaker:return quest.held()?"Install fuse":"Check fuse panel";
            case Phone:return "Answer phone";
            case Card:return u8"Pick up keycard 013";
            case Torch:return u8"Pick up flashlight";
            case Cells: case BrickCells:return u8"Take spare batteries";
            case Vinyl:return "Pick up vinyl record";
            case BrickKey:return "Pick up old key";
            case ServiceLift:return "Use service lift";
            case Gramophone:return hasVinyl?"Place record and play":"Check gramophone";
            case Till:return closed?(quest.evidence()?"Clock out both employees":"Clock out"):"Close register 02";
            case Reader:return u8"Scan keycard";
            case Door:return u8"Check door";
            default:return "";
        }
    }
};
}
