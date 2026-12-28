#pragma once
#include "music_catalog_adapter.h"
#include "sdl_wav_runtime.h"

namespace full_auto::music_guide {
// Runs from the application's existing tick, not an ImGui draw call or the
// native mixer lock. Scanner and decoder prepare bounded local data separately.
class SdlMusicService {
 public:
  explicit SdlMusicService(StockPort port):transport_(port),h_(transport_){}
  SdlMusicService(const SdlMusicService&)=delete;
  ~SdlMusicService()=default;
  Mailbox& SettingsPort(){return ui_;}
  bool BindCatalog(Catalog c) {
    // Application must call Stop() and confirm the former lease before a
    // different saved profile becomes visible or owns the soundtrack.
    if(!c.owner||!c.session||!c.revision||(draining_&&h_.Current()!=Phase::off))return false;
    if(catalog_&&(c.owner!=catalog_->owner||c.session!=catalog_->session)&&h_.Current()!=Phase::off)return false;
    if(!ui_.PublishLibrary(c.owner,c.session,MenuLabels(c)))return false;
    catalog_=std::move(c);
    draining_=false;
    return true;
  }
  void ApplyCustomGain(float gain){(void)transport_.SetGain(gain);}
  void Stop(std::uint64_t now){
    decode_in_flight_=false;
    decoder_.Cancel();
    h_.CancelAll(now);
  }
  bool ConfirmNativeRetired(const RetirementEvidence& proof){
    return draining_&&h_.ConfirmNativeRetired(proof);
  }
  void DetachProfile(std::uint64_t now){
    if(draining_)return; // The retired route already has one exact restore pending.
    // Drop visibility and queued account actions immediately. Keep pumping
    // only the native restore until verified before binding the next owner.
    ui_.Revoke();
    active_.reset();
    queue_=PlaybackQueue{};
    catalog_.reset();
    announced_=Phase::unavailable;
    draining_=true;
    Stop(now);
  }
  void Tick(const MixEvidence& evidence,std::uint64_t now){
    h_.Tick(evidence,now);
    if(!catalog_)return;
    if(auto cmd=ui_.Read(catalog_->owner,catalog_->session)){
      active_=*cmd;
      decode_in_flight_=false;
      if(!decoder_.UpdateScope(Stamp(*cmd))){ui_.Report(*cmd,Phase::failed);return;}
      if(cmd->selection.kind==Kind::off){
        h_.Select(*cmd,evidence,now);
        ui_.Report(*cmd,h_.Current());
      }else{
        PlaybackQueue new_queue;
        if(!new_queue.Assign(*catalog_,*cmd,static_cast<std::uint32_t>(now^(now>>32)))||
             !QueueNext(new_queue,*cmd)){
          ui_.Report(*cmd,Phase::failed);active_.reset();return;
        }
        queue_=std::move(new_queue);
        ui_.Report(*cmd,Phase::preparing);
      }
      announced_=Phase::unavailable;
    }
    if(!active_)return;
    if(decode_in_flight_){
      if(auto packet=decoder_.Take(Stamp(*active_))){
        decode_in_flight_=false;
        if(transport_.Supply(std::move(*packet))) {
          h_.Select(*active_,evidence,now);
          if(h_.Current()==Phase::playing && h_.ActiveSequence()!=active_->sequence){
            ui_.Report(*active_,Phase::failed);active_.reset();return;
          }
          announced_=Phase::unavailable;
        }else{
          // No replacement without an opened WAV. If this was the tail of an
          // existing queue, let native music restore instead of silence.
          if(transport_.NeedsNextFile())h_.Off(now);
          ui_.Report(*active_,Phase::failed);
          active_.reset();return;
        }
      }else return;
    }
    const auto phase=h_.Current();
    if(phase==Phase::playing&&active_->selection.kind!=Kind::off&&transport_.NeedsNextFile()){
      if(!QueueNext(queue_,*active_))h_.Off(now);
    }
    if(announced_!=h_.Current()){
      announced_=h_.Current();
      ui_.Report(*active_,announced_,announced_==Phase::playing&&h_.ActiveSequence()==active_->sequence?std::optional(active_->selection):std::nullopt);
    }
  }
  Phase Status()const{return h_.Current();}
 private:
  static WorkStamp Stamp(const Command& c){return {c.owner,c.session,c.revision,c.sequence};}
  bool QueueNext(PlaybackQueue& queue,const Command& c){
    const auto next=queue.Next();
    if(!catalog_||!next)return false;
    if(!decoder_.Prepare({Stamp(c),catalog_->profile,*next}))return false;
    decode_in_flight_=true;
    return true;
  }
  Mailbox ui_;
  AsyncDecoder decoder_;
  SdlWavRuntime transport_;
  Handoff<SdlWavRuntime> h_;
  std::optional<Catalog> catalog_;
  std::optional<Command> active_;
  PlaybackQueue queue_;
  Phase announced_=Phase::unavailable;
  bool decode_in_flight_{},draining_{};
};
}
