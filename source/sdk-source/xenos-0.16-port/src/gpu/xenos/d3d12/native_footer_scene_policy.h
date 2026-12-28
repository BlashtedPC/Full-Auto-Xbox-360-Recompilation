#pragma once
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

namespace full_auto::menu {
inline constexpr std::uint64_t kTrackFooterSceneDiscriminant=std::uint64_t{1}<<63;
constexpr bool IsTrackFooterScene(std::uint64_t key) {
  return (key&kTrackFooterSceneDiscriminant) && (key&3u)==2u;
}
constexpr bool IsLoadoutFooterScene(std::uint64_t key) {
  return (key&kTrackFooterSceneDiscriminant) && (key&3u)==3u;
}
inline constexpr auto kHomeFooterPageBits=std::uint64_t{3}<<61;
inline constexpr auto kHomeFooterPayload=(std::uint64_t{1}<<61)-1;
constexpr bool IsHomeFooterScene(std::uint64_t key) {
  return (key&~kHomeFooterPayload)==kHomeFooterPageBits&&(key&kHomeFooterPayload);
}
constexpr std::optional<std::uint64_t> EncodeHomeFooterScene(std::uint64_t generation) {
  if (!generation||generation>kHomeFooterPayload) return {};
  return kHomeFooterPageBits|generation;
}
constexpr bool IsPauseSettingsFooterScene(std::uint64_t key) {
  return (key>>61)==2u;
}
constexpr bool IsArcadeBackFooterScene(std::uint64_t key) {
  return (key&kTrackFooterSceneDiscriminant)&&(key&3u)==1u;
}
constexpr bool IsPauseMainSelectFooterScene(std::uint64_t key) {
  return (key>>62)==3u&&(key&3u)==0u&&(key&((std::uint64_t{1}<<62)-1u));
}
constexpr bool IsArcadeAcceptBackFooterScene(std::uint64_t key) {
  return (key>>62)==2u&&(key&3u)==0u&&(key&((std::uint64_t{1}<<62)-1u));
}
// Deliberately distinct from old Car low-bit 1 and the existing high-scoped
// Track Setup child, Loadout, Arcade, Pause, and Home page tags.
inline constexpr auto kTrackParentHintPageBits=std::uint64_t{1}<<61;
// Low tag 1 is intentionally not ours: preserve the existing Car scope.
constexpr bool IsTrackParentHintNamespace(std::uint64_t key) {
  return (key>>61)==1u&&(key&3u)!=1u;
}
constexpr unsigned TrackParentHintMask(std::uint64_t key) {
  if(!IsTrackParentHintNamespace(key)||!((key&(kTrackParentHintPageBits-1u))>>2))return 0;
  switch(key&3u) {
    case 0: return 4u;   // X
    case 2: return 7u;   // A, B, X
    case 3: return 15u;  // A, B, X, RB
    default: return 0;
  }
}
constexpr std::optional<std::uint64_t> EncodeTrackParentHintScene(
    std::uint64_t generation,unsigned roles=4u) {
  if(!generation||generation>=(std::uint64_t{1}<<59))return {};
  const auto tag=roles==4u?0u:roles==7u?2u:roles==15u?3u:1u;
  if(tag==1u)return {};
  return kTrackParentHintPageBits|(generation<<2)|tag;
}
constexpr bool IsTrackParentHintScene(std::uint64_t key) {
  return TrackParentHintMask(key)!=0;
}
constexpr unsigned ObservedTrackParentHintMask(bool same_owner,bool accept_draw,
    bool back_draw,bool settings_draw) {
  if(!same_owner||!accept_draw||!back_draw)return 4u;
  return settings_draw?15u:7u;
}
// Role-3 permission is artwork only. This flag is never a settings input.
inline constexpr auto kArcadeMutedRbArtBit=std::uint64_t{1}<<61;
constexpr bool HasArcadeMutedRbArt(std::uint64_t key) {
  return (key&kArcadeMutedRbArtBit)&&
    (IsArcadeBackFooterScene(key)||IsArcadeAcceptBackFooterScene(key))&&
    ((key&((std::uint64_t{1}<<61)-1u))>>2)!=0;
}
constexpr std::optional<std::uint64_t> EncodeArcadeFooterArt(std::uint64_t generation,bool accept,
                                                          bool exact_muted_rb_draw) {
  if(!generation||generation>=(kArcadeMutedRbArtBit>>2))return {};
  return kTrackFooterSceneDiscriminant|(generation<<2)|(accept?0u:1u)|
         (exact_muted_rb_draw?kArcadeMutedRbArtBit:0u);
}
constexpr bool IsExtendedFooterScene(std::uint64_t key) {
  return IsTrackParentHintNamespace(key)||IsTrackFooterScene(key)||IsLoadoutFooterScene(key)||
         IsPauseSettingsFooterScene(key)||IsArcadeBackFooterScene(key)||IsPauseMainSelectFooterScene(key)||IsArcadeAcceptBackFooterScene(key)||IsHomeFooterScene(key);
}
constexpr unsigned ScopedNativeFooterMask(std::uint64_t key) {
  return IsTrackParentHintNamespace(key)?TrackParentHintMask(key):IsHomeFooterScene(key)?9u:IsTrackFooterScene(key)?7u:IsLoadoutFooterScene(key)?27u:IsPauseSettingsFooterScene(key)?3u:IsArcadeBackFooterScene(key)?(HasArcadeMutedRbArt(key)?10u:2u):IsPauseMainSelectFooterScene(key)?1u:IsArcadeAcceptBackFooterScene(key)?(HasArcadeMutedRbArt(key)?11u:3u):31u;
}
enum class NativeFooterPage : std::uint8_t { none=0, car_select=1, track_setup=2, loadout=3, pause_settings=4, arcade_back=5, pause_main_select=6, home=7, track_parent_hint=8 };
enum class NativeFooterAction : std::uint8_t { accept, back, inspect, reset, settings, previous_tab, open_track_setup };
enum class NativeFooterButton : std::uint8_t { south, east, west, right_shoulder, left_shoulder };
struct NativeFooterBinding {
  NativeFooterAction action;
  NativeFooterButton button;
  std::string_view input_setting;
};
constexpr std::optional<NativeFooterBinding> NativeFooterSlot(NativeFooterPage page, unsigned role) {
  using A=NativeFooterAction;
  using B=NativeFooterButton;
  if(page==NativeFooterPage::track_parent_hint){
    if(role==0)return NativeFooterBinding{A::accept,B::south,"hid.keybind_a"};
    if(role==1)return NativeFooterBinding{A::back,B::east,"hid.keybind_b"};
    if(role==2)return NativeFooterBinding{A::open_track_setup,B::west,"hid.keybind_x"};
    if(role==3)return NativeFooterBinding{A::settings,B::right_shoulder,"hid.keybind_right_shoulder"};
    return {};
  }
  if(page==NativeFooterPage::home){
    if(role==0)return NativeFooterBinding{A::accept,B::south,"hid.keybind_a"};
    if(role==3)return NativeFooterBinding{A::settings,B::right_shoulder,"hid.keybind_right_shoulder"};
    return {};
  }
  if (page!=NativeFooterPage::car_select && page!=NativeFooterPage::track_setup) return {};
  switch (role) {
    case 0: return NativeFooterBinding{A::accept,B::south,"hid.keybind_a"};
    case 1: return NativeFooterBinding{A::back,B::east,"hid.keybind_b"};
    case 2: return NativeFooterBinding{page==NativeFooterPage::car_select?A::inspect:A::reset,B::west,"hid.keybind_x"};
    case 3: if (page==NativeFooterPage::car_select) return NativeFooterBinding{A::settings,B::right_shoulder,"hid.keybind_right_shoulder"}; break;
    case 4: if (page==NativeFooterPage::car_select) return NativeFooterBinding{A::previous_tab,B::left_shoulder,"hid.keybind_left_shoulder"}; break;
  }
  return {};
}
struct NativeFooterObservation {
  NativeFooterPage page{};
  std::uint64_t generation{}, epoch{}, first_draw_ms{}, last_draw_ms{};
  unsigned drawn_roles{}, stock_bindings{};
  bool focused{}, guide_open{};
};
struct NativeFooterLease {
  NativeFooterPage page;
  std::uint64_t scene_key;
  std::uint64_t epoch;
  unsigned roles;
  friend constexpr bool operator==(const NativeFooterLease&,const NativeFooterLease&)=default;
};
constexpr std::optional<NativeFooterLease> NativeFooterLeaseAt(NativeFooterObservation o,std::uint64_t now) {
  constexpr std::uint64_t max_gen=std::numeric_limits<std::uint64_t>::max()>>2;
  const auto bits=o.page==NativeFooterPage::car_select?31u:o.page==NativeFooterPage::track_setup?7u:0u;
  if (!bits||!o.generation||o.generation>max_gen||!o.epoch||!o.first_draw_ms||
      !o.focused||o.guide_open||now<o.last_draw_ms||o.last_draw_ms<o.first_draw_ms||
      now-o.first_draw_ms>100||o.drawn_roles!=bits||o.stock_bindings!=bits) return {};
  return NativeFooterLease{o.page,(o.generation<<2)|static_cast<std::uint64_t>(o.page),o.epoch,bits};
}
constexpr bool NativeFooterAuthorizes(const NativeFooterLease& leased,
                                     const NativeFooterLease& rendered,unsigned role) {
  return leased==rendered && role<5 && bool(leased.roles & (1u<<role)) &&
         NativeFooterSlot(leased.page,role).has_value();
}
}
