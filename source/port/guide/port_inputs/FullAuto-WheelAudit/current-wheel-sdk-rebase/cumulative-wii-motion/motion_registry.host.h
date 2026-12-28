#pragma once
#include "attested_motion_lane.host.h"
#include <SDL3/SDL_timer.h>
#include <windows.h>

namespace full_auto::sdl_origin {
inline constexpr std::uint32_t kMotionApiVersion=1;
enum class MotionOperation : std::uint32_t { Arm=1, Withdraw=2, Read=3 };
struct MotionAccessV1 {
  std::uint32_t bytes{},version{};
  MotionOperation operation{};
  std::uint32_t reserved{};
  MotionGrant grant{};
  MotionReport response{};
};
using ObserveWiiMotionV1=bool(*)(const void*,MotionAccessV1*) noexcept;

// No pad pointer or writable SDL handle crosses this optional interface.
class MotionRegistry {
 public:
  bool Sync(const void* source,const OriginV1& origin) {
    const std::lock_guard lock(m_);
    if(!source||!origin.pad)return false;
    auto row=slots_.find({source,origin.pad});
    if((origin.capabilities&(Motion|kWiiScopeMask|HasVirtualTransport))!=(Motion|WiiBare)){
      if(row!=slots_.end()){
        // Preserve the high-water mark for that existing identity.
        row->second.Sync(origin);
      }
      return false;
    }
    if(row==slots_.end())row=slots_.try_emplace({source,origin.pad}).first;
    row->second.Sync(origin);
    return row->second.Enabled(GetTickCount64());
  }
  void Feed(const void* source,std::uint64_t pad,std::uint32_t instance,
            std::uint64_t timestamp,std::array<float,3> data) {
    const std::lock_guard lock(m_);
    const auto entry=slots_.find({source,pad});
    if(entry!=slots_.end())
      (void)entry->second.Feed(instance,timestamp,SDL_GetTicksNS(),GetTickCount64(),data);
  }
  bool Access(const void* source,MotionAccessV1& access) {
    if(!source||access.bytes!=sizeof(access)||access.version!=kMotionApiVersion||
       access.reserved||!access.grant)return false;
    const std::lock_guard lock(m_);
    const auto entry=slots_.find({source,access.grant.pad});
    if(entry==slots_.end())return false;
    const auto now=GetTickCount64();
    switch(access.operation){
      case MotionOperation::Arm:return entry->second.Arm(access.grant,now,SDL_GetTicksNS());
      case MotionOperation::Withdraw:entry->second.Withdraw(access.grant);return true;
      case MotionOperation::Read:{
        access.response={};
        const auto frame=entry->second.Read(access.grant,now);
        if(!frame)return false;
        access.response=*frame;return true;
      }
      default:return false;
    }
  }
  void Removed(const void* source,std::uint64_t pad) {
    const std::lock_guard lock(m_);
    slots_.erase({source,pad});
  }
  void Stop(const void* source) {
    const std::lock_guard lock(m_);
    for(auto it=slots_.begin();it!=slots_.end();)
      if(it->first.first==source)it=slots_.erase(it);else ++it;
  }
 private:
  // Explicit pointer total-order for unrelated in-process driver objects.
  struct Order {
    bool operator()(std::pair<const void*,std::uint64_t> a,
                    std::pair<const void*,std::uint64_t> b) const noexcept {
      if(a.first==b.first)return a.second<b.second;
      return std::less<const void*>{}(a.first,b.first);
    }
  };
  std::mutex m_;
  std::map<std::pair<const void*,std::uint64_t>,AttestedMotionLane,Order> slots_;
};
}
