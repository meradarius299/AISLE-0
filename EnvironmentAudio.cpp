#include "EnvironmentAudio.hpp"
#include <glm/gtc/matrix_transform.hpp>
#ifdef _WIN32
#include <windows.h>
#include <xaudio2.h>
#else
#include "AudioLinux.hpp"
#endif
#include <iostream>

namespace gps {
namespace {
XAUDIO2_BUFFER bufferFor(const std::vector<float>& clip,bool loop) {
    XAUDIO2_BUFFER b{};
    b.AudioBytes=UINT32(clip.size()*sizeof(float));
    b.pAudioData=reinterpret_cast<const BYTE*>(clip.data());
    b.LoopCount=loop?XAUDIO2_LOOP_INFINITE:0;
    return b;
}
}
EnvironmentAudio::Channel::~Channel() {
    if(voice) voice->DestroyVoice();
}
void EnvironmentAudio::Channel::play(bool on) {
    if(!voice || on==playing) return;
    if(on) voice->Start();
    else voice->Stop();
    playing=on;
}
void EnvironmentAudio::Channel::stop() {
    play(false);
    if(voice) voice->FlushSourceBuffers();
    volume=0;
}

EnvironmentAudio::EnvironmentAudio(IXAudio2& engine,IXAudio2MasteringVoice* master):output(master) {
    static constexpr const char* names[]={
        "street0","street1","street2","tile0","tile1","tile2","carpet0","carpet1","carpet2",
        "metal0","metal1","metal2","brick0","brick1","brick2","wood0","wood1","wood2",
        "breath","gasp","whisper0","whisper1","whisper2","knock","slider","click","chime","power",
        "rain","wind","hum","motor","score","tension","musicbox","thunder",
        "drop_metal","drop_ceramic","drop_bottle","drop_card","drop_paper","lamp_crackle",
        "nav","adjust","accept","back","deny","bag","stow","paper","cover","handle","key","card","latch","bottle",
        "battery","register","scan","caught","plant","drain","attic","engine","hunter",
        "wade0","wade1","wade2","plunge","storm_roof","rain_store"
    };
    static_assert(std::size(names)==Count);
    for(int i=0;i<Count;++i) {
        const auto path=std::string("models/audio/")+names[i]+".wav";
        clips[i]=loadClip(path.c_str());
        if(clips[i].empty()) std::cerr<<"[Audio] Missing or invalid "<<path<<"\n";
    }
    const WAVEFORMATEX fmt{WAVE_FORMAT_IEEE_FLOAT,1,24000,96000,4,32,0};
    auto create=[&](Channel& c,int id=Count,float balance=0.f,float range=0.f) {
        if(id!=Count && clips[id].empty()) return;
        if(FAILED(engine.CreateSourceVoice(&c.voice,&fmt,XAUDIO2_VOICE_USEFILTER))) {
            std::cerr<<"[Audio] Could not create source voice\n";
            return;
        }
        c.balance=balance;
        c.range=range;
        if(id!=Count) {
            const auto buffer=bufferFor(clips[id],true);
            c.voice->SubmitSourceBuffer(&buffer);
        }
    };
    for(auto& c:events) create(c);
    for(auto& c:interfaceEvents) create(c);
    for(auto& c:engines) create(c,Engine,0,6.f);
    create(plant,Plant,-.18f);
    create(drain,Drain,.22f);
    create(attic,Attic,-.13f);
    create(rain,Rain,-.16f);
    create(stormRoof,StormRoof,-.16f);
    create(storeDrips,StoreDrips,.08f);
    create(wind,Wind,.35f);
    create(thunder);
    create(hum,Hum);
    create(motor,Motor);
    create(score,Score);
    create(tension,Tension);
    create(breath,Breath);
    create(musicBox,MusicBox,0,4.2f);
    musicBox.source={22.84f,1.65f,-1.11f};
}

void EnvironmentAudio::reset() {
    thunder.stop();
    for(auto& c:events) c.stop();
    for(auto& c:interfaceEvents) c.stop();
    for(auto& c:engines) { c.play(false); c.volume=0; }
    previous={};
    tickDelay=0;
    lastFoot=0;
    lastHunterStep=-1;
    const auto seed=air.rng();
    air={};
    air.rng.seed(seed);
    initialized=false;
    for(auto* c:{&rain,&stormRoof,&storeDrips,&wind,&hum,&motor,&score,&tension,&breath,&musicBox,&plant,&drain,&attic}) {
        c->play(false);
        c->volume=0;
    }
}

void EnvironmentAudio::position(Channel& c,float gain) {
    auto offset=c.range>0?V(listener*glm::vec4(c.source,1.f)):V(0);
    const auto stereo=sound::spatial(offset,c.range>0?c.range:1.f,c.balance);
    const float matrix[]={stereo.left,stereo.right};
    c.voice->SetOutputMatrix(output,1,2,matrix);
    c.voice->SetVolume(c.volume*gain);
    const XAUDIO2_FILTER_PARAMETERS filter{LowPassFilter,stereo.cutoff,1.f};
    c.voice->SetFilterParameters(&filter);
}

void EnvironmentAudio::loop(Channel& c,float level,float pitch,bool music) {
    if(!c.voice) return;
    const float gain=music?musicGain:effectsGain;
    c.volume+=(level-c.volume)*(1.f-std::exp(-dt*(level<c.volume?9.f:3.f)));
    if(c.volume<.0005f || gain<=0.f) { c.play(false); return; }
    position(c,gain);
    c.voice->SetFrequencyRatio(pitch);
    c.play(true);
}

// An idle voice can be reused without allocating or decoding during gameplay.
void EnvironmentAudio::emit(int id,float volume,float pitch,float balance,V source,float range,bool ui) {
    if(clips[id].empty() || effectsGain==0.f) return;
    Channel* pool=ui?interfaceEvents.data():events.data();
    const auto count=ui?interfaceEvents.size():events.size();
    for(size_t i=0;i<count;++i) {
        auto& c=pool[i];
        if(!c.voice || c.volume>0.f) continue;
        c.volume=volume;
        c.source=source;
        c.range=range;
        c.balance=balance;
        const auto buffer=bufferFor(clips[id],false);
        if(FAILED(c.voice->SubmitSourceBuffer(&buffer))) { c.volume=0; continue; }
        position(c,effectsGain);
        c.voice->SetFrequencyRatio(pitch);
        c.play(true);
        return;
    }
}

void EnvironmentAudio::refresh(Channel& c) {
    if(c.volume<=0) return;
    XAUDIO2_VOICE_STATE state{};
    c.voice->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
    if(!state.BuffersQueued) { c.play(false); c.volume=0; return; }
    position(c,effectsGain);
    c.play(true);
}

void EnvironmentAudio::updateInterface(const Shift& s,InterfaceSound cue) {
    for(auto& c:interfaceEvents) refresh(c);
    auto play=[&](Sound id,float gain,float pitch=1.f) {
        emit(id,gain,pitch,0,V(0),0,true);
    };
    const Overlay now{s.inventoryOpen,s.quest.journal,s.hunter.caught,s.quest.debrief,s.selection,s.lift.selection};
    if(now.caught && !previous.caught) play(Caught,.65f);
    else if(now.debrief && !previous.debrief) play(Chime,.38f);
    else if(now.journal!=previous.journal) play(now.journal?Paper:Cover,.52f);
    else if(now.bag!=previous.bag) play(now.bag?Bag:Stow,.42f);
    else if(now.floor>=0 && previous.floor<0) play(Click,.36f);
    else if(now.floor<0 && previous.floor>=0)
        play(s.lift.busy()?Accept:Back,.23f);
    else if(cue==InterfaceSound::None && ((now.bag && now.slot!=previous.slot) || now.floor!=previous.floor))
        cue=InterfaceSound::Navigate;
    previous=now;
    tickDelay=glm::max(0.f,tickDelay-dt);
    switch(cue) {
        case InterfaceSound::Navigate:case InterfaceSound::Adjust:
            if(tickDelay<=0.f) {
                play(cue==InterfaceSound::Adjust?Adjust:Nav,.21f,variation.pitch());
                tickDelay=.073f;
            }
            break;
        case InterfaceSound::Accept: play(Accept,.27f);break;
        case InterfaceSound::Back: play(Back,.2f);break;
        case InterfaceSound::Denied: play(Deny,.25f);break;
        default: break;
    }
}

void EnvironmentAudio::updateEvents(const Shift& s,V ear,float door) {
    const auto& lift=s.lift;
    const auto& feet=s.feet;
    const bool riding=lift.phase==Descent::Travel;
    const int material=3*int(sound::surface(lift,ear));
    if(lift.servicePending) emit(Latch,.49f,.73f);
    const int stride=s.hunter.active?int(s.hunter.stride/3.141593f):-1;
    if(stride>=0 && stride!=lastHunterStep)
        emit(Hunter,.46f,stride%2?.91f:1.f,0,s.hunter.pos,7.1f);
    lastHunterStep=stride;
    for(int i=0;i<Shift::EndTargets;i++) {
        const auto& d=s.drops[i];
        const auto id=Shift::Target(i);
        if(!d.impact || !s.visibleDrop(id)) continue;
        const int sound=Shift::paper(id)?PaperDrop:id==Shift::Vinyl?CardDrop:
            id==Shift::BrickCells || id==Shift::BrickKey?MetalDrop:
            id==Shift::MedicineA || id==Shift::MedicineB?BottleDrop:
            id==Shift::Badge || id==Shift::Card?CardDrop:id>=Shift::FuseA?CeramicDrop:MetalDrop;
        const float pitch=id==Shift::BrickKey?1.65f:id==Shift::Cells || id==Shift::BrickCells?1.32f:id==Shift::Torch?.89f:1.f;
        const float gain=sound==PaperDrop?.24f:sound==CardDrop?.31f:.44f;
        emit(sound,gain,pitch,0,d.end,6.f);
    }
    if(feet.splash && lift.extraFloor==Descent::Pool) {
        const float gain=feet.landed?.42f:feet.crouched?.14f:feet.running?.33f:.235f;
        const int sound=feet.landed?Plunge:WadeA+variation.next();
        emit(sound,gain*(.77f+.45f*feet.water),variation.pitch()*(feet.running?1.08f:1.f),
             feet.count%2?.085f:-.085f);
    } else if(feet.landed || (initialized && feet.count!=lastFoot)) {
        const float gain=feet.landed?.32f:feet.crouched?.065f:feet.running?.23f:.156f;
        const float speed=feet.landed?.82f:feet.running?1.06f:1.f;
        emit(material+variation.next(),gain,speed*variation.pitch(),feet.count%2?.055f:-.055f);
    }
    if(s.pickup!=Shift::Nothing) {
        const auto id=s.pickup;
        const Sound clip=Shift::paper(id)?Paper:id==Shift::Card || id==Shift::Badge || id==Shift::Vinyl?Card:
            id==Shift::BrickKey?Key:id==Shift::MedicineA || id==Shift::MedicineB?Bottle:
            id==Shift::Cells || id==Shift::BrickCells?Latch:Handle;
        emit(clip,clip==Bottle?.6f:.41f,variation.pitch());
    }
    if(initialized) {
        if(s.lit!=torch) emit(Click,.46f,s.lit?1.12f:.91f);
        if(s.charge>lastCharge) emit(Battery,.47f);
        if(s.calm>lastCalm) emit(Bottle,.65f,.82f);
        if(s.closed && !closed) emit(Register,.46f);
        if(s.recordPlaced && !placed) emit(Card,.43f,.74f);
        if(lift.surface() && !lift.inCabin && lastSlide==0 && s.slide>0) emit(Scan,.18f);
        if(s.quest.installed>installed)
            emit(lift.power?Power:Click,.6f,.87f,0,{24.31f,1.46f,-15.86f},4.f);
        if(!riding && travelling) emit(Chime,.38f);
        auto starting=[](float was,float now) {
            return (was==0.f && now>0.f) || (was==1.f && now<1.f);
        };
        if(lift.surface() && starting(lastDoor,door))
            emit(Slider,.41f,door>lastDoor?1.28f:.91f,0,{station::doorX,1.35f,0},4.f);
        if(starting(lastSlide,s.slide))
            emit(Slider,.54f,.78f,0,{20.31f,1.55f,8.76f},5.f);
    }
    lastFoot=feet.count;
    installed=s.quest.installed;
    lastCharge=s.charge;
    lastCalm=s.calm;
    closed=s.closed;
    placed=s.recordPlaced;
    lastDoor=door;
    lastSlide=s.slide;
    travelling=riding;
    torch=s.lit;
    initialized=true;

    const V forward(-listener[0][2],-listener[1][2],-listener[2][2]);
    using A=sound::Atmosphere;
    switch(air.advance(s,dt,ear,forward)) {
        case A::Gasp:emit(Gasp,.48f);break;
        case A::Whisper:emit(WhisperA+(whisper++%3),.46f,1.f,0,air.source,4.5f);break;
        case A::FalseStep: {
            emit(material+variation.next(),.53f,.84f,0,air.source,5.6f);
            break;
        }
        case A::Knock:emit(Knock,.42f,.89f,0,air.source,8.2f);break;
        default:break;
    }
}

void EnvironmentAudio::update(const Shift& s,const glm::mat4& view,
                              float door,float delta,float stamina,float effects,float music,const WeatherSound& weather,
                              std::optional<glm::vec3> crackle,InterfaceSound cue,const Traffic* traffic) {
    dt=delta;
    effectsGain=effects;
    updateInterface(s,cue);
    if(s.paused()) {
        if(!wasPaused) {
            thunder.play(false);
            for(auto& c:events) c.play(false);
            for(auto& c:engines) c.play(false);
            for(auto* c:{&rain,&stormRoof,&storeDrips,&wind,&hum,&motor,&score,&tension,&breath,&musicBox,&plant,&drain,&attic}) c->play(false);
        }
        wasPaused=true;
        lastFoot=s.feet.count;
        return;
    }
    wasPaused=false;
    const auto& lift=s.lift;
    const V drop(0,lift.depth,0);
    listener=glm::translate(view,-drop);
    const V ear(glm::inverse(listener)[3]);
    const bool talking=s.call==Shift::Call::Answered;
    const bool ringing=s.call==Shift::Call::Ringing;
    const float duck=talking?.17f:ringing?.49f:s.smiler.obscured()?.54f:1.f;
    effectsGain=effects*duck;
    musicGain=music*duck;

    for(auto& c:events) refresh(c);
    updateEvents(s,ear,door);
    if(crackle) {
        const float pitch=.98f+.075f*std::sin(s.time*2.7f);
        emit(Crackle,.35f,pitch,0,*crackle,5.5f);
    }

    const bool shop=ear.x>=station::doorX && ear.x<22.6f && std::abs(ear.z)<8.8f;
    const bool stockroom=ear.x>18.25f && ear.x<22.35f && ear.z>=8.8f && ear.z<11.84f;
    const bool moving=lift.phase==Descent::Travel;
    const bool halls=lift.inB6() && !moving;
    for(int i=0;i<Traffic::count;++i) {
        auto& channel=engines[i];
        if(!traffic || !lift.surface()) {
            channel.play(false);
            channel.volume=0;
            continue;
        }
        const auto& car=traffic->cars[i];
        const auto pose=Traffic::pose(car.s);
        channel.source={pose.pos.x,.65f,pose.pos.y};
        const glm::vec2 offset=glm::vec2(ear.x,ear.z)-pose.pos;
        const float distance=glm::length(offset);
        const float approach=car.speed*glm::dot(pose.forward,offset)/glm::max(distance,.5f);
        const float pitch=(.69f+.035f*traffic->lineup[i]+.035f*car.speed)*(1.f+approach/343.f);
        const float level=(shop || stockroom?.03f:.15f)*(1.f-glm::smoothstep(19.f,32.f,distance));
        loop(channel,level,pitch);
    }

    // Let each ambient layer fade out while the cabin travels.
    const int floor=moving?0:lift.extraFloor;
    const float room=lift.inCabin?.27f:1.f;
    const bool industrial=floor==Descent::Factory || floor==Descent::Garage ||
                          floor==Descent::Metro || floor==Descent::Venator;
    const bool water=floor==Descent::Pool || floor==Descent::Sewer;
    loop(plant,industrial?.137f*room:0.f,floor==Descent::Factory?1.13f:floor==Descent::Venator?.67f:.88f);
    loop(drain,water?.165f*room:0.f,floor==Descent::Pool?.82f:1.04f);
    loop(attic,floor==Descent::Mansion?.15f*room:0.f);
    const float wet=lift.surface()?weather.rain:0.f;
    const auto mix=sound::rainMix(ear,door,shop,stockroom,wet,weather.volume);
    const float gain=mix.exposure;
    if(wet>0 && gain>0) {
        loop(rain,mix.urban);
        loop(stormRoof,mix.roof);
        loop(storeDrips,mix.drips);
        loop(wind,.10f*wet*gain,.94f+.12f*wet);
    } else {
        for(auto* c:{&rain,&stormRoof,&storeDrips,&wind}) { c->play(false); c->volume=0.f; }
    }
    if(wet<1.f || gain<=0) {
        if(thunder.volume>0) thunder.stop();
    } else if(thunder.voice) {
        if(weather.thunder && !clips[Thunder].empty()) {
            thunder.stop();
            const auto buffer=bufferFor(clips[Thunder],false);
            if(SUCCEEDED(thunder.voice->SubmitSourceBuffer(&buffer))) {
                thunder.balance=weather.pan;
                thunder.voice->SetFrequencyRatio(weather.pitch);
                thunder.volume=.62f;
            }
        }
        if(thunder.volume>0) {
            XAUDIO2_VOICE_STATE state{};
            thunder.voice->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if(!state.BuffersQueued) thunder.stop();
            else { position(thunder,effectsGain*gain); thunder.play(true); }
        }
    }

    // In the brick room the gramophone is the only music source.
    if(s.inBrickRoom()) {
        score.play(false);
        score.volume=0;
        tension.play(false);
        tension.volume=0;
    } else loop(score,lift.surface()?.115f:halls?.212f:.094f,halls?.84f:1.f,true);
    if(s.playingRecord()) loop(musicBox,.35f,.94f,true);
    else {
        musicBox.play(false);
        musicBox.volume=0;
    }
    if(lift.surface() && !shop && !stockroom) {
        for(auto* c:{&hum,&motor,&tension}) {
            c->play(false);
            c->volume=0.f;
        }
    } else {
        const float indoor=lift.surface()?glm::smoothstep(13.45f,15.1f,ear.x):0.f;
        loop(hum,halls?(lift.power?.16f:.085f):floor==Descent::Hospital?.125f*room:.115f*indoor,halls?.83f:1.f);
        loop(motor,moving?.22f:0.f,.67f+.4f*std::sin(3.141593f*lift.elapsed/Descent::seconds));
        if(!s.inBrickRoom()) loop(tension,.36f*air.tension,.85f+.31f*air.tension,true);
    }
    const float fatigue=sound::breathIntensity(stamina);
    if(fatigue>0.f) {
        loop(breath,(s.feet.running?.17f:.32f)*fatigue,.84f+.52f*fatigue);
    } else {
        // Stop at the threshold without fading above it or discarding the loop.
        breath.play(false);
        breath.volume=0.f;
    }
}
}
