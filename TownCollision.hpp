#pragma once
#include "TownLayout.hpp"
#include "StationLayout.hpp"
#include "Traffic.hpp"
#include "StreetLights.hpp"
#include <glm/glm.hpp>
#include <cmath>
#include <vector>

namespace gps {

// 04B | Coliziuni in planul XZ. Player::updateHeight gestioneaza axa Y.
// In glm::vec2, a doua componenta (y) reprezinta coordonata Z din scena.
class TownCollision {
public:
    static constexpr float playerRadius = .25f;
    static constexpr float halfWidth = 26.f;
    enum class Kind { Building, Fence, Bench, Barrier, Tree, Pole, Car, Station, Fixture, Door };

    struct Obstacle {
        Kind kind;
        glm::vec2 lo, hi;  // colturi opuse sau acelasi centru pentru un cerc
        float radius;      // 0 la dreptunghiuri
        int level;         // primul nivel F5 la care obiectul este vizibil
    };

    explicit TownCollision(float halfStreetLength) : halfLength(halfStreetLength) {
        for (const auto& p : StreetLights::positions())
            circle(Kind::Pole, p.x, p.z, StreetLights::poleRadius, 0);

        // AABB masurate in OBJ, inainte de rotire. Includ si treptele de la intrare.
        const glm::vec2 houseHalf[] = {{4.62f,3.65f},{3.27f,3.63f},{4.57f,3.65f}};
        for (const auto& h : layout::plots) {
            const glm::vec2 size = houseHalf[h.type];
            // Rotatia de +/-90 grade schimba intre ele semidimensiunile X si Z.
            box(Kind::Building, h.x(), h.z, size.y, size.x);
            for (float dz : layout::fenceOffsets)
                box(Kind::Fence, layout::fenceX*h.side, h.doorZ()+dz, .142f, 1.591f);
        }

        // Blocul are originea decalata pe Z. Rotim centrul si semidimensiunile.
        for (const auto& b : layout::blocks) {
            const float a = glm::radians(b.yaw);
            const float s = std::sin(a), c = std::cos(a);
            const float offset = -3.593f * b.scale;
            const float w = 36.014f * b.scale, d = 11.594f * b.scale;
            box(Kind::Building, b.x + s*offset, b.z + c*offset,
                std::abs(c)*w + std::abs(s)*d, std::abs(s)*w + std::abs(c)*d);
        }
        for (float z : layout::benches)
            box(Kind::Bench, layout::benchX, z, .255f*layout::benchScale, .59f*layout::benchScale);
        for (float z : layout::ends)
            for (int i = -2; i <= 2; ++i)
                box(Kind::Barrier, layout::barrierSpacing*i, z, .775f, .343f);

        // Doar trunchiurile sunt solide. Nu blocam frunzele sau arbustii.
        for (const auto& t : layout::trees)
            circle(Kind::Tree, t.x, t.z, .16f*t.scale, 3);
        // Rafturile si vitrinele sunt solide la nivelurile 2 si 3 de pe F5.
        for (const auto& r : station::shell)
            box(Kind::Station,r.x,r.z,r.hx,r.hz);
        station::fixtures([&](station::Model,float x,float z,float hx,float hz) {
            box(Kind::Fixture,x,z,hx,hz);
        });
        // 05 | Aceleasi contururi ca in raycasting.
        for (auto r : station::cases) box(Kind::Fixture,r.x,r.z,r.hx,r.hz);
        for (auto r : {station::counter, station::reader}) box(Kind::Station,r.x,r.z,r.hx,r.hz);
        // Rezervam doua foi ale intrarii si usa de serviciu inaintea masinilor.
        doorStart=objects.size();
        for(int i=0;i<3;++i) box(Kind::Door,0,0,0,0);
        syncEntrance(station::Entrance{});
        syncService(0.f);
        fixedCount = objects.size();
        objects.reserve(fixedCount+Traffic::count);
    }

    void syncService(float fraction) {
        const auto r=station::service(fraction);
        const glm::vec2 p(r.x,r.z), h(r.hx,r.hz);
        objects[doorStart+2]={Kind::Door,p-h,p+h,0.f,station::firstLevel};
    }

    void syncEntrance(const station::Entrance& entrance) {
        for(int i=0; i<2; ++i) {
            const glm::vec2 p(station::doorX,entrance.center(2*i-1));
            const glm::vec2 h(.036f,.5f*station::leafWidth);
            objects[doorStart+i]={Kind::Door,p-h,p+h,0.f,station::firstLevel};
        }
    }

    // In zona accesibila jucatorului masinile sunt paralele cu axa Z.
    // Virajele incep la |Z| = 45, dincolo de limita pietonului (41.75).
    void syncTraffic(const Traffic& traffic) {
        objects.resize(fixedCount);
        for (int i=0; i<Traffic::count; ++i) {
            const auto pos=Traffic::pose(traffic.cars[i].s).pos;
            if (std::abs(pos.y) >= 45.f) continue;
            const auto& d=traffic.spec(i);
            objects.push_back({Kind::Car, {pos.x-d.halfWidth,pos.y-d.halfLength},
                {pos.x+d.halfWidth,pos.y+d.halfLength}, 0.f, 0});
        }
    }

