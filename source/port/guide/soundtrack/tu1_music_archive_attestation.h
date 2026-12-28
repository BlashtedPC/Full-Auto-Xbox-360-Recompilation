// Private archive-specific witness. Does not accept the loose XGS.
#pragma once
#include "tu1_music_root_lease.h"
#include <array>
#include <cstdint>
#include <optional>
#include <span>
namespace full_auto::custom_music::tu1 {
inline constexpr uint32_t kSettingsInitCall=0x8218A1CC, kSettingsInitReturn=0x8218A1D0;
inline constexpr size_t kSettingsBankSize=1177;
using Digest=std::array<uint8_t,32>;
inline constexpr Digest kSettingsBankSha{
  0x1d,0x56,0x59,0x37,0x23,0x9b,0x85,0x61,0xc1,0x58,0x88,0x29,0x06,0x38,0x3f,0x6b,
  0xf6,0xe3,0x73,0x6e,0x30,0x87,0x5c,0x07,0x66,0x07,0x93,0xc9,0x13,0x66,0xd5,0x71};
struct InitReceipt {
  uint64_t ticket{};
  uint32_t engine{},settings{},gains{};
};
class SettingsAttestation {
  uint64_t serial_{},owner_{};
  InitReceipt trusted_{};
  uint32_t awaiting_{};
public:
  // Diagnostic-only. All methods must run under one native owner thread.
  // Do not allow a disk preflight, bare title identity or guest ptr as proof.
  void Invalidate() { awaiting_=0; trusted_={}; owner_=0; }
  // 8218A1CC: r3=engine, r4=runtime argument block, next PC=8218A1D0.
  // ReadGuestWord returns bounded guest BE32; ReadGuestBytes copies exactly
  // N bytes into local memory or fails. The production engine is never called here.
  template<class ReadGuestWord,class ReadGuestBytes,class Hash>
  uint64_t Begin(uint32_t title,uint32_t site,uint64_t owner,uint32_t engine,
                 uint32_t argument,ReadGuestWord word,ReadGuestBytes bytes,Hash hash) {
    if(title!=kTitle || site!=kSettingsInitCall) return 0;
    Invalidate();
    if(!owner || !engine || engine>UINT32_MAX-128 || !argument ||
       argument>UINT32_MAX-11 || serial_==UINT64_MAX || word(kEngineSlot)!=engine ||
       word(engine)!=kEngineVtable || word(kEngineVtable+40)!=kLookup ||
       word(kEngineVtable+48)!=kSetCategoryVolume) return 0;
    // The stock initializer receives the actual in-memory XGS bytes here,
    // even when stashed from an archive instead of loaded as a loose file.
    auto p=word(argument+4), n=word(argument+8);
    if(!p||!*p||n!=kSettingsBankSize||*p>UINT32_MAX-(kSettingsBankSize-1)) return 0;
    std::array<uint8_t,kSettingsBankSize> raw;
    if(!bytes(*p,std::span<uint8_t>(raw)) || hash(std::span<const uint8_t>(raw))!=kSettingsBankSha) return 0;
    owner_=owner; awaiting_=engine;
    return ++serial_;
  }
  template<class ReadGuestWord>
  bool Finish(uint32_t title,uint32_t site,uint64_t owner,uint64_t ticket,
              int32_t result,ReadGuestWord word) {
    if(title!=kTitle || site!=kSettingsInitReturn || !ticket ||
       owner!=owner_ || ticket!=serial_ || !awaiting_) return false;
    uint32_t engine=awaiting_;
    awaiting_=0;
    if(result<0 || word(kEngineSlot)!=engine || word(engine)!=kEngineVtable) return false;
    auto settings=word(engine+124);
    if(!settings||!*settings||*settings>UINT32_MAX-124) return false;
    auto gains=word(*settings+120);
    if(!gains||!*gains||*gains>UINT32_MAX-80) return false;
    trusted_={serial_,engine,*settings,*gains};
    return true;
  }
  template<class ReadGuestWord>
  std::optional<InitReceipt> ForLockedSample(uint64_t owner,uint32_t engine,ReadGuestWord word) const {
    if(!trusted_.ticket||owner!=owner_||engine!=trusted_.engine||word(kEngineSlot)!=engine ||
       word(engine)!=kEngineVtable || word(kEngineVtable+40)!=kLookup ||
       word(kEngineVtable+48)!=kSetCategoryVolume || word(engine+124)!=trusted_.settings ||
       word(trusted_.settings+120)!=trusted_.gains) return {};
    return trusted_;
  }
};
}
