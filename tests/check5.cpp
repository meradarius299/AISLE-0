#include "Shift.hpp"
#include "TownCollision.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <cassert>
#include <iostream>
#include <queue>
using namespace gps;
using V=glm::vec3;
using S=Shift;
int checks=0;
#define CHECK(e) do{++checks;if(!(e)){std::cerr<<"FAIL line "<<__LINE__<<" " #e "\n";return 1;}}while(false)
int main(){
    station::Entrance entry;
    S s;
    auto step=[&](V from, V to, bool press=false, int level=3, float dt=.05f) {
        s.usePressed=press;
        s.update(dt,from,glm::lookAt(from,to,V(0,1,0)),entry,level);
    };
    const V camera[]={{20.93f,1.84f,2.86f},{15.18f,1.84f,-1.89f},{16.5f,1.84f,-6.43f},
        {16.16f,1.84f,-6.09f},{21.05f,1.84f,7.45f},{20.31f,1.84f,7.12f}};
    auto hit=[&](S::Target id,bool press=true,int level=3,float dt=.05f){
        step(camera[id],S::bounds(id).center,press,level,dt);
    };
    TownCollision collision(42.f);
    auto free=[&](float x,float z,int lv=3){return collision.freeAt({x,z},lv);};
    S::Bounds cube{{0,0,0},{1,1,1}};
    CHECK(S::ray({-3,0,0},{1,0,0},cube)==2);
    CHECK(S::ray({2,0,0},{0,0,1},cube)==S::miss);
    CHECK(S::ray({0,0,4},{0,0,1},cube)==S::miss);
    CHECK(S::ray({0,0,4},{0,0,-1},cube)==3);
    CHECK(S::ray({0,0,0},{0,0,1},cube)==0);
    for(int i=0;i<6;i++) {
        CHECK(free(camera[i].x,camera[i].z));
        auto id=static_cast<S::Target>(i);
        hit(id,false);CHECK(s.focus==id);
        hit(id,true,1);CHECK(s.focus==S::Nothing && s.present(id));
    }
    // Occlusion by a wall, shelf or storefront.
    step({13.87f,1.8f,-2.65f},S::bounds(S::Torch).center,true);
    CHECK(!s.hasTorch && !s.marker[S::Torch]);
    step({19.36f,1.65f,3.6683f},S::bounds(S::Card).center,true);
    CHECK(!s.hasCard && !s.marker[S::Card]);
    step({21.16f,1.62f,9.52f},S::bounds(S::Reader).center,true);
    CHECK(s.focus==S::Nothing && !s.lift.unlocked() && !s.marker[S::Reader]);
    step({21.f,1.65f,.4f},S::bounds(S::Card).center,true);
    CHECK(!s.hasCard && s.focus==S::Nothing);
    step({15.3f,1.84f,-1.9f},{15.3f,1.84f,.3f},true);
    CHECK(!s.hasTorch);
    CHECK(!free(14.964f,-2.65f) && free(14.964f,-2.65f,1));
    CHECK(!free(20.31f,8.76f) && free(20.31f,8.76f,1));
    CHECK(collision.groundHeight({20.31f,0.f,10.f},3)==.19f);
    // Test both objective orders and entry detection.
    for(int order=0;order<2;++order) {
        s=S{};collision.syncService(0);
        hit(S::Reader);CHECK(!s.lift.unlocked());
        hit(order?S::Card:S::Till);
        hit(S::Reader);CHECK(!s.lift.unlocked());
        hit(order?S::Till:S::Card);
        CHECK(s.closed && s.hasCard && !s.lift.unlocked());
        hit(S::Door); CHECK(!s.lift.unlocked());
        hit(S::Reader); CHECK(s.lift.unlocked() && s.slide>0 && s.slide<1 && !s.complete);
        for(int i=0;i<28;i++) {
            collision.syncService(s.slide);
            collision.syncTraffic(Traffic{});
            auto door=station::service(s.slide);
            CHECK(!free(door.x,door.z));
            CHECK(free(20.31f,8.76f)==(s.slide*1.32f>=.655f+.25f));
            hit(S::Door,false);
        }
        CHECK(s.slide==1.f && !s.complete);
        V p{20.31f,1.84f,7.6f};
        for(int i=0;i<22;i++) {
            p=collision.move(p,p+V(0,0,.1f),3);
            step(p,{20.31f,1.8f,11.75f});
            CHECK(s.complete==(p.z>9.15f));
        }
        CHECK(p.z>9.6f && s.complete && !s.hasTorch);
        CHECK(!free(21.75f,10.8f) && !free(18.93f,11.14f));
        for(int i=0;i<21;i++) p=collision.move(p,p-V(0,0,.1f),3);
        CHECK(p.z<8.f && s.complete);
    }
    for(int fps : {10,30,60,144}) {
        s=S{};s.lightPressed=true;hit(S::Cells);
        CHECK(!s.lit && s.spare && !s.present(S::Cells));
        s.reloadPressed=true;hit(S::Torch,false);CHECK(s.spare);
        hit(S::Torch);CHECK(s.hasTorch && !s.present(S::Torch));
        s.charge=100;s.reloadPressed=true;hit(S::Cells);CHECK(s.spare);
        s.charge=40;s.lightPressed=true;
        for(int i=0;i<fps*10;i++) hit(S::Cells,false,3,1.f/fps);
        CHECK(s.lit && std::abs(s.charge-(40.f-10.f/3.f))<.01f);
        float start=s.charge;
        s.toggleInventory();
        for(int i=0;i<fps*3;i++) hit(S::Cells,false,3,1.f/fps);
        CHECK(!s.paused() && std::abs(s.charge-(start-1.f))<.01f);
        s.toggleInventory();
        start=s.charge;
        s.lightPressed=true;hit(S::Card,false);CHECK(!s.lit && s.charge==start);
        s.lightPressed=true; s.charge=15.1f;
        bool flickered=false;
        for(int i=0;i<fps*6;i++) {
            hit(S::Card,false,3,1.f/fps);
            CHECK(s.lit && (s.charge<15.f || s.beamOn()));
            flickered|=!s.beamOn();
        }
        CHECK(flickered && std::abs(s.charge-13.1f)<.01f);
        s.charge=.01f;hit(S::Card,false);
        CHECK(!s.lit && s.charge==0.f);
        s.reloadPressed=true;hit(S::Cells);CHECK(!s.spare && s.charge==100.f);
        hit(S::Cells);CHECK(!s.spare && s.tookCells);
        s.charge=57.f;s.reloadPressed=true;hit(S::Cells);CHECK(s.charge==57.f);
    }
    // Check each interaction point using a 10 cm walking grid.
    for(int open=0;open<2;open++) {
        for(int i=0;i<40;i++) entry.update(.05f,{14,1.8f,0},3);
        collision.syncEntrance(entry);collision.syncService(float(open));
        bool seen[121][221]={};std::queue<std::pair<int,int>> q;
        q.emplace(0,100);seen[0][100]=true;
        while(!q.empty()) {
            auto [i,j]=q.front();q.pop();
            for(auto delta : {glm::ivec2{0,1},{0,-1},{1,0},{-1,0}}) {
                int a=i+delta.x,b=j+delta.y;
                if(a<0 || b<0 || a>120 || b>220 || seen[a][b]) continue;
                if(free(12.f+a*.1f,b*.1f-10.f)) {seen[a][b]=true;q.emplace(a,b);}
            }
        }
        for(auto p:camera) CHECK(seen[int(std::round((p.x-12)*10))][int(std::round((p.z+10)*10))]);
        CHECK(seen[83][200]==bool(open));
    }
    std::cout<<"05 | "<<checks<<" checks passed. Ray, inventory, two quest orders, battery, animation, walkable route.\n";
}
