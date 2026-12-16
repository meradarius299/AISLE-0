#include "TownCollision.hpp"
#include <cassert>
#include <iostream>

int main() {
    using namespace gps;
    TownCollision town(42);
    assert(!town.freeAt({station::parkedCar.x,station::parkedCar.z},3));
    bool seen[Traffic::parked]={};
    for(unsigned seed=1;seed<=32;++seed) {
        Traffic t;
        t.chooseModels(seed);
        for(int i=0;i<Traffic::count;++i) {
            assert(t.lineup[i]>=0 && t.lineup[i]<Traffic::parked);
            for(int j=0;j<i;++j) assert(t.lineup[i]!=t.lineup[j]);
            seen[t.lineup[i]]=true;
            const auto& d=t.spec(i);
            assert(d.frontZ<0 && d.rearZ>0 && d.lampReach<d.halfLength && d.tailReach<d.halfLength);
            assert(d.wheelX<d.halfWidth && d.wheelRadius>0 && d.rearScale>0);
        }
        for(int step=0;step<300;step++)
            t.update(1.f/60,{0,1.7f,0},TownCollision::playerRadius);
        town.syncTraffic(t);
        for(int i:{0,2}) {
            const auto& car=t.cars[i];
            const auto pos=Traffic::pose(car.s).pos;
            assert(car.braking && car.speed==0);
            assert(std::abs(std::abs(pos.y)-t.spec(i).halfLength-2.75f)<.01f);
            bool found=false;
            for(const auto& b:town.obstacles()) {
                if(b.kind!=TownCollision::Kind::Car || glm::length((b.lo+b.hi)*.5f-pos)>.001f) continue;
                assert(glm::length((b.hi-b.lo)*.5f-glm::vec2(t.spec(i).halfWidth,t.spec(i).halfLength))<.001f);
                found=true;
            }
            assert(found);
        }
        for(int step=0;step<60;step++)
            t.update(1.f/60,{-6,1.7f,0},TownCollision::playerRadius);
        assert(t.cars[0].speed>0 && t.cars[2].speed>0);
    }
    for(bool used:seen) assert(used);
    std::cout<<"Passenger fleet, brakes, crossing and collisions OK\n";
}
