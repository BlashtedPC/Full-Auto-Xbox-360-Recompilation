#pragma once
#include "held_media_mount.h"
#include <limits>
#include <mutex>
#include <optional>
namespace full_auto::music_guide {
struct TitleMountTicket {
  std::uintptr_t runtime{};
  std::uint64_t generation{};
  friend bool operator==(TitleMountTicket,TitleMountTicket)=default;
};
class AppMusicScope {
 public:
  // UI app's OnTitleLaunch runs only after TitleRuntime::Load. A fresh
  // generation is needed even when an allocator recycles the runtime pointer.
  std::optional<TitleMountTicket> Loaded(std::uint32_t title,std::uintptr_t runtime,
       std::uint64_t local_profile,const fs::path& config,const fs::path& user) {
    if(title!=0x534507D5||!runtime||!local_profile||!full_auto::local_media::DataRoot(config,user))return {};
    std::lock_guard guard(m_);
    if(current_||generation_==std::numeric_limits<std::uint64_t>::max())return {};
    const TitleMountTicket ticket{runtime,++generation_};
    current_=Entry{ticket,{title,local_profile,ticket.generation,config,user,true},false};
    return ticket;
  }
  bool Running(TitleMountTicket ticket,std::uintptr_t actual_runtime,std::uint32_t actual_title) {
    std::lock_guard guard(m_);
    if(!current_||current_->ticket!=ticket||actual_runtime!=ticket.runtime||
       actual_title!=current_->snapshot.title||current_->running)return false;
    current_->running=true;
    return true;
  }
  MediaMountSnapshot Snapshot() const {
    std::lock_guard guard(m_);
    return current_&&current_->running?current_->snapshot:MediaMountSnapshot{};
  }
  // This withdraws local UI scope, not an attestation of native mixer
  // destruction. The separate sound engine retirement proof is still needed.
  bool Withdraw(TitleMountTicket ticket) {
    std::lock_guard guard(m_);
    if(!current_||current_->ticket!=ticket)return false;
    current_.reset();
    return true;
  }
 private:
  struct Entry{TitleMountTicket ticket;MediaMountSnapshot snapshot;bool running{};};
  mutable std::mutex m_;
  std::optional<Entry> current_;
  std::uint64_t generation_{};
};
}

