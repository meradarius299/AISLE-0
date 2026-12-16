#include "PlayerPose.hpp"
#include <cassert>
#include <cmath>

using V=glm::vec3;

// The vertical radius of a transformed unit sphere is the length of row 1.
static float lowestPoint(const gps::PlayerPose& pose) {
    float bottom=100.f;
    assert(pose.count>0 && pose.count<=int(pose.bones.size()));
    for(int i=0;i<pose.count;i++) {
        const auto& m=pose.bones[i];
        assert(std::abs(glm::determinant(m))>1.e-8f);
        for(int j=0;j<3;j++) assert(std::isfinite(m[3][j]));
        bottom=glm::min(bottom,m[3].y-glm::length(V(m[0].y,m[1].y,m[2].y)));
    }
    return bottom;
}

int main() {
    const V forward(0,0,-1);
    for(int fps:{15,60,144}) {
        gps::PlayerPose pose;
        const float dt=1.f/fps;
        V feet(0);
        pose.update(feet,forward,1.65f,false,false,dt);
        const auto standing=pose;
        pose.update(feet,V(0,-1,0),1.65f,false,false,dt);
        for(int i=0;i<pose.count;i++) assert(standing.bones[i]==pose.bones[i]);

        for(V speed:{forward*2.f,forward*5.f,V(2,0,0)}) {
            bool stepped=false;
            for(int i=0;i<fps;i++) {
                feet+=speed*dt;
                pose.update(feet,forward,1.65f,false,false,dt);
                assert(std::abs(lowestPoint(pose)-feet.y)<.01f);
                for(int j=0;j<pose.count;j++)
                    stepped |= std::abs(pose.bones[j][3].y-standing.bones[j][3].y)>.05f;
            }
            assert(stepped);
            auto moving=pose;
            pose.update(feet,forward,1.65f,false,false,0);
            for(int j=0;j<pose.count;j++) assert(moving.bones[j]==pose.bones[j]);
        }
        pose.update(feet+V(0,.35f,0),forward,1.65f,true,true,dt);
        assert(lowestPoint(pose)>.35f);
        pose.update(feet,forward,1.f,false,true,dt);
        assert(pose.bones[0][3].y<1.f && std::abs(lowestPoint(pose))<.01f);

        // A level transition clears the previous walking cycle.
        pose.update(V(0),forward,1.65f,false,false,dt);
        for(int j=0;j<pose.count;j++) assert(standing.bones[j]==pose.bones[j]);
    }
}
