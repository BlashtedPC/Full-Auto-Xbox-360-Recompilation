#pragma once
#include <atomic>
#include <cstdint>
#include <string_view>

namespace full_auto::rewards::garage {
enum class Status : std::uint8_t { preview_only, locked_local, earned_local, equipped_local };
struct Readout {
  bool available{};
  Status week{}, month{};
  constexpr Status For(std::string_view id) const noexcept {
    if(!available)return Status::preview_only;
    if(id=="streak-week-decal")return week;
    if(id=="streak-month-livery")return month;
    return Status::preview_only;
  }
};

// Contains only two allowlisted UI states, never owner IDs, native records,
// unlock commands, or transactable cosmetic data. One lock-free copy at draw.
class Bridge final {
 public:
  static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
  bool Advance(std::uint64_t generation) noexcept {
    if(!generation||generation>kMaxGeneration)return false;
    auto before=word_.load(std::memory_order_relaxed);
    while (generation>(before>>5)) {
      if(word_.compare_exchange_weak(before,generation<<5,std::memory_order_acq_rel))return true;
    }
    return false;
  }
  bool Publish(std::uint64_t generation,Status week,Status month) noexcept {
    if(!generation||generation>kMaxGeneration||!Valid(week)||!Valid(month))return false;
    auto before=word_.load(std::memory_order_relaxed);
    const auto after=(generation<<5)|16|(unsigned(month)<<2)|unsigned(week);
    while((before>>5)==generation) {
      if(word_.compare_exchange_weak(before,after,std::memory_order_acq_rel))return true;
    }
    return false;
  }
  bool Clear(std::uint64_t generation) noexcept {
    if(!generation||generation>kMaxGeneration)return false;
    auto before=word_.load(std::memory_order_relaxed);
    while((before>>5)==generation) {
      if(word_.compare_exchange_weak(before,generation<<5,std::memory_order_acq_rel))return true;
    }
    return false;
  }
  Readout Read(bool private_actions_withheld) const noexcept {
    if(private_actions_withheld)return {};
    const auto snapshot=word_.load(std::memory_order_acquire);
    if(!(snapshot&16))return {};
    return {true, Status(snapshot&3),Status((snapshot>>2)&3)};
  }
 private:
  static constexpr std::uint64_t kMaxGeneration=UINT64_MAX>>5;
  static constexpr bool Valid(Status s) noexcept {
    return s>=Status::locked_local&&s<=Status::equipped_local;
  }
  std::atomic<std::uint64_t> word_{};
};
// No publisher is wired by the Guide patch. The default always reads preview.
inline Bridge title_garage_readout;
}
