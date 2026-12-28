#pragma once
#include <cmath>
#include <cstdint>
#include <optional>
namespace full_auto::custom_music::tu1 {
inline constexpr std::uint32_t kTitle=0x534507D5;
inline constexpr std::uint32_t kEngineSlot=0x82719D5C, kEngineVtable=0x820C3FF8;
inline constexpr std::uint32_t kLookup=0x823331A0, kSetCategoryVolume=0x823333A8;
inline constexpr unsigned kMusic=2;
struct Live {
  std::uint32_t title{}, engine{}, vtable{}, lookup{}, setter{};
  std::uint64_t generation{};
  unsigned music_lookup{}, music_parent{};
  float effective{}, base{};
  bool authoritative{};
};
struct Route {
  std::optional<Live> (*query)();
  // On native audio owner thread, check same live generation + expected root
  // gain under lock/coherent native transaction; invoke stock setter with
  // r3=engine/r4=Music/f1=relative. Verify exact effective root readback.
  // No store if any validation fails. Never accept just the stock HRESULT.
  bool (*commit)(const Live&,float relative,float expected_effective);
};
class Lease {
  Route route_;
  std::optional<Live> saved_;
  static bool Good(const Live& s) {
    return s.authoritative && s.title==kTitle && s.engine && s.generation &&
      s.vtable==kEngineVtable && s.lookup==kLookup && s.setter==kSetCategoryVolume &&
      s.music_lookup==kMusic && s.music_parent==0 && std::isfinite(s.effective) &&
      s.effective>=0 && std::isfinite(s.base) && s.base>0;
  }
public:
  explicit Lease(Route r):route_(r){}
  bool Apply(bool mute) {
    if(!route_.query||!route_.commit) return false;
    auto live=route_.query();
    if(!live || !Good(*live)) return false;
    if(mute) {
      if(saved_) return saved_->generation==live->generation &&
          saved_->engine==live->engine && live->effective==0;
      const auto restore=live->effective/live->base;
      if(!std::isfinite(restore) || live->base*restore!=live->effective) return false;
      if(!route_.commit(*live,0,0)) return false;
      saved_=live; return true;
    }
    if(!saved_) return true;
    if(saved_->generation!=live->generation || saved_->engine!=live->engine) {
      saved_.reset(); return false; // Never restore into recycled/new audio state.
    }
    if(live->effective!=0 || live->base!=saved_->base) return false; // no overwrite of new stock changes
    if(!route_.commit(*live,saved_->effective/saved_->base,saved_->effective)) return false;
    saved_.reset(); return true;
  }
};
}
