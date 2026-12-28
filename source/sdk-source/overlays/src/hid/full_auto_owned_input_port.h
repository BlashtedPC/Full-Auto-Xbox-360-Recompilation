#pragma once
#include <rex/hid/pad.h>
#include <atomic>
#include <cstdint>
#include <limits>
#include <optional>
namespace full_auto::input_owner {
using rex::hid::PadState;
// This view is built only under InputSystem's lock, before state and transient
// press bits are merged. device is scoped to source, never a serial or VID/PID.
struct InputRead {
  std::uint64_t topology{},source_revision{},device{};
  unsigned user{},source_index{},physical_count{};
  bool focused{},blocked{},competing_keyboard{},synthetic{};
  friend bool operator==(const InputRead&,const InputRead&)=default;
  bool Eligible() const noexcept {
    return topology&&device&&user==0&&physical_count==1&&focused&&!blocked&&!competing_keyboard&&!synthetic;
  }
};
struct InputSample {PadState state;std::uint16_t presses{};};
using Handler=std::optional<InputSample>(*)(const InputRead&,InputSample) noexcept;
struct Provider {
  // Process-static provider and callback. This deliberately cannot expose
  // or call any SDK method under the InputSystem lock.
  Handler reduce{};
};
inline std::atomic<const Provider*> provider_query{};
inline std::atomic<std::uint64_t> topology_frontier{};
inline std::uint64_t NextTopology() noexcept {
  auto old=topology_frontier.load(std::memory_order_relaxed);
  while(old<std::numeric_limits<std::uint64_t>::max()){
    if(topology_frontier.compare_exchange_weak(old,old+1,std::memory_order_relaxed))
      return old+1;
  }
  return 0;
}
inline bool HasProvider() noexcept {return provider_query.load(std::memory_order_acquire)!=nullptr;}
inline InputSample Reduce(InputRead current,InputSample raw) noexcept {
  const auto* provider=provider_query.load(std::memory_order_acquire);
  if(!provider||!provider->reduce||current.synthetic)return raw;
  // Even a blocked physical read is delivered to the processor so a held
  // action must be released before remapping resumes. Never apply its output
  // when the SDK ownership/mixing conditions are unproven.
  auto change=provider->reduce(current,raw);
  if(!change||!current.Eligible())return raw;
  return *change;
}
}

