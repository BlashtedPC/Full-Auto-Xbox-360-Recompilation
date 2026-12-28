#pragma once
#include "music_handoff_coordinator.h"
#include <cstdint>
namespace full_auto::soundtrack {
// A mount may have a valid WAV library even though this build or game copy
// cannot safely borrow the stock music route. Never advertise Play until the
// same bank/worker has given valid native evidence for this exact mount.
class MusicAvailabilityFence {
 public:
  bool Visible(std::uint64_t mount,const music_guide::MixEvidence& current,std::uint64_t now) {
    if(!mount||mount<=withdrawn_through_||mount<highest_mount_)return false;
    if(mount>highest_mount_){highest_mount_=mount;known_={};}
    if(!current.runtime_epoch||!current.native_music_bank||!current.worker){
      known_={};return false;
    }
    if(known_.runtime_epoch&&!known_.Same(current))known_={};
    if(current.Recent(now))known_=current;
    return known_.Same(current);
  }
  void Withdraw(std::uint64_t mount) {
    if(mount&&mount==highest_mount_){known_={};withdrawn_through_=mount;}
  }
 private:
  std::uint64_t highest_mount_{},withdrawn_through_{};
  music_guide::MixEvidence known_{};
};
}

