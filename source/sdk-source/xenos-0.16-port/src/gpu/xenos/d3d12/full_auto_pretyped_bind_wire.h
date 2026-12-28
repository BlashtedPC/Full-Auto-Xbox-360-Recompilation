#pragma once
#include <array>
#include <cstdint>
#include <type_traits>
namespace full_auto_pretyped_bind {
using U=std::uint64_t; using W=std::uint32_t;
struct Request {W size{},abi{},role{},physical{},header{},viz{},initiator{},depth{},offset{},ib_base{},ib_size{},reserved{};U window{},occurrence{},invocation{},parent_packet{};};
struct Grant {W size{},abi{},role{},caption_bytes{};U token{},root{},title{},window{},bindings{},intent{},native_revision{},occurrence{};std::array<char,28> caption{};};
static_assert(sizeof(Request)==80&&sizeof(Grant)==112&&std::is_trivially_copyable_v<Request>&&std::is_trivially_copyable_v<Grant>);

struct Publication {W size{},abi{},ring_base{},ring_size{},primary_offset{},ib_base{},ib_size{},reserved{};U generation{},serial{},absolute_dword{};bool operator==(const Publication&)const=default;};
static_assert(sizeof(Publication)==56&&std::is_trivially_copyable_v<Publication>);
using SealFn=unsigned(*)(const Publication*);
using CaptionFn=unsigned(*)(const Publication*,const Request*,Grant*,std::uint8_t*,W);
using ActiveFn=unsigned(*)();
}
