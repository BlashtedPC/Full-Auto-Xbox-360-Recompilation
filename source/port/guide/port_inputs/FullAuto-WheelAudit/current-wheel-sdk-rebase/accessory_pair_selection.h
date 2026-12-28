#pragma once
#include "sdl/raw_accessory_wire.h"
#include <algorithm>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace full_auto::wheel {
// Persist only a stable identity; SDL instance IDs are scoped to one connection.
struct SavedAccessoryIdentity {
  std::uint16_t vendor{}, product{};
  std::string serial;
  bool Valid() const noexcept {
    return vendor && product && !serial.empty() && serial.size() <= 96 &&
        std::none_of(serial.begin(), serial.end(), [](unsigned char c){ return c < 32 || c == 127; });
  }
};
struct AccessoryCandidate {
  std::uint32_t instance{};
  std::uint16_t vendor{},product{};
  std::string_view serial;
  bool physical_raw{}; // supplied only by the driver census, never by configuration
};
enum class PairState { Unconfigured, Invalid, Missing, Ambiguous, Ready };
struct ResolvedAccessory {
  PairState state;
  std::optional<RawAccessorySelectionV1> selection;
};
inline ResolvedAccessory ResolveAccessory(const std::optional<SavedAccessoryIdentity>& saved,
    const WheelAccessoryTicketV1& wheel, std::span<const AccessoryCandidate> devices,
    std::uint64_t epoch, std::uint8_t channel) {
  if (!saved) return {PairState::Unconfigured, {}};
  if (!saved->Valid() || wheel.bytes != sizeof(wheel) || wheel.version != kAccessoryAbi ||
      !wheel.wheel_pad || !wheel.wheel_connection || !wheel.wheel_instance ||
      wheel.reserved || !epoch || channel > 1) return {PairState::Invalid, {}};
  std::uint32_t instance = 0;
  for (const auto& d : devices) {
    if (!d.physical_raw || !d.instance || d.instance == wheel.wheel_instance ||
        d.vendor != saved->vendor || d.product != saved->product || d.serial != saved->serial)
      continue;
    if (instance) return {PairState::Ambiguous, {}};
    instance = d.instance;
  }
  if (!instance) return {PairState::Missing, {}};
  RawAccessorySelectionV1 s{};
  s.bytes=sizeof(s); s.version=kAccessoryAbi; s.wheel_pad=wheel.wheel_pad;
  s.wheel_connection=wheel.wheel_connection; s.epoch=epoch; s.wheel_instance=wheel.wheel_instance;
  s.accessory_instance=instance; s.vendor=saved->vendor; s.product=saved->product;
  s.channel=channel; s.serial_bytes=static_cast<std::uint8_t>(saved->serial.size());
  std::copy(saved->serial.begin(),saved->serial.end(),s.serial);
  return {PairState::Ready,s};
}
inline bool RejectSharedAccessory(ResolvedAccessory& pedals, ResolvedAccessory& shifter) {
  if (!pedals.selection || !shifter.selection ||
      pedals.selection->accessory_instance != shifter.selection->accessory_instance) return false;
  pedals = {PairState::Invalid, {}};
  shifter = {PairState::Invalid, {}};
  return true;
}
}
