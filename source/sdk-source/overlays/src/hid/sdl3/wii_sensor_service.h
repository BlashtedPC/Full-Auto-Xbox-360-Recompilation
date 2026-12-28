#pragma once
#include "attested_motion_lane.h"
#include "wii_calibration_identity_wire.h"
#include <map>
#include <memory>
#include <mutex>

namespace full_auto::sdl_origin {
// The owner-UI ticket can refresh SDL sensor events even while the game
// isn't polling. Hold a temporary driver-state reference, never a raw
// SDL gamepad pointer, and release the map lock before entering the driver.
class WiiSensorService {
 public:
  using Run=bool(*)(void*,const MotionGrant&) noexcept;
  using Identify=bool(*)(void*,WiiIdentityAccess&) noexcept;
  bool Start(const void* source,std::uint64_t generation,const std::shared_ptr<void>& state,Run run,Identify identify=nullptr){
    if(!source||!generation||!state||!run)return false;
    const std::lock_guard lock(mutex_);
    return sources_.emplace(source,Entry{generation,state,run,identify}).second;
  }
  void Stop(const void* source,std::uint64_t generation){
    const std::lock_guard lock(mutex_);
    const auto it=sources_.find(source);
    if(it!=sources_.end()&&it->second.generation==generation)sources_.erase(it);
  }
  bool Refresh(const void* source,const MotionGrant& exact){
    if(!source||!exact)return false;
    std::shared_ptr<void> borrowed;Run run{};
    {
      const std::lock_guard lock(mutex_);
      const auto it=sources_.find(source);
      if(it==sources_.end())return false;
      borrowed=it->second.state.lock();run=it->second.run;
    }
    return borrowed&&run(borrowed.get(),exact);
  }
  bool ReadIdentity(const void* source,WiiIdentityAccess& request){
    if(!source||request.bytes!=sizeof(request)||request.version!=kWiiIdentityVersion||
       request.reserved||!request.pad||!request.connection||!request.instance)return false;
    std::shared_ptr<void> borrowed;Identify fn{};
    {
      const std::lock_guard lock(mutex_);
      const auto it=sources_.find(source);
      if(it==sources_.end())return false;
      borrowed=it->second.state.lock();fn=it->second.identify;
    }
    return borrowed&&fn&&fn(borrowed.get(),request);
  }
 private:
  struct Entry {std::uint64_t generation;std::weak_ptr<void> state;Run run;Identify identify;};
  std::mutex mutex_;
  std::map<const void*,Entry> sources_;
};
}
