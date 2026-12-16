#include "Descent.hpp"
#include "Footsteps.hpp"
#include <iostream>
#include <vector>
#include <algorithm>
#include <stdexcept>

using namespace gps;
using V=glm::vec3;

static void require(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}

static void crossPool() {
    Descent lift;
    lift.below=true;
    lift.extraFloor=Descent::Pool;
    Footsteps feet;
    V p(20.31f,.19f,7.44f);
    int splashes=0;
    float deepest=0;
    // Walk straight through both railings and up the stairs without jumping.
    for(int direction:{-1,1}) {
        const float target=direction<0?-63.f:7.44f;
        while(std::abs(target-p.z)>.001f) {
            const auto dt=1.f/60.f;
            const float factor=lift.speedFactor();
            auto next=p;
            next.z+=direction*std::min(std::abs(target-p.z),2.5f*factor*dt);
            const float oldHeight=lift.support.walk;
            const auto after=lift.moveLayered(p,next,1.f,.25f);
            require(glm::distance(after,next)<.001f,"Obstructed pool crossing");
            require(std::abs(oldHeight-lift.support.walk)<.25f,"Vertical snap on pool stairs");
            const unsigned last=feet.count;
            feet.advance(dt,after-p,true,false,factor);
            feet.updateWater(dt,lift.waterDepth(),after,last!=feet.count);
            if(feet.splash) ++splashes;
            deepest=std::max(deepest,feet.water);
            if(feet.water>.45f) require(lift.speedFactor()<.7f,"Missing water resistance");
            p=after;
        }
        require(feet.water==0 && lift.speedFactor()==1.f,"Water persisted on dry ground");
    }
    require(splashes>20 && deepest>.6f,"Missing wading effects");
}

static void explore(int floor) {
    if(floor==Descent::Pool) crossPool();
    Descent lift;
    lift.extraFloor=floor;
    lift.below=lift.inCabin=lift.power=true;
    constexpr float radius=.25f;
    const auto& map=floorNav::layers(floor);
    require(std::is_sorted(map.begin(),map.end(),[](auto& a,auto& b){return a.cell<b.cell;}),
            "Unsorted navigation grid");
    auto walk=[&](V from,V to,float door=1.f) {
        return lift.moveLayered(from,to,door,radius);
    };
    V cabin(20.31f,.19f,10.15f),hall(20.31f,.19f,7.44f);
    require(walk(cabin,hall,0.f).z>8.76f,"Walked through a closed door");
    auto entrance=walk(cabin,hall);
    require(glm::distance(entrance,hall)<.001f,"Cannot leave the cabin");
    require(glm::distance(walk(entrance,cabin),cabin)<.001f,"Cannot return to the cabin");
    for(float side:{-.36f,0.f,.36f}) {
        V offset(side,0,0);
        auto p=walk(cabin+offset,hall+offset);
        require(glm::distance(p,hall+offset)<.001f,"Blocked doorway");
        require(glm::distance(walk(p,cabin+offset),cabin+offset)<.001f,"Blocked return");
    }
    const auto* start=floorNav::at(floor,hall,.19f);
    require(start && start!=&floorNav::landing,"Missing floor at entrance");
    const int stride=floor==7?960:3000;
    auto position=[&](const floorNav::Layer& a) {
        const float ox=floor==7?-11.85f:-99.69f;
        const float oz=floor==7?8.88f:floorNav::gridOriginZ;
        return V(ox+float(a.cell%stride)*.08f,a.surface,oz-float(a.cell/stride)*.08f);
    };
    std::vector<bool> reached(map.size());
    std::vector<const floorNav::Layer*> queue;
    auto add=[&](const floorNav::Layer* next) {
        const size_t j=next-map.data();
        if(!reached[j]) {
            reached[j]=true;
            queue.push_back(next);
        }
    };
    add(start);
    for(size_t j=0;j<queue.size();++j) {
        const auto* layer=queue[j];
        const V p=position(*layer);
        require(layer->ceiling-layer->walk>=1.85f,"Insufficient headroom");
        require(floorNav::at(floor,p,layer->surface)==layer,"Invalid navigation sample");
        for(V delta:{V(.08f,0,0),V(-.08f,0,0),V(0,0,.08f),V(0,0,-.08f)}) {
            const V q=p+delta;
            const auto* next=floorNav::at(floor,q,layer->surface);
            if(!next || next==&floorNav::landing || reached[next-map.data()]) continue;
            lift.support=*layer;
            if(glm::distance(walk(p,q),q)>.001f || lift.support.cell!=next->cell) continue;
            require(glm::distance(walk(q,p),p)<.001f && lift.support.cell==layer->cell,
                    "One-way step");
            add(next);
        }
        lift.support=*layer;
        const auto* pad=lift.serviceDestination(p);
        if(pad) {
            V eye=p+V(0,1.65f,0);
            require(lift.transfer(eye),"Missing service lift destination");
            const auto* dst=floorNav::at(floor,eye,lift.support.surface);
            require(dst && dst!=&floorNav::landing,"Invalid service lift landing");
            require(lift.transfer(eye) && glm::distance(eye,p+V(0,1.65f,0))<1.f,
                    "Cannot return from service lift");
            add(dst);
        }
    }
    std::cout<<"B"<<floor<<" reachable "<<queue.size()<<"/"<<map.size()<<std::endl;
    if(queue.size()!=map.size()) {
        for(size_t i=0;i<map.size();++i) if(!reached[i]) {
            V p=position(map[i]);
            std::cerr<<"First unreachable point "<<p.x<<" "<<p.y<<" "<<p.z<<"\n";
            break;
        }
        throw std::runtime_error("Disconnected room");
    }
}

int main() {
    int failures=0;
    for(int f:{1,2,3,4,7,8,9,10}) {
        try { explore(f); }
        catch(const std::exception& e) { std::cerr<<"B"<<f<<" "<<e.what()<<"\n"; ++failures; }
    }
    return failures;
}
