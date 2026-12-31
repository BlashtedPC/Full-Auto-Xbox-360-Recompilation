#pragma once
#include "racer_keyboard.h"
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

namespace full_auto::menu {
enum class CarPromptRole { accept, back, inspect, settings, previous_tab, count };
struct CarKeyboardBinding {std::string_view setting,fallback;};
inline constexpr std::array<CarKeyboardBinding,static_cast<unsigned>(CarPromptRole::count)> kCarPromptKeyBindings{{
  {"hid.keybind_a","Enter / LMB"}, {"hid.keybind_b","Esc / RMB"}, {"full_auto.car_skin_key","R"},
  {"hid.keybind_right_shoulder","E"}, {"hid.keybind_left_shoulder","Q"}
}};
class CarPromptBindingRevision {
 public:
  using Snapshot=std::array<std::string,kCarPromptKeyBindings.size()>;
  template <class Reader> bool Refresh(Reader read){
    Snapshot fresh;
    for(unsigned n=0;n<fresh.size();++n){
      const auto& k=kCarPromptKeyBindings[n];
      const auto v=read(k.setting);
      fresh[n]=v?RacerKeyLabel(*v,"Unbound"):std::string(k.fallback);
    }
    if(known_&&fresh==snapshot_)return false;
    if(revision_==std::numeric_limits<std::uint64_t>::max()) {
      revision_=0;snapshot_={};known_=false;exhausted_=true;return false;
    }
    if(exhausted_)return false;
    snapshot_=std::move(fresh);++revision_;known_=true;return true;
  }
  std::uint64_t Generation()const{return known_?revision_:0;}
  std::string_view Label(CarPromptRole role)const {
    const auto r=static_cast<unsigned>(role);
    return !known_||r>=snapshot_.size()?std::string_view{}:std::string_view(snapshot_[r]);
  }
 private:
  Snapshot snapshot_{};
  std::uint64_t revision_{};
  bool known_{},exhausted_{};
};
}

