#pragma once
#include <array>
#include <cstdint>
#include <optional>
namespace full_auto::progression_qa {
inline constexpr std::uint32_t kTu1Title=0x534507D5;
inline constexpr std::uint32_t kStockReadCaller=0x82351128;
inline constexpr std::uint32_t kIoSuccess=0,kIoPending=0x103;
struct IoStatusBlock {
  std::uint32_t status{},bytes{};
  friend constexpr bool operator==(IoStatusBlock,IoStatusBlock)=default;
};
constexpr IoStatusBlock BigEndianStatus(std::array<std::uint8_t,8> b) {
  const auto d=[&](unsigned i) {return (std::uint32_t(b[i])<<24)|(std::uint32_t(b[i+1])<<16)|
                                     (std::uint32_t(b[i+2])<<8)|std::uint32_t(b[i+3]);};
  return {d(0),d(4)};
}
struct IoReadProbe {
  std::uint32_t guest_title{},return_pc{},requested{},iosb_address{},buffer_address{};
  std::optional<std::uint64_t> offset;
  std::optional<IoStatusBlock> before,after;
  std::uint32_t guest_return{};
};
struct IoReadReceipt {
  std::uint32_t bytes{};
  bool reported_pending{},explicit_start_of_file{};
};
// Read-only witness. The inspected SDK read returns PENDING in compatible
// guest modes after filling the I/O block. A receipt measures bytes only.
// It is not proof of selected record, save owner, score or delivery of APC.
constexpr std::optional<IoReadReceipt> CandidateStockRead(const IoReadProbe& p) {
  if(p.guest_title!=kTu1Title||p.return_pc!=kStockReadCaller||
     !p.requested||p.requested>1024*1024||!p.iosb_address||!p.buffer_address||
     std::uint64_t(p.buffer_address)+p.requested>0x1'0000'0000ull||
     std::uint64_t(p.iosb_address)+8>0x1'0000'0000ull||
     !p.before||!p.after||*p.before==*p.after||
     p.after->status!=kIoSuccess||p.after->bytes!=p.requested||
     (p.guest_return!=kIoSuccess&&p.guest_return!=kIoPending))return {};
  // An alias cannot witness I/O bytes and payload independently.
  const auto buffer_last=std::uint64_t(p.buffer_address)+p.requested;
  const auto io_last=std::uint64_t(p.iosb_address)+8;
  if(p.iosb_address<buffer_last&&p.buffer_address<io_last)return {};
  return IoReadReceipt{p.after->bytes,p.guest_return==kIoPending,p.offset&&*p.offset==0};
}
}

