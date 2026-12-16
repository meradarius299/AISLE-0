#pragma once
#include "Window.hpp"
#include "InterfaceSound.hpp"
#include <cmath>
#include <utility>

namespace gps {
class Menu {
public:
    enum Page { Loading, Playing, Main, Pause, Settings, Display, Graphics, Mouse,
                Audio, Post, AdvancedPost, Outdoors, Controls, ConfirmNew, ConfirmLoad, ConfirmQuit };
    enum Action { NewGame, Continue, Load, OpenSettings, ShowControls, Tour, Quit, Resume,
                  ToMain, OpenDisplay, OpenGraphics, OpenMouse, OpenAudio, Save,
                  Screen, Resolution, Vsync, Limit, Apply, Quality, Fog, Lamps,
                  Flicker, IndoorFlicker, Sensitivity, Fov, Motion, Master, Music, Effects,
                  OpenPost, PostEnabled, Bloom, Vignette, Reflections, Dust, OpenAdvancedPost,
                  Occlusion, Fxaa, Grading, Aberration, Grain,
                  OpenOutdoors, TimeOfDay, WeatherMode, WeatherVolume, Lightning, Foliage, Back, Accept };
    struct Row {
        Action action;
        std::string label,value;
        bool enabled;
        int* slider;
        int minimum,maximum;
    };
    GameSettings options;
    Page page=Loading;
    bool session=false, hasSave=false;
    bool changed=false, applyDisplay=false;
    int selected=0;
    std::string message;
    std::vector<Row> rows;
    Action request=Back;
    InterfaceSound takeSound() { return std::exchange(pending,InterfaceSound::None); }
    void cue(InterfaceSound sound) {
        if(sound>=pending) pending=sound;
    }
    bool active() const { return page!=Playing; }
    bool home() const { return page==Main || page==Pause; }
    bool confirmation() const { return page>=ConfirmNew; }
    bool mainContext() const { return root==Main; }
    float left() const { return home()?88.f:100.f; }
    float span() const { return home()?365.f:584.f; }
    float top() const { return home()?264.f:page==Controls?568.f:confirmation()?319.f:183.f; }
    float pitch() const { return page==Main?46.f:page==Pause?52.f:page==Graphics?49.f:56.f; }
    float y(int i) const { return top()+pitch()*i; }
    const char* heading() const {
        switch(page) {
            case Settings:return "Settings";
            case Display:return "Display";
            case Graphics:return "Graphics";
            case Outdoors:return "Weather and sky";
            case Post:return "Post-processing";
            case AdvancedPost:return "Advanced effects";
            case Mouse:return "Camera";
            case Audio:return "Audio";
            case Controls:return "Controls";
            case ConfirmNew:return "Start a new shift?";
            case ConfirmLoad:return "Load checkpoint?";
            case ConfirmQuit:return "Quit game?";
            default:return "";
        }
    }

