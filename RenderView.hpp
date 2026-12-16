#pragma once
#include <glm/glm.hpp>
#include <array>
#include <cmath>

namespace gps {
struct Bounds3 {
    glm::vec3 center, half;
    Bounds3 transformed(const glm::mat4& m) const {
        return {glm::vec3(m*glm::vec4(center,1.f)),
                glm::abs(glm::vec3(m[0]))*half.x+
                glm::abs(glm::vec3(m[1]))*half.y+
                glm::abs(glm::vec3(m[2]))*half.z};
    }

    float distanceSquared(glm::vec3 eye) const {
        auto delta=glm::max(glm::abs(center-eye)-half,glm::vec3(0));
        return glm::dot(delta,delta);
    }
};

// Test the positive support point against each clip plane. A light uses its
// own frustum, since a caster behind the player can still shade visible pixels.
class Frustum {
    struct Plane { glm::vec3 normal,absolute; float offset; };
    std::array<Plane,6> planes;
public:
    explicit Frustum(const glm::mat4& vp) {
        auto rows=glm::transpose(vp);
        int i=0;
        for(int axis=0;axis<3;++axis) for(float side:{-1.f,1.f}) {
            auto v=rows[3]+side*rows[axis];
            planes[i++]={glm::vec3(v),glm::abs(glm::vec3(v)),v.w};
        }
    }

    bool intersects(const Bounds3& box) const {
        for(const auto& plane:planes)
            if(glm::dot(plane.normal,box.center)+plane.offset+
               glm::dot(plane.absolute,box.half)<-.0001f) return false;
        return true;
    }
};

struct RenderView {
    Frustum frustum;
    glm::vec3 eye;
    int quality;
    bool fog;
    bool visible(const Bounds3& box,float maxDistance=150.f) const {
        return box.distanceSquared(eye)<=maxDistance*maxDistance && frustum.intersects(box);
    }
};

struct FrameStats {
    bool enabled=false;
    int frames=0, fps=0;
    float milliseconds=0;
    double elapsed=0;

    void sample(double seconds) {
        elapsed+=seconds;
        ++frames;
        if(elapsed<.5) return;
        fps=int(std::round(frames/elapsed));
        milliseconds=float(elapsed*1000./frames);
        frames=0;
        elapsed=0;
    }
};
}