    const std::vector<Obstacle>& obstacles() const { return objects; }
    float lengthZ() const { return halfLength; }

    bool freeAt(glm::vec2 p, int level) const {
        const glm::vec2 lim = limits(level);
        if (std::abs(p.x)>lim.x || std::abs(p.y)>lim.y) return false;
        for (const auto& o : objects) {
            if (level < o.level) continue;
            const glm::vec2 d = p - glm::clamp(p, o.lo, o.hi);
            const float r = playerRadius + o.radius;
            if (glm::dot(d,d) < r*r) return false;
        }
        return true;
    }

    glm::vec3 move(glm::vec3 before, glm::vec3 desired, int level) const {
        const glm::vec2 lim = limits(level);
        const glm::vec2 start(before.x, before.z);
        const glm::vec2 delta = glm::vec2(desired.x, desired.z) - start;
        glm::vec2 p = glm::clamp(start, -lim, lim);

        // La F5 o casa sau un copac poate reaparea chiar peste jucator.
        // Trotuarul la X = +/-5.25 este liber pe ambele parti, inclusiv la stalpi.
        if (!freeAt(p, level)) p.x = p.x < 0.f ? -5.25f : 5.25f;

        // Pas maxim 5 cm. Sprint la 5 m/s, dt=0.1 s -> 10 subpasi.
        const int n = glm::max(1, static_cast<int>(std::ceil(glm::length(delta)/.05f)));
        const glm::vec2 step = delta / static_cast<float>(n);
        for (int i = 0; i < n; ++i) {
            glm::vec2 q = glm::clamp(p + step, -lim, lim);
            // Scoatem numai componenta care intra in obstacol. Restul aluneca.
            for (int pass = 0; pass < 3; ++pass) {
                bool touched = false;
                for (const auto& o : objects) {
                    if (level < o.level) continue;
                    const glm::vec2 nearest = glm::clamp(q, o.lo, o.hi);
                    const glm::vec2 d = q - nearest;
                    const float d2 = glm::dot(d, d);
                    const float r = playerRadius + o.radius;
                    if (d2 >= r*r || d2 < 1e-12f) continue;
                    // 0.1 mm evita declansarea repetata din erori de rotunjire.
                    q = nearest + d * ((r + .0001f) / std::sqrt(d2));
                    q = glm::clamp(q, -lim, lim);
                    touched = true;
                }
                if (!touched) break;
            }
            // La un colt foarte stramt pastram ultima pozitie sigura.
            if (freeAt(q, level)) p = q;
        }
        return {p.x, before.y, p.y};
    }

    float groundHeight(const glm::vec3& p, int level) const {
        const float x = std::abs(p.x), z = std::abs(p.z);
        const float ramp = glm::clamp((z - 1.8f) / .75f, 0.f, 1.f);
        if (x <= 6.f || level == 0) {
            const float curb = glm::clamp((x - 3.5f)*3.f, 0.f, .15f);
            return glm::min(curb, .15f*ramp);
        }
        if (level >= 2 && std::abs(x-layout::pathX) <= 3.6f) {
            for (const auto& h : layout::plots)
                if (p.x*h.side > 0 && std::abs(p.z-h.doorZ()) <= .75f)
                    return layout::pathY;
        }
        if (level >= station::firstLevel && p.x>18.25f && p.x<22.35f && p.z>8.6f && p.z<11.92f)
            return station::floorY;
        if (level >= station::firstLevel && p.x >= 14.343f && p.x <= 22.56f && z<=8.69f)
            return station::floorY;
        if (level >= station::firstLevel && p.x>=7.22f && p.x<=14.343f && z<=9.43f)
            return p.x>=12.456f && z<=9.03f ? .177f : .1695f;
        if (p.x >= 7.21f && p.x <= 23.f && z <= 9.6f) return layout::plazaY;

        // Cele doua triunghiuri ale rampei din verge.obj, oglindite la 180 grade.
        const float t = glm::clamp((x-6.f)/1.2f, 0.f, 1.f);
        const float localZ = p.x < 0.f ? -p.z : p.z;
        return layout::grassY * (localZ < 0.f ? glm::max(t,ramp) : glm::min(t+ramp,1.f));
    }

private:
    float halfLength;
    std::size_t doorStart = 0, fixedCount = 0;
    std::vector<Obstacle> objects;

    glm::vec2 limits(int level) const {
        return {(level == 0 ? 6.f : halfWidth) - playerRadius, halfLength - playerRadius};
    }
    void box(Kind k, float x, float z, float hx, float hz) {
        objects.push_back({k, {x-hx,z-hz}, {x+hx,z+hz}, 0.f, 2});
    }
    void circle(Kind k, float x, float z, float r, int level) {
        objects.push_back({k, {x,z}, {x,z}, r, level});
    }
};

} // namespace gps
