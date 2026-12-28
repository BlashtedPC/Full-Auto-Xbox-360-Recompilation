#pragma once
#include <cstdint>

namespace full_auto::challenge_home {
// Observes a dedicated preview control. Never forwards or consumes game input.
class PreviewFocus {
 public:
  enum class Value { none, season, weekend };

  constexpr Value Update(std::uint64_t home_scope, std::uint32_t pad, bool held) noexcept {
    if (!home_scope || !pad) {
      scope_ = 0;
      pad_ = 0;
      observed_release_ = false;
      value_ = Value::none;
      return value_;
    }
    if (scope_ != home_scope || pad_ != pad) {
      scope_ = home_scope;
      pad_ = pad;
      observed_release_ = !held;
      value_ = Value::none;
      return value_;
    }
    if (!held) {
      observed_release_ = true;
    } else if (observed_release_) {
      observed_release_ = false;
      value_ = value_ == Value::none ? Value::season :
               value_ == Value::season ? Value::weekend : Value::none;
    }
    return value_;
  }

 private:
  std::uint64_t scope_{};
  std::uint32_t pad_{};
  bool observed_release_{};
  Value value_{Value::none};
};
}  // namespace full_auto::challenge_home

