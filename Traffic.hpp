#pragma once
#include <glm/glm.hpp>
#include <array>
#include <algorithm>
#include <random>
#include <cmath>

namespace gps {

// 03.6 | Simulare fara OpenGL. Vec2 inseamna (X,Z), distante in metri.
class Traffic {
public:
    static constexpr int count = 6;
    static constexpr float pi = 3.141592654f;
    static constexpr float lane = 1.75f, radius = 4.8f, end = 59.f;
    static constexpr float halfLap = 2*end+pi*radius;
    static constexpr float lap = 2*halfLap;

    struct Spec {
        const char* name;
        float halfLength, halfWidth, wheelX, wheelRadius, frontZ, rearZ;
        float lampX, lampY, lampReach, tailX, tailY, tailReach;
        float rearScale=1.f;
    };
    // Passenger pack in metres, nose along -Z. The hatchback occupies the store bay.
    inline static constexpr Spec specs[] = {
        {"sedan",   2.4526f,1.0924f,.7848f,.3426f,-1.4932f,1.4574f,.6358f,.7150f,2.1962f,.6795f,.7076f,2.2852f,1.f},
        {"suv",     2.5945f,1.1633f,.8207f,.4230f,-1.6115f,1.4611f,.7405f,.9800f,2.3580f,.8418f,1.0272f,2.4100f,1.f},
        {"coupe",   2.3851f,1.0601f,.7459f,.3380f,-1.3394f,1.3756f,.4655f,.6896f,2.1365f,.5338f,.7806f,2.2127f,1.f},
        {"minivan", 2.5932f,1.0512f,.7975f,.3578f,-1.6726f,1.5234f,.7748f,.7950f,2.3109f,.8084f,1.0098f,2.3759f,1.f},
        {"compact", 1.8324f,.9044f,.6446f,.2732f,-1.0932f,1.2505f,.5023f,.6645f,1.5425f,.6357f,.8204f,1.6147f,1.f},
        {"sport",   2.2013f,.9949f,.7810f,.3371f,-1.2413f,1.5177f,.5190f,.6030f,1.7984f,.5779f,.5603f,2.0776f,1.0569f},
        {"offroad", 2.2165f,1.1028f,.8271f,.4024f,-1.3750f,1.2365f,.5809f,.9470f,1.7872f,.6849f,1.0276f,1.8411f,1.f},
        {"pickup",  2.9145f,1.1633f,.8207f,.4230f,-1.9309f,1.6635f,.7297f,1.020f,2.6736f,.8279f,1.0290f,2.7121f,1.f},
        {"wagon",   2.4658f,1.0971f,.7882f,.3426f,-1.5029f,1.4606f,.6375f,.7130f,2.2088f,.7359f,.7092f,2.2859f,1.f},
        {"hatchback",2.2257f,.9798f,.7814f,.3375f,-1.3086f,1.3961f,.6041f,.7797f,1.8919f,.6170f,.9346f,1.9733f,1.f},
    };
    static constexpr int modelCount=sizeof(specs)/sizeof(specs[0]);
    static constexpr int parked=modelCount-1;
    static_assert(count<=parked);
    std::array<int,parked> lineup{0,1,2,3,4,5,6,7,8};
    const Spec& spec(int i) const { return specs[lineup[i]]; }
    void chooseModels(unsigned seed) {
        std::shuffle(lineup.begin(),lineup.end(),std::minstd_rand(seed));
    }
    struct Car {
        float s, speed;
        float spin=0, rearSpin=0, wait=0;
        bool braking=false;
    };
    struct Pose {
        glm::vec2 pos, forward;
        float metric;               // corectie pentru zonele unde se largeste drumul
    };
    // Pe banda din dreapta se circula spre -Z. Cele doua semicercuri inchid traseul.
    static float wrap(float s) {
        s = std::fmod(s,lap);
        return s<0 ? s+lap : s;
    }
    static Pose pose(float s) {
        s=wrap(s);
        const float side = s < halfLap ? 1.f : -1.f;
        if (side<0) s-=halfLap;
        if (s < 2*end) {
            const float z=end-s;
            const float t=glm::clamp((std::abs(z)-45.f)/14.f,0.f,1.f);
            const float x=lane+(radius-lane)*t*t*(3-2*t);
            const float dx=(z>0 ? -1.f : 1.f)*(radius-lane)*6*t*(1-t)/14.f;
            const float m=std::sqrt(1+dx*dx);
            return {{side*x,side*z},{side*dx/m,-side/m},m};
        }
        const float a=(s-2*end)/radius;
        const float c=std::cos(a), sn=std::sin(a);
        return {{side*radius*c,side*(-end-radius*sn)},{-side*sn,-side*c},1.f};
    }

