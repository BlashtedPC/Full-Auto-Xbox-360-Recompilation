#pragma once
#include <array>
#include <cstdint>

namespace full_auto::wheel {
inline constexpr std::uint32_t kAccessoryAbi=1;
struct RawAccessorySelectionV1 {
  std::uint32_t bytes,version;
  std::uint64_t wheel_pad,wheel_connection,epoch;
  std::uint32_t wheel_instance,accessory_instance;
  std::uint16_t vendor,product;
  std::uint8_t channel,serial_bytes;
  char serial[96];
};
struct WheelAccessoryTicketV1 {
  std::uint32_t bytes,version;
  std::uint64_t wheel_pad,wheel_connection;
  std::uint32_t wheel_instance,reserved;
};
struct RawAccessoryReadingV1 {
  std::uint32_t bytes,version;
  std::uint64_t epoch,sequence,captured,buttons;
  std::uint32_t instance,axes_count,button_count;
  std::array<std::int16_t,16> axes;
};
}
