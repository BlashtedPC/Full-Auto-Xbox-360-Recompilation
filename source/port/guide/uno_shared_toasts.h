#pragma once
#include <algorithm>
#include <cmath>
#include <deque>
#include <cstdint>
#include <string>
#include <utility>

namespace full_auto {
enum class UnoToastKind { kInfo, kAchievement, kFriend, kMessage, kInvite };
struct UnoToast {
  UnoToastKind kind;
  std::string title;
  std::string body;
  int gamerpic = -1;
  std::string icon_path;
  uint64_t resource_id = 0;
  uint64_t account = 0;
  uint64_t generation = 0;
  uint64_t achievement_owner = 0;
  uint64_t achievement_instance = 0;
};

inline bool MailToastOwnerMatches(const UnoToast& t,std::uint64_t owner,std::uint64_t generation,
                                  bool unlocked,bool connected) noexcept {
  return unlocked&&connected&&owner&&generation&&t.kind==UnoToastKind::kMessage&&
         t.resource_id&&t.account==owner&&t.generation==generation;
}
struct ToastHitbox {
  float left = 0, top = 0, right = 0, bottom = 0;
  constexpr bool Contains(float x, float y) const {
    return x >= left && x < right && y >= top && y < bottom;
  }
};

// Only mark an unread row seen after the UI has actually accepted its toast.
// Rows that do not fit this batch or queue remain eligible on the next poll.
template<class Messages, class IdSet, class Accept>
unsigned QueueUnreadToastBatch(const Messages& messages, IdSet& seen, Accept accept) {
  unsigned shown=0;
  for (const auto& m:messages) {
    if (shown>=12 || seen.size()>=2048) break;
    if (!m.id || !m.unread || m.sent || seen.contains(m.id)) continue;
    if (!accept(m)) break;
    seen.insert(m.id);
    ++shown;
  }
  return shown;
}

class UnoToastQueue {
 public:
  static constexpr float kLifetime = 4.6f;
  static constexpr size_t kCapacity = 24;

  bool Push(UnoToast toast) {
    if (items_.size() >= kCapacity) return false;
    items_.push_back(std::move(toast));
    return true;
  }
  void Clear() { items_.clear(); time_ = 0.0f; }
  void WithdrawSocial() {
    const bool replacing_front=!items_.empty()&&items_.front().account;
    std::erase_if(items_,[](const UnoToast& t){return t.account!=0;});
    if(replacing_front)time_=0.0f;
  }
  void Consume(const UnoToast& route) {
    if (items_.empty()) return;
    const auto& front = items_.front();
    if (front.kind != route.kind || !route.resource_id || front.resource_id != route.resource_id ||
        front.generation != route.generation || front.account != route.account) return;
    items_.pop_front();
    time_ = 0.0f;
  }
  const UnoToast* Tick(float delta) {
    if (items_.empty()) return nullptr;
    time_ += std::isfinite(delta) ? std::clamp(delta, 0.0f, 0.25f) : 0.0f;
    if (time_ >= kLifetime) {
      items_.pop_front();
      time_ = 0.0f;
      return nullptr;
    }
    return &items_.front();
  }
  float Slide() const {
    const float t = 1.0f - std::clamp(time_ / 0.3f, 0.0f, 1.0f);
    return 1.0f - t * t * t;
  }
  float Alpha() const {
    return Slide() * (1.0f - std::clamp((time_ - (kLifetime - 0.4f)) / 0.4f, 0.0f, 1.0f));
  }

 private:
  std::deque<UnoToast> items_;
  float time_ = 0.0f;
};
}  // namespace full_auto