    // Modele diferite pe aceeasi bucla.
    std::array<Car,count> cars{{
        {49.f,7.2f}, {92.f,7.2f}, {halfLap+47.f,7.2f},
        {halfLap+93.f,7.2f}, {7.f,4.4f}, {halfLap+6.f,4.2f}
    }};

    // In curba rotim si rotile din fata. Estimam curbura din doua tangente.
    static float steering(float s, const Spec& spec) {
        const auto f=pose(s-.5f).forward, g=pose(s+.5f).forward;
        return std::atan((spec.rearZ-spec.frontZ)*(f.y*g.x-f.x*g.y));
    }

    void update(float dt, const glm::vec3& player, float playerRadius) {
        // Subpasi scurti pentru franare stabila. main.cpp limiteaza deja dt la 0.1.
        if (dt<=0) return;
        const int steps=glm::max(1,int(std::ceil(dt*120.f)));
        for(int k=0;k<steps;++k) advance(dt/steps,player,playerRadius);
    }
private:
    // Distanta ramasa pana la oprire, masurata de la bara din fata.
    float room(int i, const glm::vec3& player, float pr) const {
        const Car& me=cars[i];
        const Spec& a=spec(i);
        float space=lap;
        // Cel mai apropiat vehicul din fata, inclusiv la trecerea peste s=0.
        for(int j=0;j<count;++j) if(i!=j) {
            const float gap=wrap(cars[j].s-me.s)-a.halfLength-spec(j).halfLength;
            space=glm::min(space,gap-2.2f);
        }
        // Zona pietonala este dreapta. Verificam cele doua sensuri independent.
        for (int k=0;k<2;++k) {
            const float side = k==0 ? 1.f : -1.f;
            const float crossing = k*halfLap+end;
            const float lateral = std::abs(player.x-side*lane);
            const float toPlayer = wrap(crossing-side*player.z-me.s)-a.halfLength;
            if (lateral < a.halfWidth+pr+.12f && toPlayer>=0.f)
                space=glm::min(space,toPlayer-pr-1.55f);
            // Pe zebra acordam prioritate pe ambele benzi. Daca am trecut de
            // linia de oprire, verificarea directa de mai sus ramane valabila.
            if (std::abs(player.z)<=1.80f+pr && std::abs(player.x)<=3.5f+pr) {
                const float toLine=wrap(crossing-2.75f-me.s)-a.halfLength;
                if (toLine>=-.01f) space=glm::min(space,toLine);
            }
        }
        return glm::max(0.f,space);
    }

    void advance(float h, const glm::vec3& player, float pr) {
        constexpr float cruise=7.2f, turn=3.0f, accel=2.3f, decel=3.8f;
        auto next=cars; // deciziile tuturor se bazeaza pe acelasi moment
        for(int i=0;i<count;++i) {
            const Car& c=cars[i];
            auto& out=next[i];
            const Pose now=pose(c.s);
            float free=room(i,player,pr);
            if (free<.002f) free=0.f;
            const float bend=glm::smoothstep(41.f,55.f,std::abs(now.pos.y));
            const float limit=glm::mix(cruise,turn,bend);
            // v^2 = 2*a*d. Viteza sigura scade cand scade spatiul ramas.
            const float target=glm::min(limit,std::sqrt(2*decel*free));
            if (free<=0.f) out.wait=.35f;
            else out.wait=glm::max(0.f,c.wait-h);
            float speed=glm::clamp(target,c.speed-decel*h,c.speed+accel*h);
            if (out.wait>0.f && c.speed==0.f) speed=0.f;
            // Daca pietonul a intrat brusc in fata masinii, limita dura are prioritate.
            const float ds=glm::min(free,glm::max(0.f,speed)*h/now.metric);
            if (ds>=free) speed=0.f;
            out.s=wrap(c.s+ds);
            out.braking=speed<c.speed-.0001f || speed<.05f;
            out.speed=speed;
            const float distance=glm::distance(pose(out.s).pos,now.pos);
            const float angle=distance/spec(i).wheelRadius;
            out.spin=wrapAngle(c.spin+angle);
            out.rearSpin=wrapAngle(c.rearSpin+angle/spec(i).rearScale);
        }
        cars=next;
    }
    static float wrapAngle(float a) { return std::fmod(a,2*pi); }
};
} // namespace gps
