#include "Weather.hpp"
#include "Menu.hpp"
#include <cassert>
#include <chrono>
#include <iostream>

using namespace gps;
using G=GameSettings;

static void settings() {
    Menu menu;
    Window window{};
    assert(menu.options.timeOfDay==G::Night && menu.options.weather==G::Clear);
    menu.open(Menu::Graphics,window,6);
    auto key=[&](int code){ menu.key(code,false,window); };
    key(GLFW_KEY_ENTER);
    assert(menu.page==Menu::Outdoors);
    key(GLFW_KEY_LEFT);
    key(GLFW_KEY_DOWN);
    key(GLFW_KEY_LEFT);
    for(int i=0;i<2;++i) {
        key(GLFW_KEY_DOWN);
        key(GLFW_KEY_ENTER);
    }
    key(GLFW_KEY_DOWN);
    key(GLFW_KEY_RIGHT);
    key(GLFW_KEY_ESCAPE);
    assert(menu.page==Menu::Graphics && menu.rows[menu.selected].action==Menu::OpenOutdoors);

    namespace fs=std::filesystem;
    const auto cwd=fs::current_path();
    const auto temp=fs::temp_directory_path()/("aisle-weather-"+std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(temp)) throw std::runtime_error("No test folder");
    fs::current_path(temp);
    G restored;
    assert(menu.options.write() && restored.read());
    assert(restored.timeOfDay==G::Sunset && restored.weather==G::Storm);
    assert(!restored.lightning && !restored.foliage && restored.weatherVolume==65);
    const std::string old="AISLE09v1\n1 0 0 1 0 2 1 1 0 100 58 85 55 100 75 1 1 45 35 1 1 1 1 1 20 18";
    std::ofstream(G::file)<<old<<'\n';
    assert(restored.read() && restored.weather==G::Clear && restored.timeOfDay==G::Night);
    for(auto invalid:{" 3 0 10 1 0"," 0 -1 55 1 1"," 0 1 101 1 1"," 1 2"}) {
        std::ofstream(G::file)<<old<<invalid;
        assert(!restored.read());
    }
    fs::current_path(cwd);
    fs::remove(temp/G::file);
    fs::remove(temp);
}

static void storm(int fps,bool flashes) {
    WeatherState w;
    G options;
    options.weather=G::Storm;
    options.lightning=flashes;
    const glm::mat4 view(1);
    auto tick=[&](float dt){w.advance(options,dt,true,view);};
    const float dt=1.f/fps;
    int count=0;
    bool seen=false;
    for(int i=0;i<fps*65;i++) {
        tick(dt);
        if(w.sky.w>0) seen=true;
        if(w.sound.thunder) {
            assert(w.age>=.85f && w.age<=2.85f+dt);
            assert(seen==flashes && w.delay==0);
            assert(std::abs(w.sound.pan)<=.55f);
            count++;
            seen=false;
        }
        const float time=w.time, age=w.age;
        tick(0);
        assert(w.time==time && age==w.age && !w.sound.thunder);
    }
    assert(count>=3 && count<=7);
    w.untilStrike=.01f;
    tick(.05f);
    assert(w.delay>0);
    w.advance(options,.05f,false,view);
    assert(w.sky.z==0 && w.sky.w==0 && w.sound.rain==0 && !w.sound.thunder && w.delay==0);
    tick(.05f);
    assert(w.untilStrike>3 && !w.sound.thunder);
    options.weather=G::Rain;
    options.timeOfDay=G::Day;
    options.foliage=false;
    tick(.05f);
    assert(w.sky.x==1 && w.sky.z>0 && w.sky.z<1 && w.wind.y==0);
    options.weather=G::Clear;
    options.timeOfDay=G::Sunset;
    options.fog=false;
    tick(.05f);
    assert(w.sky.y==1 && w.sound.rain==0 && w.density==0);
}

int main() {
    settings();
    for(int fps:{10,60,144}) for(bool flashes:{true,false}) storm(fps,flashes);
    std::cout<<"Weather settings, timing, lightning, pause and underground transitions OK\n";
}
