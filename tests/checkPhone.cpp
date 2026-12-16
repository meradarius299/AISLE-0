#include "Checkpoint07.hpp"
#include <chrono>
#include "Player.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <cassert>
#include <iostream>
using namespace gps;
using V=glm::vec3;
int main() {
    station::Entrance entry;
    for(int fps: {10,30,60,144}) {
        float dt=1.f/fps;
        Shift s;
        auto& lift=s.lift;
        auto press=[&](V from,Shift::Target to,bool ground=true) {
            V target=Shift::bounds(to).center;
            from.y-=lift.depth; target.y-=lift.depth;
            s.usePressed=true;
            s.update(dt,from,glm::lookAt(from,target,V(0,1,0)),entry,3,ground);
        };
        auto ride=[&](bool down) {
            assert(lift.panelOpen() && s.paused() && !lift.busy());
            assert(s.chooseFloor(down?Descent::Halls:Descent::Ground));
            assert(lift.busy());
            for(int i=0;i<fps*7 && lift.busy();++i) {
                float old=lift.depth;
                lift.advance(dt,s.slide);
                assert(down?lift.depth>=old:lift.depth<=old);
                if(lift.depth>0 && lift.depth<18) assert(s.slide==0);
                assert(lift.depth>=0 && lift.depth<=18);
            }
            assert(!lift.busy() && s.slide==(down?0.f:1.f) && lift.below==down);
            assert(lift.depth==(down?18.f:0.f));
        };
        V cab(20.31,1.84,9.76);
        auto waitAt=[&](V eye,float seconds) {
            for(int j=0;j<int(fps*seconds);j++)
                s.update(dt,eye,glm::lookAt(eye,eye+V(0,0,-1),V(0,1,0)),entry,3);
        };

        const V front(21.05f,1.84f,7.45f);
        const V handset(19.88f,1.84f,4.90f);
        const V approach(20.31f,1.84f,9.42f);
        const auto slot=std::filesystem::temp_directory_path()/("aisle-call-"+std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
        using Call=Shift::Call;
        s.closed=s.hasCard=true;
        press(front,Shift::Reader);
        waitAt(front,1);
        assert(lift.unlocked() && s.collisionSlide()==1);
        Shift restored;
        assert(save07::save(s,slot) && save07::load(restored,slot));
        assert(restored.hasCard && !restored.lift.unlocked());
        waitAt(front,3.2f);
        assert(!lift.unlocked() && s.collisionSlide()==0 && s.slide>0);
        waitAt(front,1);
        press(front,Shift::Reader);
        waitAt(front,1);
        waitAt({20.31,1.84,8.85},5);
        assert(s.slide==1.f);
        waitAt(cab,1);assert(s.slide==0 && s.complete && lift.inCabin);
        press(cab,Shift::Lift,false);assert(!lift.busy());
        press(cab,Shift::Lift);assert(!save07::save(s,slot));ride(true);
        waitAt(cab,1);assert(s.slide==0 && !lift.power);
        waitAt(approach,1);assert(s.slide==1);
        waitAt({20.31,1.84,7},1);assert(s.slide==0 && !lift.inCabin);
        waitAt({20.31,1.84,7.7},1);assert(s.slide==1);
        waitAt(cab,1);press(cab,Shift::Lift);ride(false);
        assert(!lift.returned);
        waitAt(cab,6);assert(s.slide==0);
        waitAt(approach,1);assert(s.slide==1);
        waitAt(front,1);assert(!lift.unlocked() && !lift.inCabin);
        press(front,Shift::Reader);waitAt(front,1);waitAt(cab,1);
        press(cab,Shift::Lift);ride(true);
        waitAt(cab,1);waitAt(approach,1);
        waitAt(handset,1);assert(s.call==Call::Silent);
        waitAt({20.31,1.84,0},1);
        assert(s.call==Call::Ringing);
        press({18.1,1.84,4.9},Shift::Phone);assert(s.call==Call::Ringing);
        s.lit=s.hasTorch=true;
        float ring=s.ringTime,charge=s.charge;
        s.toggleJournal();waitAt(handset,1);s.toggleJournal();
        assert(s.ringTime==ring && s.charge==charge);
        s.toggleInventory();waitAt(handset,1);s.toggleInventory();
        assert(s.ringTime!=ring && s.charge<charge);
        assert(save07::save(s,slot) && save07::load(restored,slot));
        assert(restored.call==Call::Silent && !restored.lift.below && restored.slide==0);
        assert(!restored.lift.inCabin && !restored.lift.unlocked() && restored.lift.depth==0);
        press(handset,Shift::Phone);assert(s.call==Call::Answered);
        waitAt(handset,2);assert(std::string(s.phoneSubtitle())=="Find the three fuses.");
        s.toggleJournal();waitAt(handset,4);s.toggleJournal();
        assert(std::string(s.phoneSubtitle())=="Find the three fuses.");
        waitAt(handset,2);assert(std::string(s.phoneSubtitle())=="Put them in the electrical panel.");
        waitAt(handset,3);assert(std::string(s.phoneSubtitle())=="That will turn the power back on.");
        assert(save07::save(s,slot) && save07::load(restored,slot));
        assert(restored.call==Call::Silent && !restored.smiler.seen);
        waitAt(handset,3);assert(s.call==Call::Finished);
        assert(save07::save(s,slot) && save07::load(restored,slot));
        assert(restored.call==Call::Finished && !restored.present(Shift::Phone));
        assert(save07::save(restored,slot) && save07::load(restored,slot));
        std::filesystem::remove(slot);
        V route[]={cab,{20.31,1.84,7},{20.31,1.84,-4.7},{17.88,1.84,-5.95},
                   {17.88,1.84,-10.65},{24.31,1.84,-11},{24.31,1.84,-14.02}};
        V p=cab;
        for(auto q:route) {
            p=lift.move(p,q,1,.25f);
            if(glm::length(q-p)>.002f) std::cerr<<p.x<<" "<<p.z<<" vs "<<q.x<<" "<<q.z<<"\n";
            assert(glm::length(q-p)<.002f);
        }
        for(auto id:{Shift::FuseA,Shift::FuseB,Shift::FuseC}) {
            auto eye=Shift::bounds(id).center;eye.y=1.84f;eye.z+=.93f;
            press(eye,id);press(p,Shift::Breaker);
        }
        assert(lift.power);
        for(int i=5;i>=0;i--) {
            p=lift.move(p,route[i],1,.25f);
            assert(glm::length(p-route[i])<.002f);
        }
        assert(lift.move(cab,{20.31,1.84,3.f},0,.25f).z>8.76f);
        assert(lift.move(cab,{20.31,1.84,18.f},1,.25f).z<11.63f);
        assert(lift.move({20.31,1.84,-4.7},{20.31,1.84,-12},1,.25f).z>-7.3f);
        for(float depth : {0.f,18.f}) {
            for(float z:{8.28f,8.73f,9.97f,11.28f,3.8f}) {
                V q(20.31f,1.84f-depth,z);
                Camera c(q,q+V(0,0,-1),V(0,1,0));
                Player pl(c);
                Descent test;test.below=depth>0;test.depth=depth;
                float high=q.y;
                for(int i=0;i<2*fps;++i) {
                    PlayerInput input;input.jumpPressed=i==0;
                    float roof=test.ceiling(q,3,.25f);
                    pl.updateHeight(input,dt,.19f-depth,roof);
                    high=glm::max(high,c.getPosition().y);
                    assert(c.getPosition().y<=roof-.199f);
                }
                assert(pl.grounded() && std::abs(c.getPosition().y-q.y)<.001f);
                assert(high>q.y+.4f);
                if(z==3.8f && !depth) assert(high>2.8f);
            }
        }

        const V entryEye(station::doorX,1.827f,0.f);
        Camera camera(entryEye,entryEye+V(1,0,0),V(0,1,0));
        Player player(camera);
        Descent surface;
        float peak=entryEye.y;
        for(int i=0;i<fps;++i) {
            PlayerInput input;input.jumpPressed=i==0;
            player.updateHeight(input,dt,.177f,surface.ceiling(entryEye,3,.25f));
            peak=glm::max(peak,camera.getPosition().y);
        }
        assert(player.grounded() && std::abs(peak+.20f-station::entranceClearance)<.001f);
        assert(s.call==Call::Silent && s.lift.power);
        waitAt(approach,1);waitAt(cab,1);
        press(cab,Shift::Lift);ride(false);assert(lift.returned);
        waitAt(cab,6);waitAt(approach,1);assert(s.slide==1);
        std::cout<<fps<<" FPS OK. Scans, lift, late exit, phone, save, pause, power and ceiling.\n";
    }
}
