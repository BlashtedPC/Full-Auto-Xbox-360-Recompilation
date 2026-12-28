#pragma once
#include "async_music_decode.h"
#include "music_handoff_coordinator.h"
#include <SDL3/SDL_init.h>
#include <cmath>

namespace full_auto::music_guide {
struct StockPort {
  bool (*quiet)(const MixEvidence&){};
  void (*restore)(const MixEvidence&){};
};
// Main application/audio command lane only. Native mixer never opens a file
// or touches an SDL stream. Session evidence crosses back by copied fields.
class SdlWavRuntime {
 public:
  explicit SdlWavRuntime(StockPort port):port_(port){}
  SdlWavRuntime(const SdlWavRuntime&)=delete;
  SdlWavRuntime& operator=(const SdlWavRuntime&)=delete;
  ~SdlWavRuntime(){StopPlayingAndDiscardPrepared();} // native owner handles explicit shutdown restore
  bool Supply(Decoded d){
    if(!d.stamp.Valid()||!d.wave||!d.wave->buffer||!d.wave->length)return false;
    decoded_=std::move(d);return true;
  }
  bool PrepareSuspended(const Command& command){
    const WorkStamp expected{command.owner,command.session,command.revision,command.sequence};
    if(!decoded_||decoded_->stamp!=expected||!decoded_->wave||
       !(SDL_WasInit(SDL_INIT_AUDIO)&SDL_INIT_AUDIO))return false;
    auto payload=std::exchange(decoded_,std::nullopt);
    auto& pcm=*payload->wave;
    AutoStream next{SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&pcm.spec,nullptr,nullptr)};
    if(!next||!SDL_AudioStreamDevicePaused(next.get())||!SDL_SetAudioStreamGain(next.get(),gain_)||
       !SDL_PutAudioStreamData(next.get(),pcm.buffer.get(),static_cast<int>(pcm.length))||
       !SDL_FlushAudioStream(next.get()))return false;
    prepared_=std::move(next);return true;
  }
  bool RequestOriginalQuiet(const MixEvidence& ev) {return port_.quiet&&port_.restore&&port_.quiet(ev);}
  void RequestOriginalRestore(const MixEvidence& ev) {if(port_.restore)port_.restore(ev);}
  bool StartPreparedStream(){
    if(stream_||!prepared_||!SDL_ResumeAudioStreamDevice(prepared_.get()))return false;
    stream_=std::move(prepared_);
    ++changes_;
    return true;
  }
  bool SwitchPreparedStream(){
    if(!stream_||!prepared_||!SDL_PauseAudioStreamDevice(stream_.get()))return false;
    if(!SDL_ResumeAudioStreamDevice(prepared_.get())){
      SDL_ResumeAudioStreamDevice(stream_.get());return false;
    }
    stream_=std::move(prepared_);++changes_;
    return true;
  }
  void DiscardPrepared(){prepared_.reset();decoded_.reset();}
  void StopPlayingAndDiscardPrepared(){stream_.reset();DiscardPrepared();}
  bool IsStreamHealthy()const{
    if(!stream_||!SDL_GetAudioStreamDevice(stream_.get())||SDL_AudioStreamDevicePaused(stream_.get()))return false;
    return SDL_GetAudioStreamQueued(stream_.get())>=0&&SDL_GetAudioStreamAvailable(stream_.get())>=0;
  }
  bool NeedsNextFile()const{
    return stream_&&IsStreamHealthy()&&SDL_GetAudioStreamQueued(stream_.get())==0&&
           SDL_GetAudioStreamAvailable(stream_.get())==0;
  }
  std::optional<int> Queued()const{
    return stream_?std::optional<int>(SDL_GetAudioStreamQueued(stream_.get())):std::nullopt;
  }
  bool SetGain(float volume){
    if(!std::isfinite(volume)||volume<0||volume>1)return false;
    if(stream_&&!SDL_SetAudioStreamGain(stream_.get(),volume))return false;
    if(prepared_&&!SDL_SetAudioStreamGain(prepared_.get(),volume))return false;
    gain_=volume;return true;
  }
  unsigned StreamStarts()const{return changes_;}
 private:
  struct Destroy { void operator()(SDL_AudioStream* s)const{SDL_DestroyAudioStream(s);}};
  using AutoStream=std::unique_ptr<SDL_AudioStream,Destroy>;
  StockPort port_;
  std::optional<Decoded> decoded_;
  AutoStream prepared_,stream_;
  float gain_=1.0f;
  unsigned changes_{};
};
}
