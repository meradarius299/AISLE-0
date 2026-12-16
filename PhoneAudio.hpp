#pragma once
#include "Weather.hpp"
#include "Shift.hpp"
#include "GameSettings.hpp"
#include "InterfaceSound.hpp"
#include <vector>
#include <optional>
#include <memory>

struct IXAudio2;
struct IXAudio2MasteringVoice;
struct IXAudio2SourceVoice;

namespace gps {
class EnvironmentAudio;
class Traffic;
class PhoneAudio {
public:
    PhoneAudio();
    ~PhoneAudio();
    PhoneAudio(const PhoneAudio&)=delete;
    PhoneAudio& operator=(const PhoneAudio&)=delete;
    void update(const Shift& shift,const glm::mat4& view,float door,float dt,float stamina,const WeatherSound& weather={},
                std::optional<glm::vec3> crackle={},InterfaceSound cue=InterfaceSound::None,const Traffic* traffic=nullptr);
    void mix(const GameSettings& options,bool menu,float dt);
    void resetPlayback();

private:
    IXAudio2* engine=nullptr;
    IXAudio2MasteringVoice* output=nullptr;
    IXAudio2SourceVoice* voice=nullptr;
    IXAudio2SourceVoice* effect=nullptr;
    IXAudio2SourceVoice* heart=nullptr;
    IXAudio2SourceVoice* soundtrack=nullptr;
    std::vector<float> theme;
    bool musicPlaying=false;
    float themeLevel=0.f;
    std::unique_ptr<EnvironmentAudio> environment;
    float effectsGain=1.f,musicGain=1.f;
    std::vector<float> pulse;
    void updateHeartbeat(const Shift& s);
    bool effectActive=false, effectPaused=false;
    void updateEffect(const Shift& shift,const glm::mat4& view);
    bool ownsCOM=false, paused=false;
    Shift::Call current=Shift::Call::Silent;
    // XAudio2 citeste direct din aceste buffere pana la oprirea vocii.
    std::vector<float> ring, pickup, sting;
};
}
