#include "RenderView.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <cassert>

int main() {
    using namespace gps;
    using V=glm::vec3;
    using M=glm::mat4;
    Frustum unit(M(1.f));
    for(int i=0;i<3;i++) for(float sign:{-1.f,1.f}) {
        V axis(0.f);
        axis[i]=sign;
        assert(unit.intersects({axis*1.5f,V(.5f)}));
        assert(!unit.intersects({axis*1.6f,V(.5f)}));
    }
    const Bounds3 original{{1,0,0},{1,2,3}};
    auto m=glm::rotate(glm::translate(M(1.f),V(1,2,3)),glm::radians(90.f),V(0,1,0));
    const auto box=original.transformed(glm::scale(m,V(-2,1,3)));
    assert(glm::distance(box.center,V(1,2,5))<1e-4f);
    assert(glm::distance(box.half,V(9,2,2))<1e-4f);
    assert(box.distanceSquared(box.center)==0.f);

    // Check floor-local coordinates and distance to the nearest point of a rack.
    auto projection=glm::perspective(glm::radians(60.f),1.6f,.05f,100.f);
    for(float depth:{0.f,18.f,15.f}) {
        V eye(20,1.8f-depth,10),drop(0,depth,0);
        auto view=glm::lookAt(eye,eye+V(0,0,-1),V(0,1,0));
        RenderView camera{Frustum(projection*glm::translate(view,-drop)),eye+drop,2,true};
        Bounds3 rack{{20,1,0},{1,1,3}};
        assert(camera.visible(rack,7.f));
        assert(!camera.visible(rack,6.99f));
        assert(!camera.visible({{20,1,13},V(1.f)}));
    }
    FrameStats stats;
    for(int i=0;i<32;++i) stats.sample(1./64.);
    assert(stats.fps==64 && stats.milliseconds==15.625f);
    for(int i=0;i<16;++i) stats.sample(1./32.);
    assert(stats.fps==32 && stats.milliseconds==31.25f);
}
