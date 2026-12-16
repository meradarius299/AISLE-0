#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace gps {
struct GameSettings {
    bool fullscreen=true, vsync=true, fog=true, lamps=true, flicker=false;
    int width=0, height=0, cap=0, quality=2, sensitivity=100, fov=58;
    int master=85, music=55, effects=100;
    int motion=75;
    bool indoorFlicker=true;
    bool postProcessing=true, reflections=true, dust=true;
    int bloom=45, vignette=35;
    bool ssao=true, fxaa=true, colorGrading=true;
    int aberration=20, filmGrain=18;
    enum Time { Night, Day, Sunset };
    enum Weather { Clear, Rain, Storm };
    int timeOfDay=Night, weather=Clear, weatherVolume=60;
    bool lightning=true, foliage=true;
    inline static constexpr const char* times[]={"Night","Day","Sunset"};
    inline static constexpr const char* conditions[]={"Clear","Rain","Storm"};
    inline static constexpr int limits[]={0,30,60,90,120,144,165,240};
    inline static constexpr int shadowSizes[]={512,768,1024,1536};
    inline static constexpr const char* presets[]={"Low","Medium","High","Ultra"};
    inline static std::filesystem::path file="aisle09.cfg";

    bool read() {
        std::ifstream in(file);
        GameSettings s;
        std::string version;
        if(!(in>>version) || version!="AISLE09v1") return false;
        if(!(in>>s.fullscreen>>s.width>>s.height>>s.vsync>>s.cap>>s.quality
             >>s.fog>>s.lamps>>s.flicker>>s.sensitivity>>s.fov>>s.master>>s.music>>s.effects))
            return false;
        if(s.cap<0 || s.cap>=int(std::size(limits)) || s.quality<0 || s.quality>=int(std::size(presets))
           || s.sensitivity<10 || s.sensitivity>300 || s.fov<45 || s.fov>100) return false;
        for(int v:{s.master,s.music,s.effects}) if(v<0 || v>100) return false;
        // Earlier AISLE09 files end after the audio levels.
        if(in>>s.motion) {
            if(s.motion<0 || s.motion>100 || !(in>>s.indoorFlicker)) return false;
            if(in>>s.postProcessing) {
                if(!(in>>s.bloom>>s.vignette>>s.reflections>>s.dust)) return false;
                if(s.bloom<0 || s.bloom>100 || s.vignette<0 || s.vignette>100) return false;
                in>>std::ws;
                if(!in.eof()) {
                    if(!(in>>s.ssao>>s.fxaa>>s.colorGrading>>s.aberration>>s.filmGrain)) return false;
                    if(s.aberration<0 || s.aberration>100 || s.filmGrain<0 || s.filmGrain>100) return false;
                    in>>std::ws;
                    if(!in.eof()) {
                        if(!(in>>s.timeOfDay>>s.weather>>s.weatherVolume>>s.lightning>>s.foliage)) return false;
                        if(s.timeOfDay<Night || s.timeOfDay>Sunset || s.weather<Clear || s.weather>Storm ||
                           s.weatherVolume<0 || s.weatherVolume>100) return false;
                    }
                }
            }
        }
        *this=s;
        return true;
    }

    bool write() const {
        auto temp=file;
        temp+=".tmp";
        std::ofstream out(temp);
        out<<"AISLE09v1\n"<<fullscreen<<' '<<width<<' '<<height<<' '<<vsync<<' '<<cap<<' '
           <<quality<<' '<<fog<<' '<<lamps<<' '<<flicker<<' '<<sensitivity<<' '<<fov<<' '
           <<master<<' '<<music<<' '<<effects<<' '<<motion<<' '<<indoorFlicker<<' '
           <<postProcessing<<' '<<bloom<<' '<<vignette<<' '<<reflections<<' '<<dust<<' '
           <<ssao<<' '<<fxaa<<' '<<colorGrading<<' '<<aberration<<' '<<filmGrain<<' '
           <<timeOfDay<<' '<<weather<<' '<<weatherVolume<<' '<<lightning<<' '<<foliage<<'\n';
        out.close();
        if(!out) return false;
        std::error_code error;
        std::filesystem::rename(temp,file,error);
        return !error;
    }
};
}
