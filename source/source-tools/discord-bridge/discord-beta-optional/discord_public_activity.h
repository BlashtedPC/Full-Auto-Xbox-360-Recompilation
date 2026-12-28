#pragma once
#include <cstdint>
#include <string_view>
#include <string>

namespace full_auto::discord_presence {
enum class Phase:std::uint8_t { generic, menus, online_lobby, racing_solo, racing_online };
enum class Role:std::uint8_t { unknown, menu, waiting_lobby, active_race };
enum class Mode:std::uint8_t { unknown, offline_solo, online };
struct NativeFact {
  std::uint64_t title_epoch{}, phase_epoch{}, observed_ms{};
  Role role{};
  Mode mode{};
  bool exact_native_phase{}, native_session_membership{};
};
inline Phase Resolve(NativeFact f,std::uint64_t title,std::uint64_t epoch,std::uint64_t now) {
  if(!title||!epoch||f.title_epoch!=title||f.phase_epoch!=epoch||!f.observed_ms||now<f.observed_ms||
     now-f.observed_ms>250||!f.exact_native_phase)return Phase::generic;
  if(f.role==Role::menu&&f.mode==Mode::unknown&&!f.native_session_membership)return Phase::menus;
  if(f.role==Role::waiting_lobby&&f.mode==Mode::online&&f.native_session_membership)return Phase::online_lobby;
  if(f.role==Role::active_race&&f.mode==Mode::offline_solo&&!f.native_session_membership)return Phase::racing_solo;
  if(f.role==Role::active_race&&f.mode==Mode::online&&f.native_session_membership)return Phase::racing_online;
  return Phase::generic;
}
inline std::string_view Label(Phase p) noexcept {
  switch(p){
   case Phase::menus:return "In the Menus";
   case Phase::online_lobby:return "In an Online Lobby";
   case Phase::racing_solo:return "Racing Solo";
   case Phase::racing_online:return "Racing Online";
   default:return "Playing Full Auto (2006)";
  }
}
struct NativeLap {
  std::uint64_t title_epoch{}, race_epoch{}, observed_ms{};
  std::uint32_t current{}, total{};
  bool exact_snapshot{}, lap_counted_mode{};
};
inline std::string Format(Phase phase,NativeLap lap,std::uint64_t title,
                          std::uint64_t race,std::uint64_t now) {
  std::string value(Label(phase));
  if((phase!=Phase::racing_solo&&phase!=Phase::racing_online)||
     !lap.exact_snapshot||!lap.lap_counted_mode||!title||!race||
     lap.title_epoch!=title||lap.race_epoch!=race||!lap.observed_ms||
     now<lap.observed_ms||now-lap.observed_ms>250||
     !lap.current||lap.current>lap.total||lap.total>999)return value;
  value+=" (Lap "+std::to_string(lap.current)+"/"+std::to_string(lap.total)+")";
  return value;
}}
