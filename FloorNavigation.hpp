#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace gps::floorNav {
// A column may contain several separate corridors. Follow the layer at the
// player's feet, including during a jump, instead of snapping to the top one.
struct Layer {
    std::uint32_t cell;
    float surface,walk,ceiling;
};
inline constexpr Layer landing{0,.19f,.19f,2.60f};
// Start the sill on the cell boundary immediately before the frame at 8.30 m.
inline constexpr float threshold=8.279f;
inline constexpr float doorCenter=20.31f;
inline constexpr float doorHalfWidth=.635f;
inline constexpr float gridOriginZ=8.48f;
inline constexpr float maxStep=.365f;

inline std::vector<Layer> readMap(const std::string& path) {
        std::ifstream input(path,std::ios::binary);
        std::uint32_t magic=0,count=0;
        input.read(reinterpret_cast<char*>(&magic),4);
        input.read(reinterpret_cast<char*>(&count),4);
        if(magic!=0x314e3742u || count==0 || count>4000000)
            throw std::runtime_error("Invalid navigation map "+path);
        static_assert(sizeof(Layer)==16);
        std::vector<Layer> data(count);
        if(!input.read(reinterpret_cast<char*>(data.data()),count*sizeof(Layer)))
            throw std::runtime_error("Incomplete navigation map "+path);
        return data;
}

inline const std::vector<Layer>& layers(int floor) {
    static std::array<std::vector<Layer>,11> maps;
    auto& data=maps.at(floor);
    if(data.empty())
        data=readMap("models/floors/"+std::to_string(floor)+(floor==7?"/mansion.nav":"/layers.nav"));
    return data;
}

inline const Layer* at(int floor,glm::vec3 p,float reference,float tolerance=maxStep) {
    if(p.z>=threshold) return std::abs(reference-landing.surface)<=tolerance?&landing:nullptr;
    // At the jambs the last half cell overlaps the clear opening. Let the
    // continuous door collision test decide whether the player fits.
    if(p.z>=8.03f && std::abs(p.x-doorCenter)<=doorHalfWidth-.25f)
        p.x=std::clamp(p.x,doorCenter-.32f,doorCenter+.32f);
    // All maps have 8 cm cells. B7 has its own grid origin and stride.
    const int width=floor==7?960:3000;
    const int x=floor==7?int(std::round((p.x+11.85f)*12.5f)):1500+int(std::round((p.x-20.31f)*12.5f));
    const int z=int(std::round(((floor==7?8.88f:gridOriginZ)-p.z)*12.5f));
    if(x<0 || x>=width || z<0 || z>=(floor==7?2470:5000)) return nullptr;
    const std::uint32_t key=z*width+x;
    const auto& data=layers(floor);
    auto it=std::lower_bound(data.begin(),data.end(),key,
        [](const Layer& a,std::uint32_t k){return a.cell<k;});
    const Layer* best=nullptr;
    for(;it!=data.end() && it->cell==key;++it) {
        const float delta=std::abs(reference-it->surface);
        if(delta<=tolerance) { best=&*it; tolerance=delta; }
    }
    return best;
}
}
