#pragma once
#include "music_guide_mailbox.h"
#include "wav_handle_windows.h"
#include <SDL3/SDL_audio.h>
#include <atomic>
#include <condition_variable>
#include <memory>
#include <thread>

namespace full_auto::music_guide {
struct WorkStamp {
  std::uint64_t owner{},session{},revision{},sequence{};
  friend bool operator==(WorkStamp,WorkStamp)=default;
  bool Valid()const{return owner&&session&&revision&&sequence;}
};
struct CandidateFile {WorkStamp stamp;std::filesystem::path owning_profile,file_relative_to_profile;};
struct PcmBuffer {
  struct Free {void operator()(Uint8* p)const{SDL_free(p);}};
  SDL_AudioSpec spec{};
  std::unique_ptr<Uint8,Free> buffer;
  Uint32 length{};
};
struct Decoded { WorkStamp stamp;std::optional<PcmBuffer> wave;};
inline std::optional<PcmBuffer> DecodeOne(const CandidateFile& f){
  using full_auto::custom_music::ReadMusicWav;
  const auto file=ReadMusicWav(f.owning_profile,f.file_relative_to_profile);
  if(!file||file->empty())return {};
  auto* io=SDL_IOFromConstMem(file->data(),file->size());
  if(!io)return {};
  SDL_AudioSpec spec{};
  Uint8* raw=nullptr;Uint32 length{};
  if(!SDL_LoadWAV_IO(io,true,&spec,&raw,&length))return {};
  PcmBuffer output{spec,std::unique_ptr<Uint8,PcmBuffer::Free>(raw),length};
  if(!output.buffer||!length||length>128u*1024*1024||spec.freq<8000||spec.freq>192000||
     spec.channels<1||spec.channels>2)return {};
  return output;
}
class AsyncDecoder {
 public:
  AsyncDecoder():worker_([this](std::stop_token s){Run(s);}){}
  AsyncDecoder(const AsyncDecoder&)=delete;
  AsyncDecoder& operator=(const AsyncDecoder&)=delete;
  // Shutdown must occur on app-owned lifecycle lane, not inside a drawing
  // callback. At most one controlled-size local decode may finish before join.
  ~AsyncDecoder(){worker_.request_stop();cv_.notify_all();}
  bool UpdateScope(WorkStamp current) {
    std::lock_guard lock(m_);
    if(!current.Valid()||current.session<scope_.session||
       (current.session==scope_.session&&(current.owner!=scope_.owner||current.sequence<=scope_.sequence))) return false;
    scope_=current;CancelLocked();return true;
  }
  void Cancel(){std::lock_guard lock(m_);CancelLocked();}
  bool Prepare(CandidateFile f){
    std::lock_guard lock(m_);
    if(f.stamp!=scope_||!scope_.Valid()||job_||ready_||(busy_==scope_&&busy_serial_==serial_)||
        f.owning_profile.empty()||f.file_relative_to_profile.empty())return false;
    job_=std::move(f);cv_.notify_one();return true;
  }
  std::optional<Decoded> Take(WorkStamp exact){
    std::lock_guard lock(m_);
    if(exact!=scope_||!ready_||ready_->stamp!=exact)return {};
    return std::exchange(ready_,std::nullopt);
  }
 private:
  void CancelLocked(){if(++serial_==0)++serial_;job_.reset();ready_.reset();}
  void Run(std::stop_token stop){
    while(!stop.stop_requested()){
      std::optional<CandidateFile> selected;
      std::uint64_t lease{};
      {
        std::unique_lock lock(m_);
        if(!cv_.wait(lock,stop,[&]{return job_.has_value();}))return;
        selected=std::exchange(job_,std::nullopt);
        busy_=selected->stamp;busy_serial_=lease=serial_;
      }
      auto wave=DecodeOne(*selected); // worker only, not native mixer lock or UI frame
      {
        std::lock_guard lock(m_);
        if(!stop.stop_requested()&&selected->stamp==scope_&&lease==serial_)
          ready_=Decoded{selected->stamp,std::move(wave)};
        busy_={};
      }
    }
  }
  std::mutex m_;
  std::condition_variable_any cv_;
  WorkStamp scope_{},busy_{};
  std::uint64_t serial_{},busy_serial_{};
  std::optional<CandidateFile> job_;
  std::optional<Decoded> ready_;
  std::jthread worker_;
};
}