    void open(Page next,const Window& win,int focus=0) {
        page=next;
        if(home()) root=page;
        if(page==Display) {
            fullscreen=options.fullscreen;
            resolution={options.width,options.height};
        }
        message.clear();
        dragging=-1;
        selected=focus;
        rebuild(win);
        if(!rows.empty() && (selected>=int(rows.size()) || !rows[selected].enabled)) selected=0;
    }
    void back(const Window& win) {
        cue(page==Main?InterfaceSound::Accept:InterfaceSound::Back);
        switch(page) {
            case Main:open(ConfirmQuit,win);break;
            case Pause:request=Resume;break;
            case Post:open(Graphics,win,5);break;
            case Outdoors:open(Graphics,win,6);break;
            case AdvancedPost:open(Post,win,5);break;
            case Display:case Graphics:case Mouse:case Audio:open(Settings,win,page-Display);break;
            case Settings:open(root,win,root==Main?3:1);break;
            case Controls:open(root,win,root==Main?4:2);break;
            case ConfirmLoad:open(root==Pause?Settings:Main,win,root==Pause?5:2);break;
            default:open(root,win);break;
        }
    }
    void key(int code,bool repeat,const Window& win) {
        if(rows.empty() || request!=Back) return;
        if(code==GLFW_KEY_DOWN || code==GLFW_KEY_UP || code==GLFW_KEY_W || code==GLFW_KEY_S) {
            const int direction=(code==GLFW_KEY_DOWN || code==GLFW_KEY_S)?1:-1;
            const int count=int(rows.size());
            const int previous=selected;
            do selected=(selected+count+direction)%count; while(!rows[selected].enabled);
            if(previous!=selected) cue(InterfaceSound::Navigate);
            message.clear();
        } else if(code==GLFW_KEY_ESCAPE && !repeat) back(win);
        else if((code==GLFW_KEY_ENTER || code==GLFW_KEY_KP_ENTER || code==GLFW_KEY_SPACE) && !repeat)
            activate(win,1);
        else if((code==GLFW_KEY_LEFT || code==GLFW_KEY_RIGHT) && !rows[selected].value.empty())
            activate(win,code==GLFW_KEY_LEFT?-1:1);
    }
    void pointer(const Window& win,float x,float py,bool click) {
        if(rows.empty() || request!=Back) return;
        int index=int(std::floor((py-top())/pitch()));
        if(dragging>=0) index=dragging;
        else if(index<0 || index>=int(rows.size()) || x<left() || x>left()+span() ||
                py-y(index)>pitch()-5 || !rows[index].enabled) return;
        if(selected!=index) cue(InterfaceSound::Navigate);
        selected=index;
        const Row row=rows[index];
        if(row.slider && (dragging>=0 || (click && x>=sliderX && x<=sliderX+sliderW))) {
            dragging=index;
            float t=std::clamp((x-sliderX)/sliderW,0.f,1.f);
            int value=row.minimum+int(std::round(t*(row.maximum-row.minimum)));
            if(*row.slider==value) return;
            *row.slider=value;
            cue(InterfaceSound::Adjust);
            dirty(win);
        } else if(click) activate(win,x<left()+span()-88?-1:1);
    }
    void release() {
        if(dragging>=0) changed=true;
        dragging=-1;
    }
    bool writing() const { return dragging>=0; }
    static constexpr float sliderX=330,sliderW=162;
private:
    InterfaceSound pending=InterfaceSound::None;
    Page root=Main;
    bool fullscreen=true;
    Window::Resolution resolution{};
    int dragging=-1;
    void dirty(const Window& win) {
        changed=true;
        message.clear();
        rebuild(win);
    }
    void rebuild(const Window&) {
        rows.clear();
        const auto add=[&](Action action,const char* label,std::string value="",bool enabled=true) {
            rows.push_back({action,label,value,enabled,nullptr,0,0});
        };
        const auto slider=[&](Action action,const char* label,int& v,int low,int high) {
            rows.push_back({action,label,std::to_string(v)+(action==Fov?"":"%"),true,&v,low,high});
        };
        const auto toggle=[&](Action action,const char* label,bool on) { add(action,label,on?"On":"Off"); };
        switch(page) {
            case Playing:case Loading:return;
            case Main:
                add(NewGame,"New Game");
                add(Continue,"Continue","",session || hasSave);
                add(Load,"Load Game","",hasSave);
                add(OpenSettings,"Settings");
                add(ShowControls,"Controls");
                add(Tour,"Cinematic Tour");
                add(Quit,"Quit");
                return;
            case Pause:
                add(Resume,"Resume");
                add(OpenSettings,"Settings");
                add(ShowControls,"Controls");
                add(Tour,"Cinematic Tour");
                add(ToMain,"Main Menu");
                add(Quit,"Quit");
                return;
            case Settings:
                add(OpenDisplay,"Display");
                add(OpenGraphics,"Graphics");
                add(OpenMouse,"Camera");
                add(OpenAudio,"Audio");
                if(root==Pause) {
                    add(Save,"Save Game");
                    add(Load,"Load Game","",hasSave);
                }
                break;
            case Display:
                add(Screen,"Screen mode",fullscreen?"Fullscreen":"Windowed");
                add(Resolution,"Resolution",std::to_string(resolution.first)+" x "+std::to_string(resolution.second));
                toggle(Vsync,"VSync",options.vsync);
                add(Limit,"FPS limit",options.cap?std::to_string(GameSettings::limits[options.cap]):"Unlimited");
                add(Apply,"Apply display mode");
                break;
            case Graphics:
                add(Quality,"Quality",GameSettings::presets[options.quality]);
                toggle(Fog,"Fog",options.fog);
                toggle(Lamps,"Street lights",options.lamps);
                toggle(Flicker,"Street light flicker",options.flicker);
                toggle(IndoorFlicker,"Indoor flicker and outages",options.indoorFlicker);
                add(OpenPost,"Post-processing");
                add(OpenOutdoors,"Weather and sky");
                break;
            case Outdoors:
                add(TimeOfDay,"Time of day",GameSettings::times[options.timeOfDay]);
                add(WeatherMode,"Weather",GameSettings::conditions[options.weather]);
                toggle(Lightning,"Lightning flashes",options.lightning);
                toggle(Foliage,"Wind in vegetation",options.foliage);
                slider(WeatherVolume,"Weather volume",options.weatherVolume,0,100);
                break;
            case Post:
                toggle(PostEnabled,"Visual effects",options.postProcessing);
                slider(Bloom,"Bloom",options.bloom,0,100);
                slider(Vignette,"Dynamic vignette",options.vignette,0,100);
                toggle(Reflections,"Reflections",options.reflections);
                toggle(Dust,"Dust particles",options.dust);
                add(OpenAdvancedPost,"Advanced effects");
                if(!options.postProcessing)
                    for(auto& row:rows) row.enabled=row.action==PostEnabled;
                break;
            case AdvancedPost:
                toggle(Occlusion,"Ambient occlusion (SSAO)",options.ssao);
                toggle(Fxaa,"Anti-aliasing (FXAA)",options.fxaa);
                toggle(Grading,"Room color grading",options.colorGrading);
                slider(Aberration,"Color fringing",options.aberration,0,100);
                slider(Grain,"Film grain",options.filmGrain,0,100);
                break;
            case Mouse:
                slider(Sensitivity,"Mouse sensitivity",options.sensitivity,10,300);
                slider(Fov,"Field of view",options.fov,45,100);
                slider(Motion,"Camera motion",options.motion,0,100);
                break;
            case Audio:
                slider(Master,"Master volume",options.master,0,100);
                slider(Music,"Music",options.music,0,100);
                slider(Effects,"Sound effects",options.effects,0,100);
                break;
            case Controls:break;
            default:
                add(Back,"Cancel");
                add(Accept,page==ConfirmQuit?"Quit":page==ConfirmLoad?"Load Game":"New Game");
                return;
        }
        add(Back,"Back");
    }
    void activate(const Window& win,int direction) {
        const auto row=rows[selected];
        if(!row.enabled) return;
        if(row.action!=Back)
            cue(row.value.empty()?InterfaceSound::Accept:InterfaceSound::Adjust);
        auto cycle=[direction](int i,int n) { return (i+direction+n)%n; };
        switch(row.action) {
            case Back:back(win);return;
            case NewGame:
                if(session) open(ConfirmNew,win);
                else request=NewGame;
                return;
            case Load:open(ConfirmLoad,win);return;
            case Quit:open(ConfirmQuit,win);return;
            case Accept:request=page==ConfirmQuit?Quit:page==ConfirmLoad?Load:NewGame;return;
            case OpenSettings:open(Settings,win);return;
            case OpenDisplay:open(Display,win);return;
            case OpenGraphics:open(Graphics,win);return;
            case OpenPost:open(Post,win);return;
            case OpenOutdoors:open(Outdoors,win);return;
            case OpenAdvancedPost:open(AdvancedPost,win);return;
            case OpenMouse:open(Mouse,win);return;
            case OpenAudio:open(Audio,win);return;
            case ShowControls:open(Controls,win);return;
            case Screen:
                fullscreen=!fullscreen;
                resolution=win.preferred[fullscreen];
                rebuild(win);
                return;
            case Resolution: {
                const auto& modes=win.modes[fullscreen];
                auto found=std::find(modes.begin(),modes.end(),resolution);
                resolution=modes[cycle(int(found-modes.begin()),int(modes.size()))];
                rebuild(win);
                return;
            }
            case Apply:
                options.fullscreen=fullscreen;
                options.width=resolution.first;
                options.height=resolution.second;
                applyDisplay=true;
                break;
            case Vsync:options.vsync=!options.vsync;break;
            case Limit:options.cap=cycle(options.cap,int(std::size(GameSettings::limits)));break;
            case Quality:options.quality=cycle(options.quality,4);break;
            case Fog:options.fog=!options.fog;break;
            case Lamps:options.lamps=!options.lamps;break;
            case Flicker:options.flicker=!options.flicker;break;
            case IndoorFlicker:options.indoorFlicker=!options.indoorFlicker;break;
            case PostEnabled:options.postProcessing=!options.postProcessing;break;
            case Reflections:options.reflections=!options.reflections;break;
            case Dust:options.dust=!options.dust;break;
            case Occlusion:options.ssao=!options.ssao;break;
            case Fxaa:options.fxaa=!options.fxaa;break;
            case Grading:options.colorGrading=!options.colorGrading;break;
            case TimeOfDay:options.timeOfDay=cycle(options.timeOfDay,int(std::size(GameSettings::times)));break;
            case WeatherMode:options.weather=cycle(options.weather,int(std::size(GameSettings::conditions)));break;
            case Lightning:options.lightning=!options.lightning;break;
            case Foliage:options.foliage=!options.foliage;break;
            case WeatherVolume:
            case Aberration:case Grain:
            case Bloom:case Vignette:
            case Master:case Music:case Effects:case Sensitivity:case Fov:case Motion:
                *row.slider=std::clamp(*row.slider+direction*(row.action==Fov?1:5),row.minimum,row.maximum);
                break;
            default:request=row.action;return;
        }
        dirty(win);
    }
};
}
