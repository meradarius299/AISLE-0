#include "Checkpoint07.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <cassert>
#include <iostream>
#include <queue>
#include <algorithm>
#include <chrono>
using namespace gps;
using V=glm::vec3;
using S=Shift;
int main() {
    station::Entrance entry;
    S s;
    auto hit=[&](V from,S::Target id,bool e=true) {
        V to=S::bounds(id).center;
        to.y-=s.lift.depth; from.y-=s.lift.depth;
        s.usePressed=e;
        s.update(.04f,from,glm::lookAt(from,to,V(0,1,0)),entry,3);
    };
    auto take=[&](S::Target id) {
        V p=S::bounds(id).center;
        p.y=1.84f;p.z+=.85f;
        hit(p,id,false);assert(s.focus==id);
        hit(p,id);assert(!s.present(id));
    };
    for(float dx:{-.24f,0.f,.28f,.55f}) {
        hit({15.123f+dx,1.84f,-1.62f},S::Slip1,false);
        assert(s.focus==S::Slip1);
    }
    hit({13.86f,1.84f,-2.46f},S::Slip1);
    assert(!s.quest.slips[0]);
    take(S::Slip1);take(S::Torch);
    auto slot=std::filesystem::temp_directory_path()/("aisle07-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    assert(save07::save(s,slot));
    S recovered;assert(save07::load(recovered,slot));
    assert(recovered.quest.slips[0] && recovered.hasTorch && !recovered.lift.below);
    s.complete=s.lift.inCabin=s.closed=s.hasCard=true;s.slide=1;
    hit({20.85f,1.84f,10},S::Slip2);
    assert(s.quest.slips[1]);
    s.lift.below=true;s.lift.depth=18;
    s.lit=true; s.charge=16.75f;
    s.toggleJournal();float time=s.time;
    hit({25.141f,1.84f,3.6f},S::FuseA);
    assert(s.quest.collected()==0 && s.time==time && s.charge==16.75f);
    s.toggleJournal();
    // Independently check all target positions on a 10 cm walking grid.
    bool seen[280][300]={};
    auto p=[](int x,int z){return V(7.f+.1f*x,1.84f,-17.f+.1f*z);};
    std::queue<std::pair<int,int>> q;
    q.emplace(133,269);seen[133][269]=true;
    while(!q.empty()) {
        auto [x,z]=q.front();q.pop();
        assert(x>0 && z>0 && x<279 && z<299);
        for(auto delta:{glm::ivec2(0,1),{0,-1},{1,0},{-1,0}}) {
            int a=x+delta.x,b=z+delta.y;
            if(!seen[a][b] && Descent::freeAt(p(a,b),1,.25f)) {
                seen[a][b]=true;q.emplace(a,b);
            }
        }
    }
    for(auto id:{S::FuseA,S::FuseB,S::FuseC,S::Badge,S::Slip3,S::Breaker}) {
        V eye=S::bounds(id).center;eye.y=1.84f;eye.z+=.85f;
        assert(seen[int(std::round((eye.x-7)*10))][int(std::round((eye.z+17)*10))]);
        hit(eye,id,false);assert(s.focus==id);
    }
    auto fit=[&](){hit({24.31,1.84,-14.16},S::Breaker);};
    fit();assert(!s.lift.power && s.quest.installed==0);
    S start=s;
    int order[]={S::FuseA,S::FuseB,S::FuseC};
    do {
        s=start;
        for(int i=0;i<3;i++) {
            auto id=static_cast<S::Target>(order[i]);
            take(id);
            hit({0,1.84,0},id);assert(s.quest.collected()==i+1);
            fit();assert(s.quest.held()==0 && s.quest.installed==i+1);
            assert(s.lift.power==(i==2));
            if(i==0) {
                take(S::Badge);
                assert(save07::save(s,slot));
                S check;assert(save07::load(check,slot));
                assert(check.lift.depth==0 && !check.lift.below && check.quest.installed==1 &&
                       check.quest.collected()==1 && check.quest.badge && check.charge==s.charge &&
                       check.lit && !check.lift.inCabin && !check.lift.unlocked());
                s=check;
                hit({21.05f,1.84f,7.45f},S::Reader);
                hit({20.31f,1.84f,10.f},S::Lift,false);
                hit({20.31f,1.84f,10.f},S::Lift);
                assert(s.lift.panelOpen() && !s.chooseFloor(Descent::Brick));
                assert(s.chooseFloor(Descent::Halls) && s.lift.busy());
                for(int frame=0;frame<150 && s.lift.busy();++frame)
                    s.lift.advance(.05f,s.slide);
                assert(s.lift.below && !s.present(id));
            }
        }
    } while(std::next_permutation(order,order+3));
    take(S::Slip3);assert(s.quest.evidence());
    assert(save07::save(s,slot) && save07::load(recovered,slot));
    assert(!recovered.lift.below && recovered.lift.returned && recovered.present(S::Till));
    s.lift.below=false;s.lift.depth=0;s.lift.returned=true;
    S before=s;
    for(int mask=0;mask<16;mask++) {
        s=before;
        for(int i=0;i<3;i++)s.quest.slips[i]=(mask&(1<<i))!=0;
        s.quest.badge=(mask&8)!=0;
        hit({16.16,1.84,-6.09},S::Till);
        assert(s.quest.debrief && s.paused());
        assert(s.quest.ending==(mask==15?Quest07::Together:Quest07::Alone));
    }
    assert(save07::save(s,slot));assert(save07::load(recovered,slot));
    assert(recovered.lift.returned && recovered.quest.ending==Quest07::Together);
    std::ofstream(slot)<<"AISLE07v1 1 1";
    assert(!save07::load(recovered,slot) && recovered.quest.evidence());
    std::filesystem::remove(slot);
    std::cout<<"07 OK: 6 fuse orders, 16 endings cases, walkability, blocked ray, pause, save/restore and truncated file.\n";
}
