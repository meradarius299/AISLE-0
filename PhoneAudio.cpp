#include "PhoneAudio.hpp"
#include "EnvironmentAudio.hpp"
#ifdef _WIN32
#include <windows.h>
#include <xaudio2.h>
#else
#include "AudioLinux.hpp"
#endif
#include <cstring>
#include <fstream>
#include <iostream>

namespace gps {
namespace {
constexpr int rate=24000;
constexpr float tau=6.2831853f;

// Two bursts of alternating metal bell strikes.
std::vector<float> makeRing() {
    std::vector<float> samples(int(rate*Shift::ringPeriod));
    for(int burst=0;burst<2;++burst) {
        for(int strike=0;strike<10;++strike) {
            const int start=int(rate*(burst*Shift::ringSpacing+strike*.056f));
            const float hz=(strike%2==0) ? 883.f : 1096.f;
            for(int i=0;i<rate/2;++i) {
                const float t=float(i)/rate, a=tau*hz*t;
                const float envelope=std::min(1.f,t*1200.f)*std::exp(-13.f*t);
                samples[start+i]+=.17f*envelope*(std::sin(a)+.46f*std::sin(1.71f*a)
                                                +.27f*std::sin(2.83f*a));
            }
        }
    }
    return samples;
}

}

// Effects are mono for positioning. The menu music is mixed in stereo.
std::vector<float> loadClip(const char* path,int channels) {
    if(channels!=1 && channels!=2) return {};
    std::ifstream in(path,std::ios::binary);
    char header[12];
    if(!in.read(header,sizeof header) || std::memcmp(header,"RIFF",4) ||
       std::memcmp(header+8,"WAVE",4)) return {};

    WAVEFORMATEX fmt{};
    char id[4];
    DWORD size;
    while(in.read(id,4) && in.read(reinterpret_cast<char*>(&size),4)) {
        const auto start=in.tellg();
        if(!std::memcmp(id,"fmt ",4)) {
            if(size<16 || !in.read(reinterpret_cast<char*>(&fmt),16)) return {};
        } else if(!std::memcmp(id,"data",4)) {
            if(fmt.wFormatTag!=WAVE_FORMAT_PCM || fmt.nChannels!=channels || fmt.wBitsPerSample!=16 ||
               fmt.nSamplesPerSec!=rate || size%(2*channels) || size>DWORD(rate*2*channels*60)) return {};
            std::vector<short> pcm(size/2);
            if(!in.read(reinterpret_cast<char*>(pcm.data()),size)) return {};
            std::vector<float> samples(pcm.size());
            for(size_t i=0;i<pcm.size();++i) samples[i]=pcm[i]/32768.f;
            return samples;
        }
        const std::streamoff paddedSize=std::streamoff(size)+(size&1);
        in.seekg(start+paddedSize);
    }
    return {};
}

PhoneAudio::PhoneAudio() {
#ifdef _WIN32
    ownsCOM=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
#endif
    const WAVEFORMATEX fmt{WAVE_FORMAT_IEEE_FLOAT,1,rate,rate*4,4,32,0};
    if(FAILED(XAudio2Create(&engine)) || FAILED(engine->CreateMasteringVoice(&output,2)) ||
       FAILED(engine->CreateSourceVoice(&voice,&fmt))) {
        std::cerr<<"[B6] Phone audio unavailable.\n";
        return;
    }
    environment=std::make_unique<EnvironmentAudio>(*engine,output);
    ring=makeRing();
    pickup=loadClip("models/below/phone_message.wav");
    if(pickup.empty()) std::cerr<<"[B6] Cannot load models/below/phone_message.wav\n";
    sting=loadClip("models/below/smiler.wav");
    if(sting.empty() || FAILED(engine->CreateSourceVoice(&effect,&fmt)))
        std::cerr<<"[B6] Smiler audio unavailable.\n";
    // Paired heart sounds.
    pulse.resize(rate*4/5);
    for(size_t i=0;i<pulse.size();++i) {
        float t=float(i)/rate;
        for(float start:{0.f,.168f}) if(t>=start) {
            float u=t-start;
            pulse[i]+=(start==0.f?.46f:.28f)*std::sin(tau*u*(69.f-62.f*u))*std::exp(-19.f*u);
        }
    }
    if(SUCCEEDED(engine->CreateSourceVoice(&heart,&fmt))) {
        XAUDIO2_BUFFER loop{};
        loop.AudioBytes=UINT32(pulse.size()*sizeof(float));
        loop.pAudioData=reinterpret_cast<const BYTE*>(pulse.data());
        loop.LoopCount=XAUDIO2_LOOP_INFINITE;
        heart->SubmitSourceBuffer(&loop);
    }
    theme=loadClip("models/audio/menu.wav",2);
    const WAVEFORMATEX stereo{WAVE_FORMAT_IEEE_FLOAT,2,rate,rate*8,8,32,0};
    if(!theme.empty() && SUCCEEDED(engine->CreateSourceVoice(&soundtrack,&stereo))) {
        XAUDIO2_BUFFER loop{};
        loop.AudioBytes=UINT32(theme.size()*sizeof(float));
        loop.pAudioData=reinterpret_cast<const BYTE*>(theme.data());
        loop.LoopCount=XAUDIO2_LOOP_INFINITE;
        soundtrack->SubmitSourceBuffer(&loop);
    } else std::cerr<<"[Audio] Menu music unavailable.\n";
}

PhoneAudio::~PhoneAudio() {
    environment.reset();
    if(soundtrack) soundtrack->DestroyVoice();
    if(heart) heart->DestroyVoice();
    if(effect) effect->DestroyVoice();
    if(voice) voice->DestroyVoice();
    if(output) output->DestroyVoice();
    if(engine) engine->Release();
#ifdef _WIN32
    if(ownsCOM) CoUninitialize();
#endif
}

void PhoneAudio::mix(const GameSettings& options,bool menu,float dt) {
    if(output) output->SetVolume(options.master*.01f);
    effectsGain=options.effects*.01f;
    musicGain=options.music*.01f;
    for(auto* channel:{voice,effect})
        if(channel) channel->SetVolume(effectsGain);
    if(!soundtrack) return;
    themeLevel+=((menu?.76f:0.f)-themeLevel)*(1.f-std::exp(-dt*(menu?4.f:7.f)));
    soundtrack->SetVolume(musicGain*themeLevel);
    const bool audible=menu || themeLevel>.0005f;
    if(audible==musicPlaying) return;
    musicPlaying=audible;
    if(audible) soundtrack->Start();
    else soundtrack->Stop();
}

void PhoneAudio::resetPlayback() {
    if(environment) environment->reset();
    if(heart) heart->Stop();
    for(auto* channel:{voice,effect}) {
        if(!channel) continue;
        channel->Stop();
        channel->FlushSourceBuffers();
    }
    current=Shift::Call::Silent;
    effectActive=effectPaused=paused=false;
}

void PhoneAudio::updateHeartbeat(const Shift& s) {
    if(heart) {
        if(s.paused() || s.fear<15 || s.lift.power) heart->Stop();
        else {
            float stress=s.fear*.01f;
            heart->SetVolume(.44f*stress*effectsGain);
            heart->SetFrequencyRatio(.8f+stress);
            heart->Start();
        }
    }
}

// A separate source lets the phone keep its place in the ringing cycle.
void PhoneAudio::updateEffect(const Shift& s,const glm::mat4& view) {
    if(!effect) return;
    const auto& scare=s.smiler;
    if(!scare.active()) {
        if(effectActive) {
            effect->Stop();
            effect->FlushSourceBuffers();
            effectActive=false;
        }
        return;
    }
    if(!effectActive) {
        XAUDIO2_BUFFER buffer{};
        buffer.Flags=XAUDIO2_END_OF_STREAM;
        buffer.AudioBytes=UINT32(sting.size()*sizeof(float));
        buffer.pAudioData=reinterpret_cast<const BYTE*>(sting.data());
        buffer.PlayBegin=UINT32(scare.elapsed*rate);
        if(buffer.PlayBegin>=sting.size() || FAILED(effect->SubmitSourceBuffer(&buffer))) return;
        effectActive=effectPaused=true;
    }
    // The intake of breath stays at the apparition's original position.
    // Center the impact even if the player turned during the blackout.
    const glm::vec3 world=scare.origin-glm::vec3(0,s.lift.depth,0);
    const glm::vec3 p(view*glm::vec4(world,1.f));
    const float pan=.8f*p.x/(.1f+glm::length(p))*(1.f-glm::smoothstep(.85f,Smiler::rush,scare.elapsed));
    const float stereo[]={std::sqrt(.5f-.5f*pan),std::sqrt(.5f+.5f*pan)};
    effect->SetOutputMatrix(output,1,2,stereo);
    if(effectPaused!=s.paused()) {
        effectPaused=s.paused();
        if(effectPaused) effect->Stop();
        else effect->Start();
    }
}

void PhoneAudio::update(const Shift& s,const glm::mat4& view,float door,float dt,float stamina,const WeatherSound& weather,
                              std::optional<glm::vec3> crackle,InterfaceSound cue,const Traffic* traffic) {
    if(!voice) return;
    if(environment) environment->update(s,view,door,dt,stamina,effectsGain,musicGain,weather,crackle,cue,traffic);
    updateHeartbeat(s);
    updateEffect(s,view);
    using Call=Shift::Call;
    const Call next=s.call==Call::Finished?Call::Silent:s.call;
    const bool changed=current!=next;
    if(changed) {
        voice->Stop();
        voice->FlushSourceBuffers();
        current=next;
        if(current==Call::Silent) return;
        const auto& samples=current==Call::Ringing ? ring : pickup;
        if(samples.empty()) return;
        XAUDIO2_BUFFER buffer{};
        buffer.Flags=XAUDIO2_END_OF_STREAM;
        buffer.AudioBytes=UINT32(samples.size()*sizeof(float));
        buffer.pAudioData=reinterpret_cast<const BYTE*>(samples.data());
        buffer.LoopCount=current==Call::Ringing ? XAUDIO2_LOOP_INFINITE : 0;
        if(FAILED(voice->SubmitSourceBuffer(&buffer))) {
            std::cerr<<"[B6] Cannot play phone sound.\n";
            return;
        }
    }
    if(current==Call::Silent) return;
    if(current==Call::Ringing && !s.paused()) {
        const auto world=b6::phoneMount-glm::vec3(0,s.lift.depth,0);
        const glm::vec3 p(view*glm::vec4(world,1.f));
        const auto mix=sound::spatial(p,5.6f);
        const float t=s.smiler.elapsed;
        const float duck=glm::smoothstep(0.f,.25f,t)*(1.f-glm::smoothstep(2.30f,Smiler::duration,t));
        const float stereo[]={(1.f-duck)*mix.left,(1.f-duck)*mix.right};
        voice->SetOutputMatrix(output,1,2,stereo);
    } else if(changed && current==Call::Answered) {
        const float stereo[]={.7f,.7f};
        voice->SetOutputMatrix(output,1,2,stereo);
    }
    if(changed || paused!=s.paused()) {
        paused=s.paused();
        if(paused) voice->Stop();
        else voice->Start();
    }
}
}
