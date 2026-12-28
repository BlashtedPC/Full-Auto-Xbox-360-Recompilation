#pragma once
#include <cstdint>
#include <limits>
#include <map>
#include <mutex>
#include <utility>

namespace full_auto::sdl_origin {
inline constexpr std::uint32_t kSchema=1;
enum Capability : std::uint32_t { Motion=1,HasVirtualTransport=2,Wheel=4,WiiBare=8,WiiNunchuk=16 };
inline constexpr std::uint32_t kWiiScopeMask=WiiBare|WiiNunchuk;
constexpr std::uint32_t WiiHidApiScope(std::uint16_t vendor,std::uint16_t product,
    std::uint8_t driver,std::uint8_t extension,bool synthetic) noexcept {
  if(synthetic||vendor!=0x057e||(product!=0x0306&&product!=0x0330)||driver!='h')return 0;
  if(extension==128)return WiiBare;
  if(extension==129)return WiiNunchuk;
  return 0; // Classic, Pro, unknown mappings always use stock input.
}
struct OriginV1 {
  std::uint32_t bytes{},version{};
  std::uint64_t connection{},pad{};
  std::uint32_t instance{},family{},capabilities{};
  std::uint16_t vendor{},product{};
};
using DescribeOriginV1 = bool(*)(const void*,std::uint64_t,OriginV1*) noexcept;

class DriverTable {
 public:
  std::uint64_t Start(const void* source) {
    const std::lock_guard lock(m_);
    if(!source||sources_.contains(source)||next_==UINT64_MAX)return 0;
    sources_.emplace(source,Life{++next_,{}});
    return next_;
  }
  bool Announce(const void* source,std::uint64_t generation,OriginV1 id) {
    const std::lock_guard lock(m_);
    auto it=sources_.find(source);
    if(it==sources_.end()||it->second.generation!=generation||!id.pad||!id.instance||
       it->second.devices.contains(id.pad)||next_==UINT64_MAX)return false;
    id.bytes=sizeof(OriginV1);id.version=kSchema;id.connection=++next_;
    it->second.devices.emplace(id.pad,id);
    return true;
  }
  bool RefreshWii(const void* source,std::uint64_t generation,std::uint64_t pad,
                  std::uint32_t protocols) {
    if(protocols&~kWiiScopeMask||protocols==kWiiScopeMask)return false;
    const std::lock_guard lock(m_);
    auto it=sources_.find(source);
    if(it==sources_.end()||it->second.generation!=generation)return false;
    auto dev=it->second.devices.find(pad);
    if(dev==it->second.devices.end())return false;
    if((dev->second.capabilities&kWiiScopeMask)==protocols)return false;
    if(next_==UINT64_MAX){it->second.devices.erase(dev);return true;}
    dev->second.capabilities=(dev->second.capabilities&~kWiiScopeMask)|protocols;
    dev->second.connection=++next_;
    return true;
  }
  void Remove(const void* source,std::uint64_t generation,std::uint64_t pad) {
    const std::lock_guard lock(m_);
    auto it=sources_.find(source);
    if(it!=sources_.end()&&it->second.generation==generation)it->second.devices.erase(pad);
  }
  void Stop(const void* source,std::uint64_t generation) {
    const std::lock_guard lock(m_);
    const auto it=sources_.find(source);
    if(it!=sources_.end()&&it->second.generation==generation)sources_.erase(it);
  }
  bool Describe(const void* source,std::uint64_t pad,OriginV1& dest) {
    const std::lock_guard lock(m_);
    if(dest.bytes!=sizeof(OriginV1)||dest.version!=kSchema)return false;
    const auto life=sources_.find(source);
    if(life==sources_.end())return false;
    const auto found=life->second.devices.find(pad);
    if(found==life->second.devices.end())return false;
    dest=found->second;return true;
  }
 private:
  struct Life {
    std::uint64_t generation{};
    std::map<std::uint64_t,OriginV1> devices;
  };
  std::mutex m_;
  std::map<const void*,Life> sources_;
  std::uint64_t next_{};
};
}
