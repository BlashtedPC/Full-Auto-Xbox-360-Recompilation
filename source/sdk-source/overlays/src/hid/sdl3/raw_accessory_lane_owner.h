#pragma once
#include "raw_accessory_wire.h"
namespace full_auto::wheel {
inline bool OwnsAccessoryLane(const WheelAccessoryTicketV1* t,
    unsigned channel,unsigned count,std::uint64_t requested_epoch,
    std::uint64_t pad,std::uint64_t connection,std::uint32_t instance,
    std::uint64_t live_epoch) noexcept {
  return t&&t->bytes==sizeof(*t)&&t->version==kAccessoryAbi&&!t->reserved&&
      channel<count&&requested_epoch&&requested_epoch==live_epoch&&pad&&connection&&instance&&
      t->wheel_pad==pad&&t->wheel_connection==connection&&t->wheel_instance==instance;
}
}
