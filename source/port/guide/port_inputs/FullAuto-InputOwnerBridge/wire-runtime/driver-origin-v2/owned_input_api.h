#pragma once
#include "full_auto_owned_input_port.h"
#include <type_traits>

namespace full_auto::input_owner::wire {
// Private in-process adapter shared only between the exact pinned SDK build
// and a compatible title. No SDK interface version bump, network data, raw
// pointers to device state, unbounded callbacks or synthetic keystrokes.
inline constexpr std::uint32_t kVersion=1;
enum StateFlag:std::uint32_t {
  Focused=1u, Blocked=2u, Keyboard=4u, Synthetic=8u, Eligible=16u
};
enum AxisFlag:std::uint32_t { WheelX=1u,Pedals=2u };
struct NativeReadV1 {
  std::uint32_t bytes{},version{},user{},source{},physical_count{},flags{};
  std::uint64_t topology{},source_revision{},pad{};
  std::uint16_t held{},pressed{};
  std::int16_t x{};
  std::uint8_t brake{},accelerator{};
};
struct NativeEditsV1 {
  std::uint32_t bytes{},axes{};
  // A mask applies to both the held snapshot and the queued edge snapshot;
  // pass the already-validated replacements, never "synthesize button press".
  std::uint16_t replace_mask{},held{},pressed{};
  std::int16_t x{};
  std::uint8_t brake{},accelerator{};
};
using Step=bool(*)(void* ctx,const NativeReadV1* original,NativeEditsV1* update) noexcept;
struct TitleProviderV1 {
  std::uint32_t bytes{},version{},allowed_axes{};
  std::uint16_t allowed_frontend_bits{};
  void* owner{};
  Step step{};
};
static_assert(std::is_trivially_copyable_v<NativeReadV1>&&
              std::is_standard_layout_v<NativeReadV1>&&
              std::is_trivially_copyable_v<NativeEditsV1>&&
              std::is_standard_layout_v<TitleProviderV1>);
// This version is additive and does not change the SDK input vtable.
// No allocator ownership crosses the module boundary.
struct ApiV1 {
  std::uint32_t bytes,version;
  std::uint64_t (*install)(const void*,const TitleProviderV1*) noexcept;
  bool (*withdraw)(const void*,std::uint64_t) noexcept;
};
using DiscoverV1=const ApiV1*(*)(std::uint32_t,std::uint32_t) noexcept;
inline constexpr char kExport[]="FullAuto_QueryOwnedNativeInputV1";
static_assert(std::is_standard_layout_v<ApiV1>);
// Optional V2 carries the exact driver identity from the same locked read.
// It is opaque, process-local and borrowed solely for this synchronous Step.
inline constexpr std::uint32_t kVersion2=2;
struct NativeReadV2 {
  std::uint32_t bytes{},version{};
  NativeReadV1 snapshot{};
  const void* source_identity{};
};
using StepV2=bool(*)(void*,const NativeReadV2*,NativeEditsV1*) noexcept;
struct TitleProviderV2 {
  std::uint32_t bytes{},version{},allowed_axes{};
  std::uint16_t allowed_frontend_bits{};
  void* owner{};
  StepV2 step{};
};
struct ApiV2 {
  std::uint32_t bytes,version;
  std::uint64_t (*install)(const void*,const TitleProviderV2*) noexcept;
  bool (*withdraw)(const void*,std::uint64_t) noexcept;
};
using DiscoverV2=const ApiV2*(*)(std::uint32_t,std::uint32_t) noexcept;
inline constexpr char kExport2[]="FullAuto_QueryOwnedNativeInputV2";
static_assert(std::is_trivially_copyable_v<NativeReadV2>&&
              std::is_standard_layout_v<TitleProviderV2>&&std::is_standard_layout_v<ApiV2>);
}
