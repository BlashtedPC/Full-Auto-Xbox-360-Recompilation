#pragma once
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>

namespace full_auto::progression_qa {
// Transfers exactly one scoped result qualification between stock workers.
// Actual runtime, profile, native record and stock phases are still verified
// by the title on each side. The mailbox effects neither guest nor saved data.
template<class Evidence>
class OwnedFinishMailbox {
 public:
  struct Round { std::uint64_t serial{}; friend bool operator==(Round,Round)=default; };
  std::optional<Round> Begin() {
    const std::lock_guard lock(mutex_);
    entry_.reset();
    published_=false;
    if (serial_==UINT64_MAX) { usable_=false;return {}; }
    ++serial_;usable_=true;
    return Round{serial_};
  }
  void Withdraw() {
    const std::lock_guard lock(mutex_);
    usable_=false;
    entry_.reset();
  }
  bool Publish(Round round,std::uint32_t selected_record,Evidence proof) {
    const std::lock_guard lock(mutex_);
    if(!usable_||!round.serial||round.serial!=serial_||!selected_record||published_)return false;
    entry_.emplace(Entry{selected_record,std::move(proof)});
    published_=true;
    return true;
  }
  std::optional<Evidence> Take(std::uint32_t exact_record) {
    const std::lock_guard lock(mutex_);
    if(!usable_||!entry_||!exact_record||entry_->selected_record!=exact_record)return {};
    auto v=std::exchange(entry_,{});
    return std::move(v->proof);
  }
 private:
  struct Entry { std::uint32_t selected_record;Evidence proof; };
  std::mutex mutex_;
  std::optional<Entry> entry_;
  std::uint64_t serial_{};
  bool usable_{},published_{};
};
}
