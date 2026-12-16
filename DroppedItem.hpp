#pragma once
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

namespace gps {
// Positions use floor-local coordinates, including in the moving lift.
struct DroppedItem {
    using V=glm::vec3;
    enum Area { None, Surface, B6, B5, Cabin, B1, B2, B3, B4, B7, B8, B9, B10 };
    static int layeredFloor(int area) {
        if(area>=B1 && area<=B4) return area-B1+1;
        if(area>=B7 && area<=B10) return area-B7+7;
        return 0;
    }
    Area area=None;
    V start{},end{};
    float yaw=0,age=0,flight=0,bounce=0;
    bool paper=false,impact=false;
    bool active() const { return area!=None; }
    bool settled() const { return age>=flight+bounce; }

    void launch(V from,bool light) {
        start=from;
        paper=light;
        flight=std::sqrt(2.f*glm::max(.03f,from.y-end.y)/(paper?4.7f:9.81f));
        bounce=paper?0.f:.16f;
    }
    void advance(float dt) {
        const float before=age;
        age=glm::min(age+dt,flight+bounce);
        impact=before<flight && age>=flight;
    }
    glm::mat4 pose() const {
        V p=end;
        float turn=yaw,tilt=0;
        if(age<flight) {
            const float t=age/flight;
            p=glm::mix(start,end,t);
            p.y=glm::mix(start.y,end.y,t*t);
            turn+=(t-1.f)*(paper?2.45f:1.55f);
            tilt=paper?.64f*std::sin(12.56637f*t):1.24f*(1.f-t);
        } else if(!settled()) {
            const float t=(age-flight)/bounce;
            p.y+=4.905f*bounce*bounce*t*(1.f-t);
            tilt=-.15f*std::sin(3.141593f*t);
        }
        auto m=glm::rotate(glm::translate(glm::mat4(1),p),turn,V(0,1,0));
        return glm::rotate(m,tilt,V(0,0,1));
    }
};
}
