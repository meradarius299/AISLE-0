#pragma once
#include "GameSettings.hpp"
#include <glm/glm.hpp>
#include <cmath>
#include <random>

namespace gps {
struct WeatherSound {
    float rain=0,volume=0;
    bool thunder=false;
    float pan=0, pitch=1;
};

// One simulation drives the sky, outdoor light, wind, drops and delayed sound.
struct WeatherState {
    using V=glm::vec3;
    using G=GameSettings;
    std::minstd_rand random{151};
    float time=0,untilStrike=3.5f,age=10.f,delay=0;
    glm::vec2 strike{0,-1};
    glm::vec4 sky{}; // daylight, sunset, rain density, lightning
    glm::vec2 wind{}; // animation clock, strength
    V sun{},color{},fog{};
    float density=0;
    WeatherSound sound;

    float range(float a,float b) { return std::uniform_real_distribution<float>(a,b)(random); }

    void advance(const GameSettings& options,float dt,bool surface,const glm::mat4& view) {
        const bool day=options.timeOfDay==G::Day, sunset=options.timeOfDay==G::Sunset;
        const bool storm=options.weather==G::Storm;
        const float rain=surface?(storm?1.f:options.weather==G::Rain?.56f:0.f):0.f;
        sound.rain=rain;
        sound.volume=options.weatherVolume*.01f;
        sound.thunder=false;
        if(!surface || !storm) {
            age=10.f;
            untilStrike=3.5f;
            delay=0;
        } else if(dt>0) {
            age+=dt;
            untilStrike-=dt;
            if(untilStrike<=0.f) {
                age=0;
                untilStrike=range(10.f,21.f);
                delay=range(.85f,2.85f);
                const float angle=std::atan2(-view[0][2],-view[2][2])+range(-.62f,.62f);
                strike={std::sin(angle),std::cos(angle)};
                sound.pitch=range(.83f,1.08f);
            }
            if(delay>0 && age>=delay) {
                sound.thunder=true;
                sound.pan=.55f*(view[0][0]*strike.x+view[2][0]*strike.y);
                delay=0;
            }
        }
        if(surface) time+=dt;
        const float flash=options.lightning && age<.65f?
            glm::smoothstep(0.f,.055f,age)*(1.f-glm::smoothstep(.085f,.65f,age)):0.f;
        sky={day?1.f:0.f,sunset?1.f:0.f,rain,flash};
        wind={time,options.foliage?.42f+.88f*rain:0.f};
        sun=glm::normalize(day?V(-.46f,.81f,-.36f):sunset?V(.29f,.19f,-.94f):V(-.278f,.136f,-1.f));
        const V haze=day?V(.58f,.73f,.90f):sunset?V(.56f,.223f,.135f):V(.037f,.065f,.112f);
        const V cloud=day?V(.22f,.28f,.36f):sunset?V(.19f,.126f,.14f):V(.038f,.052f,.078f);
        fog=glm::mix(haze,cloud,rain)+flash*V(.23f,.27f,.37f);
        density=options.fog?((day?.014f:sunset?.021f:.036f)+rain*.013f):0.f;
        color=day?V(1.03f,.995f,.91f):sunset?V(1.18f,.545f,.235f):V(.24f,.35f,.55f);
        color*=1.f-.61f*rain;
    }
};
}
