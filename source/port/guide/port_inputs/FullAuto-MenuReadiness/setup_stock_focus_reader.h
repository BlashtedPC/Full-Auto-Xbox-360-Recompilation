#pragma once
#include <cstdint>
#include <optional>
namespace full_auto::menu {
inline constexpr std::uint32_t kTu1FocusFallback=0x8270FF98;
inline constexpr std::uint32_t kTu1FocusFirstSlot=0x8270FF9C;
struct NativeReceiver {
  std::uint32_t handle{},element{};
  bool fallback{};
};
template<class Word,class Resolve>
std::optional<NativeReceiver> StockReceiverForSeat(bool exact_tu1,std::uint8_t seat,
                                                  Word word,Resolve resolve) {
  if(!exact_tu1||(seat>3&&seat!=255))return {};
  const std::uint32_t address=seat==255?kTu1FocusFallback:kTu1FocusFirstSlot+4u*seat;
  auto chosen=word(address);
  // A failed read is not equivalent to a real zero and cannot grant fallback.
  if(!chosen)return {};
  bool fallback=seat==255;
  if(!*chosen&&seat!=255) {
    chosen=word(kTu1FocusFallback);fallback=true;
  }
  if(!chosen||!*chosen)return {};
  const auto elem=resolve(*chosen);
  if(!elem||!*elem||*elem>UINT32_MAX-236)return {};
  const auto flags=word(*elem+236);
  if(!flags||(*flags&4u))return {};
  return NativeReceiver{*chosen,*elem,fallback};
}
}
