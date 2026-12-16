#pragma once
#include <FAudio.h>
using DWORD=uint32_t;
using UINT32=uint32_t;
using BYTE=uint8_t;
using WAVEFORMATEX=FAudioWaveFormatEx;
using XAUDIO2_BUFFER=FAudioBuffer;
using XAUDIO2_VOICE_STATE=FAudioVoiceState;
using XAUDIO2_FILTER_PARAMETERS=FAudioFilterParameters;
constexpr auto WAVE_FORMAT_PCM=FAUDIO_FORMAT_PCM;
constexpr auto WAVE_FORMAT_IEEE_FLOAT=FAUDIO_FORMAT_IEEE_FLOAT;
constexpr auto XAUDIO2_LOOP_INFINITE=FAUDIO_LOOP_INFINITE;
constexpr auto XAUDIO2_VOICE_USEFILTER=FAUDIO_VOICE_USEFILTER;
constexpr auto XAUDIO2_END_OF_STREAM=FAUDIO_END_OF_STREAM;
constexpr auto XAUDIO2_VOICE_NOSAMPLESPLAYED=FAUDIO_VOICE_NOSAMPLESPLAYED;
constexpr auto LowPassFilter=FAudioLowPassFilter;
inline bool FAILED(uint32_t n){return n!=0;}
inline bool SUCCEEDED(uint32_t n){return n==0;}
struct IXAudio2MasteringVoice {
    FAudioVoice* v;
    void SetVolume(float f){FAudioVoice_SetVolume(v,f,0);}
    void DestroyVoice(){FAudioVoice_DestroyVoice(v);delete this;}
};
struct IXAudio2SourceVoice {
    FAudioVoice* v;
    void SetVolume(float f){FAudioVoice_SetVolume(v,f,0);}
    void DestroyVoice(){FAudioVoice_DestroyVoice(v);delete this;}
    void Start(){FAudioSourceVoice_Start(v,0,0);}
    void Stop(){FAudioSourceVoice_Stop(v,0,0);}
    void FlushSourceBuffers(){FAudioSourceVoice_FlushSourceBuffers(v);}
    uint32_t SubmitSourceBuffer(const FAudioBuffer* b){return FAudioSourceVoice_SubmitSourceBuffer(v,b,nullptr);}
    void SetOutputMatrix(IXAudio2MasteringVoice* out,int a,int b,const float* m){
        FAudioVoice_SetOutputMatrix(v,out->v,a,b,m,0);
    }
    void SetFrequencyRatio(float f){FAudioSourceVoice_SetFrequencyRatio(v,f,0);}
    void SetFilterParameters(const FAudioFilterParameters* p){FAudioVoice_SetFilterParameters(v,p,0);}
    void GetState(FAudioVoiceState* s,uint32_t flags){FAudioSourceVoice_GetState(v,s,flags);}
};
struct IXAudio2 {
    FAudio* audio;
    void Release(){FAudio_Release(audio);delete this;}
    uint32_t CreateMasteringVoice(IXAudio2MasteringVoice** out,int channels){
        FAudioVoice* v=nullptr;
        auto r=FAudio_CreateMasteringVoice(audio,&v,channels,0,0,0,nullptr);
        if(!r) *out=new IXAudio2MasteringVoice{v};
        return r;
    }
    uint32_t CreateSourceVoice(IXAudio2SourceVoice** out,const FAudioWaveFormatEx* fmt,uint32_t flags=0){
        FAudioVoice* v=nullptr;
        auto r=FAudio_CreateSourceVoice(audio,&v,fmt,flags,2.f,nullptr,nullptr,nullptr);
        if(!r) *out=new IXAudio2SourceVoice{v};
        return r;
    }
};
inline uint32_t XAudio2Create(IXAudio2** out){
    FAudio* f=nullptr;
    auto r=FAudioCreate(&f,0,FAUDIO_DEFAULT_PROCESSOR);
    if(!r)*out=new IXAudio2{f};
    return r;
}
