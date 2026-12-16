#include "Soundscape.hpp"
#include <cassert>
#include <cmath>

using namespace gps;
using namespace gps::sound;
int main() {
    const V street(10.f,1.84f,0.f),shop(16.f,1.84f,0.f);
    const auto urban=rainMix(street,0,false,false,.56f,1);
    const auto storm=rainMix(street,0,false,false,1,1);
    assert(urban.urban>0 && urban.roof==0 && urban.drips==0);
    assert(storm.roof>urban.urban && storm.urban==0 && storm.drips==0);
    for(float wet:{.56f,1.f}) {
        const auto inside=rainMix(shop,0,true,false,wet,1);
        assert(inside.drips>0 && inside.roof==0 && inside.urban==0);
        const V atDoor(station::doorX,1.84f,0);
        const auto threshold=rainMix(atDoor,1,true,false,wet,1);
        assert(threshold.urban+threshold.roof>0 && threshold.drips>0 && threshold.drips<inside.drips);
        assert(rainMix(atDoor,0,true,false,wet,1).drips==inside.drips);
        assert(rainMix(shop,0,true,false,wet,.5f).drips==inside.drips*.5f);
        assert(rainMix(shop,0,true,false,wet,0).drips==0);
    }
    assert(rainMix(shop,1,true,false,0,1).drips==0);
    V ear(20.31f,1.84f,5.f), forward(0,0,-1);
    auto left=spatial({-2,0,-1},5), right=spatial({2,0,-1},5);
    assert(left.left>left.right && right.right>right.left);
    assert(std::abs(left.left-right.right)<.0001f);
    assert(spatial({0,0,-3},5).left>spatial({0,0,-8},5).left);
    assert(spatial({0,0,3},5).cutoff<spatial({0,0,-3},5).cutoff);
    assert(std::isfinite(spatial(V(0),5).left));

    Shift s;
    assert(surface(s.lift,{1,1,1})==Street && surface(s.lift,ear)==Tile);
    s.lift.inCabin=true;
    assert(surface(s.lift,ear)==Metal);
    s.lift.inCabin=false;
    s.lift.below=true;
    s.lift.brick=true;
    assert(surface(s.lift,ear)==Brick && surface(s.lift,{20,1,2})==Carpet);
    s.lift.brick=false;
    assert(surface(s.lift,ear)==Carpet);
    assert(surface(Descent{},{14.85f,1,0})==Carpet);
    const Surface floors[]={Tile,Street,Metal,Tile,Street,Brick,Carpet,Wood,Brick,Tile,Metal};
    for(int i=1;i<=Descent::Last;i++) {
        Descent lift;
        lift.below=true;
        lift.brick=i==Descent::Brick;
        if(Descent::extra(i)) lift.extraFloor=i;
        assert(surface(lift,ear)==floors[i]);
        lift.inCabin=true;
        assert(surface(lift,ear)==Metal);
    }
    StepVariation variation;
    for(int i=0;i<100;i++) {
        int previous=variation.take;
        int take=variation.next();
        assert(take>=0 && take<3 && take!=previous);
        float pitch=variation.pitch();
        assert(pitch>=.94f && pitch<=1.055f);
    }

    for(int fps:{30,60,144,240}) {
        const float dt=1.f/fps;
        Footsteps feet;
        for(int i=0;i<fps*3;i++) feet.advance(dt,V(0,-dt,0),true,false);
        assert(feet.count==0 && !feet.running);
        for(int i=0;i<fps*3;i++) feet.advance(dt,V(0,0,-2.5f*dt),true,false);
        assert(feet.count==6 && !feet.running);
        for(int i=0;i<fps;i++) feet.advance(dt,V(0,0,-5.f*dt),false,false);
        assert(feet.count==6 && !feet.running);
        feet.advance(dt,V(0),true,false);
        assert(feet.landed);
        feet.advance(dt,V(0),true,false);
        assert(!feet.landed && !feet.noiseRadius);
        float radius=0;
        for(int i=0;i<fps;++i) {
            feet.advance(dt,V(5.f*dt,0,0),true,false);
            radius=glm::max(radius,feet.noiseRadius);
        }
        assert(feet.running && radius>10.f);
        Pursuit hunter;
        hunter.pos=ear;
        assert(!hunter.hear(ear,radius,1.f));
        hunter.active=true;
        hunter.rethink=.18f;
        assert(!hunter.hear(ear,4.f,1.f));
        assert(!hunter.hear(ear+V(0,0,25),radius,1.f));
        assert(hunter.hear(ear,radius,1.f) && hunter.rethink==0.f);
    }

    using A=Atmosphere;
    A air;
    s.feet.running=true;
    s.call=Shift::Call::Ringing;
    for(int i=0;i<160;i++) assert(air.advance(s,.05f,ear,forward)==A::None);
    assert(breathIntensity(100.f)==0.f);
    assert(breathIntensity(20.01f)==0.f);
    assert(breathIntensity(20.f)==0.f);
    assert(breathIntensity(19.99f)>0.f);
    assert(breathIntensity(0.f)==1.f);
    s.feet.running=false;
    s.call=Shift::Call::Answered;
    for(int i=0;i<180;i++) assert(air.advance(s,.05f,ear,forward)==A::None);
    assert(breathIntensity(20.f)==0.f);
    s.call=Shift::Call::Finished;
    s.smiler.elapsed=Smiler::impact;
    assert(air.advance(s,.05f,ear,forward)==A::Gasp);
    assert(air.advance(s,.05f,ear,forward)==A::None);
    s.smiler.stop();
    s.menuPaused=true;
    const float before=air.delay;
    for(int i=0;i<180;i++) assert(air.advance(s,.05f,ear,forward)==A::None);
    assert(air.delay==before);
    s.menuPaused=false;
    s.toggleInventory();
    int whispers=0,steps=0,knocks=0;
    for(int i=0;i<1200 && knocks==0;i++) {
        const auto cue=air.advance(s,.05f,ear,forward);
        if(cue==A::Whisper) ++whispers;
        if(cue==A::Knock) ++knocks;
        if(cue==A::FalseStep) {
            assert(glm::dot(air.source-ear,forward)<0);
            ++steps;
        }
    }
    assert(whispers==1 && steps==3 && knocks==1);
    s.toggleInventory();
    s.lift.power=true;
    for(int i=0;i<600;i++) assert(air.advance(s,.05f,ear,forward)==A::None);
}
