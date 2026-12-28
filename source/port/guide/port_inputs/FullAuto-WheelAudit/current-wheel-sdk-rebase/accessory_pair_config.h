#pragma once
#include "accessory_pair_selection.h"
#include "../independent_pedal_calibration.h"
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace full_auto::wheel {
struct SavedPedalPair {
  SavedAccessoryIdentity device;
  unsigned brake_axis{}, gas_axis{};
  full_auto::pedals::AxisEndpoint brake,gas;
  bool Valid() const noexcept {
    return device.Valid() && brake_axis<16 && gas_axis<16 && brake_axis!=gas_axis &&
      brake.Usable() && gas.Usable();
  }
};
struct SavedShifterPair {
  SavedAccessoryIdentity device;
  unsigned up{},down{};
  bool Valid() const noexcept { return device.Valid() && up<64 && down<64 && up!=down; }
};
struct SavedAccessoryPairs {
  std::optional<SavedPedalPair> pedals;
  std::optional<SavedShifterPair> shifter;
  bool Valid() const noexcept {
    if ((pedals&&!pedals->Valid()) || (shifter&&!shifter->Valid())) return false;
    if (!pedals || !shifter) return true;
    const auto& p=pedals->device; const auto& s=shifter->device;
    return p.vendor!=s.vendor || p.product!=s.product || p.serial!=s.serial;
  }
};
// Only stable identities and mappings are stored. Never save live handles, epochs,
// samples, or any serials to the cloud. Caller owns local-only atomic file writes.
inline std::optional<std::string> EncodeAccessoryPairs(const SavedAccessoryPairs& value) {
  if(!value.Valid()) return {};
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out<<"full-auto-accessories-v1\n";
  auto id=[&](const SavedAccessoryIdentity& i){out<<i.vendor<<' '<<i.product<<' '<<std::quoted(i.serial);};
  auto end=[&](const full_auto::pedals::AxisEndpoint& e){out<<' '<<e.rest<<' '<<e.pressed<<' '<<e.rest_deadzone_q15<<' '<<e.pressed_deadzone_q15;};
  if(value.pedals) {
    const auto& p=*value.pedals;
    out<<"pedals "; id(p.device); out<<' '<<p.brake_axis<<' '<<p.gas_axis; end(p.brake); end(p.gas); out<<'\n';
  }
  if(value.shifter) {
    const auto& s=*value.shifter;
    out<<"shifter "; id(s.device); out<<' '<<s.up<<' '<<s.down<<'\n';
  }
  return out.str();
}
inline std::optional<SavedAccessoryPairs> DecodeAccessoryPairs(std::string_view text) {
  if(text.size()>512 || text.find('\0')!=text.npos) return {};
  std::istringstream in{std::string(text)};
  in.imbue(std::locale::classic());
  std::string line;
  if(!std::getline(in,line))return {};
  if(!line.empty()&&line.back()=='\r')line.pop_back();
  if(line!="full-auto-accessories-v1")return {};
  SavedAccessoryPairs value;
  while(std::getline(in,line)) {
    if(!line.empty()&&line.back()=='\r')line.pop_back();
    std::istringstream row{line}; row.imbue(std::locale::classic());
    std::string kind; unsigned v{},p{};
    SavedAccessoryIdentity id;
    if(!(row>>kind>>v>>p)||!v||v>65535||!p||p>65535)return {};
    row>>std::ws;
    if(row.peek()!='"'||!(row>>std::quoted(id.serial)))return {};
    id.vendor=static_cast<std::uint16_t>(v); id.product=static_cast<std::uint16_t>(p);
    if(!id.Valid())return {};
    auto end=[&](full_auto::pedals::AxisEndpoint& e){
      int rest{},pressed{}; unsigned a{},b{};
      if(!(row>>rest>>pressed>>a>>b)||rest<-32768||rest>32767||
         pressed<-32768||pressed>32767||a>6553||b>6553)return false;
      e={static_cast<std::int16_t>(rest),static_cast<std::int16_t>(pressed),
         static_cast<std::uint16_t>(a),static_cast<std::uint16_t>(b)};
      return e.Usable();
    };
    if(kind=="pedals"&&!value.pedals) {
      SavedPedalPair pair{std::move(id),0,0,{},{}};
      if(!(row>>pair.brake_axis>>pair.gas_axis)||!end(pair.brake)||!end(pair.gas)||!pair.Valid())return {};
      value.pedals=std::move(pair);
    } else if(kind=="shifter"&&!value.shifter) {
      SavedShifterPair pair{std::move(id),0,0};
      if(!(row>>pair.up>>pair.down)||!pair.Valid())return {};
      value.shifter=std::move(pair);
    } else return {};
    row>>std::ws; if(!row.eof())return {};
  }
  return value.Valid()?std::optional<SavedAccessoryPairs>(std::move(value)):std::nullopt;
}
}

