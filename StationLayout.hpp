#pragma once
#include "Traffic.hpp"
#include <glm/glm.hpp>
#include <cmath>

namespace gps::station {
inline constexpr glm::vec2 tubes[]={{15.28,-6.04},{15.28,.83},{15.28,6.50},
        {16.97,-4.00},{16.97,2.85},{19.33,-7.61},{19.33,-2.14},{19.33,4.71},
        {21.29,-5.82},{21.29,-.35},{21.29,6.50}};

// Unitatea este metrul. Axa X intra in magazin, axa Z merge de-a lungul vitrinei.
inline constexpr float floorY = .190f;
inline constexpr float doorX = 14.18f;
inline constexpr float leafWidth = 1.22f;
inline constexpr float slide = 1.24f;
inline constexpr int firstLevel = 2;
// Coordonatele se masoara la centrul corpurilor din fisierul Blender primit.
inline constexpr float rows[] = {-4.1725f, -1.5589f, 1.0546f, 3.6683f, 6.282f};

// Toate dreptunghiurile folosesc centrul si jumatatile dimensiunilor pe X si Z.
struct Rect { float x, z, hx, hz; };
// Grinda si carcasa senzorului deasupra usilor glisante din market.obj.
inline constexpr Rect entranceHeader{14.26f,0.f,.20f,1.315f};
inline constexpr float entranceClearance=2.585f;
// 05 | Corpuri solide reutilizate de deplasare si de raza privirii.
inline constexpr Rect cases[] = {
    {14.964f,-2.65f,.375f,.375f}, {20.84f,3.6683f,.375f,.375f},
    {18.93f,11.14f,.375f,.375f}, {21.75f,10.8f,.375f,.375f}
};
inline constexpr Rect counter{16.21f,-7.81f,1.69f,.88f};
inline constexpr Rect reader{21.16f,8.398f,.13f,.077f};
inline Rect service(float fraction) {
    return {20.31f-1.32f*fraction,8.76f,.655f,.057f};
}
inline constexpr Rect parkedCar{9.71f,6.26f,Traffic::specs[Traffic::parked].halfLength,
                                Traffic::specs[Traffic::parked].halfWidth};
inline constexpr Rect shell[] = {
    parkedCar,
    {12.12f,-6.26f,.101f,.76f}, {12.12f,6.26f,.101f,.76f}, // opritoare
    {12.12f,-3.18f,.101f,.76f}, {12.12f,3.18f,.101f,.76f},
    {12.88f,-1.62f,.09f,.09f}, {12.88f,1.62f,.09f,.09f}, // stalpisori
    {12.88f,-7.72f,.09f,.09f}, {12.88f,7.72f,.09f,.09f},
    {14.36f,-5.00f,.14f,3.78f}, {14.36f,5.00f,.14f,3.78f}, // vitrine
    {18.45f,-8.70f,4.19f,.12f}, {16.965f,8.65f,2.705f,.165f},
    {21.795f,8.65f,.845f,.165f}, // 1,28 m intre tocuri,
    {22.54f,0.f,.10f,8.78f},              // peretele din spate
    {18.25f,10.32f,.122f,1.68f}, {22.35f,10.32f,.122f,1.68f},
    {20.30f,11.84f,2.12f,.18f}
};

// Un OBJ pentru fiecare tip de raft. Cele 10 instante au aceleasi pozitii
// la desenare si in testele de coliziune. Ultimele valori sunt semidimensiunile.
enum Model { Rack, Rear, Count };
inline constexpr const char* names[Count] = {"rack", "rear"};
template<class Visit>
void fixtures(Visit visit) {
    for (float z : rows)
        visit(Rack,18.2972f,z,2.151f,.382f);
    for (int i=-2; i<=2; ++i)
        visit(Rear,22.2887f,3.466f*i-.0077f,.211f,1.73f);
}

// Starea este actualizata o data pe cadru. Atat sticla cat si ramele
// si dreptunghiurile de coliziune citesc centrele din aceeasi functie.
class Entrance {
    float fraction = 0.f;
    float hold = 0.f;
public:
    float center(int side) const { return float(side) * (.5f*leafWidth + fraction*slide); }
    float openness() const { return fraction; }
    void update(float dt, const glm::vec3& player, int level) {
        if (level < firstLevel) { fraction = 0.f; hold = 0.f; return; }
        const float dx=std::abs(player.x-doorX), dz=std::abs(player.z);
        const bool nearDoor = dx < 2.45f && dz < 1.72f;
        const bool inTrack = dx < .68f && dz < 2.90f;
        if (nearDoor || inTrack) hold = .65f;
        else hold = glm::max(0.f,hold-dt);
        const float rate = hold>0.f ? 2.5f : -1.65f;
        fraction = glm::clamp(fraction+rate*dt,0.f,1.f);
    }
};
} // namespace gps::station
