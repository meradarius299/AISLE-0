#pragma once
#include "Weather.hpp"
#include "Soundscape.hpp"
#include "InterfaceSound.hpp"
#include "Traffic.hpp"
#include <array>
#include <vector>
#include <optional>

struct IXAudio2;
struct IXAudio2MasteringVoice;
struct IXAudio2SourceVoice;

namespace gps {
std::vector<float> loadClip(const char* path,int channels=1);

class EnvironmentAudio {
    using V=glm::vec3;
    using Clip=std::vector<float>;
    enum Sound { StreetA, StreetB, StreetC, TileA, TileB, TileC, CarpetA, CarpetB, CarpetC,
        MetalA, MetalB, MetalC, BrickA, BrickB, BrickC, WoodA, WoodB, WoodC,
        Breath, Gasp, WhisperA, WhisperB, WhisperC, Knock, Slider, Click, Chime, Power,
        Rain, Wind, Hum, Motor, Score, Tension, MusicBox, Thunder, MetalDrop, CeramicDrop, BottleDrop, CardDrop, PaperDrop, Crackle,
        Nav, Adjust, Accept, Back, Deny, Bag, Stow, Paper, Cover, Handle, Key, Card, Latch, Bottle,
        Battery, Register, Scan, Caught, Plant, Drain, Attic, Engine, Hunter,
        WadeA, WadeB, WadeC, Plunge, StormRoof, StoreDrips, Count };
    struct Channel {
        IXAudio2SourceVoice* voice=nullptr;
        V source{};
        float volume=0,range=0,balance=0;
        bool playing=false;
        void play(bool on);
        void stop();
        ~Channel();
    };
    std::array<Clip,Count> clips;
    std::array<Channel,12> events;
    std::array<Channel,5> interfaceEvents;
    std::array<Channel,Traffic::count> engines;
    Channel rain,stormRoof,storeDrips,wind,thunder,hum,motor,score,tension,breath,musicBox,plant,drain,attic;
    IXAudio2MasteringVoice* output;
    sound::Atmosphere air;
    sound::StepVariation variation;
    bool initialized=false,wasPaused=false;
    unsigned lastFoot=0;
    int whisper=0,installed=0,lastHunterStep=-1;
    float lastDoor=0,lastSlide=0,lastCharge=0,lastCalm=0;
    bool torch=false,travelling=false,closed=false,placed=false;
    struct Overlay {
        bool bag=false,journal=false,caught=false,debrief=false;
        int slot=0,floor=-1;
    } previous;
    float tickDelay=0;
    glm::mat4 listener{1.f};
    float effectsGain=1,musicGain=1,dt=0;
    void position(Channel& c,float gain);
    void loop(Channel& c,float level,float pitch=1.f,bool music=false);
    void emit(int id,float volume,float pitch=1.f,float balance=0,V source=V(0),float range=0,bool ui=false);
    void refresh(Channel& c);
    void updateInterface(const Shift& s,InterfaceSound cue);
    void updateEvents(const Shift& s,V ear,float door);
public:
    EnvironmentAudio(IXAudio2& engine,IXAudio2MasteringVoice* master);
    EnvironmentAudio(const EnvironmentAudio&)=delete;
    EnvironmentAudio& operator=(const EnvironmentAudio&)=delete;
    void reset();
    void update(const Shift& s,const glm::mat4& view,
                float door,float delta,float stamina,float effects,float music,const WeatherSound& weather={},
                std::optional<glm::vec3> crackle={},InterfaceSound cue=InterfaceSound::None,const Traffic* traffic=nullptr);
};
}
