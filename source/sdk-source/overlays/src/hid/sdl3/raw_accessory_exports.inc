#include "raw_accessory_sdl.h"
#include "raw_accessory_wire.h"
#include "raw_accessory_lane_owner.h"
#include <mutex>
namespace full_auto::wheel {
namespace {
struct BoundAccessory {
  RawAccessory<> device;
  const void* driver{};
  std::uint64_t wheel{},connection{},epoch{};
  std::uint32_t wheel_instance{},accessory_instance{};
};
std::array<BoundAccessory,2> slots;
std::mutex accessory_lock;
bool CurrentWheel(const void* driver,std::uint64_t pad,std::uint64_t connection,std::uint32_t instance) {
  using namespace full_auto::sdl_origin;
  OriginV1 origin{sizeof(OriginV1),kSchema};
  return rex::hid::sdl3::FullAuto_DescribeSdlOriginV1(driver,pad,&origin)&&
      origin.connection==connection&&origin.instance==instance&&
      (origin.capabilities&Wheel)&&!(origin.capabilities&HasVirtualTransport);
}
void Clear(BoundAccessory& s) {
  s.device.Close();s.driver=nullptr;s.wheel=s.connection=s.epoch=0;s.wheel_instance=s.accessory_instance=0;
}
}
extern "C" __declspec(dllexport) bool FullAuto_SelectRawAccessoryV1(
    const void* driver,const RawAccessorySelectionV1* request) noexcept try {
  if(!driver||!request||request->bytes!=sizeof(*request)||request->version!=kAccessoryAbi||
     request->channel>=slots.size()||!request->serial_bytes||request->serial_bytes>sizeof(request->serial)||
     !request->epoch||request->wheel_instance==request->accessory_instance)return false;
  const auto s=*request;
  std::lock_guard<std::mutex> lock(accessory_lock);
  auto& state=slots[s.channel];
  const auto& other=slots[s.channel^1];
  if((state.driver&&state.driver!=driver)||
     (other.driver&&(other.accessory_instance==s.accessory_instance||
      other.driver!=driver||other.wheel!=s.wheel_pad||other.wheel_instance!=s.wheel_instance||
      other.connection!=s.wheel_connection))||
     !CurrentWheel(driver,s.wheel_pad,s.wheel_connection,s.wheel_instance))return false;
  if(!state.device.Open({s.accessory_instance,s.wheel_instance,s.vendor,s.product,
       std::string_view(s.serial,s.serial_bytes)},s.epoch))return false;
  state.driver=driver;state.wheel=s.wheel_pad;state.connection=s.wheel_connection;state.epoch=s.epoch;
  state.wheel_instance=s.wheel_instance;state.accessory_instance=s.accessory_instance;
  return true;
}catch(...){return false;}
extern "C" __declspec(dllexport) bool FullAuto_SampleRawAccessoryV1(
    const void* driver,unsigned channel,std::uint64_t epoch,RawAccessoryReadingV1* out) noexcept try {
  if(!driver||channel>=slots.size()||!epoch||!out||out->bytes!=sizeof(*out)||out->version!=kAccessoryAbi)return false;
  std::lock_guard<std::mutex> lock(accessory_lock);
  auto& state=slots[channel];
  if(state.driver!=driver||state.epoch!=epoch)return false;
  if(!CurrentWheel(driver,state.wheel,state.connection,state.wheel_instance)){Clear(state);return false;}
  const auto sample=state.device.Sample(GetTickCount64(),true);
  if(!sample||sample->virtual_device||sample->id!=state.accessory_instance||sample->generation!=epoch)return false;
  *out={sizeof(*out),kAccessoryAbi,epoch,sample->sequence,sample->sample_time,sample->buttons,
        sample->id,sample->axis_count,sample->button_count,sample->axes};
  return true;
}catch(...){return false;}
extern "C" __declspec(dllexport) void FullAuto_ReleaseRawAccessoriesV1(const void* driver) noexcept try {
  if(!driver)return;
  std::lock_guard<std::mutex> lock(accessory_lock);
  for(auto& state:slots)if(state.driver==driver)Clear(state);
}catch(...){}
}

namespace full_auto::wheel {
namespace {
const void* FromTicket(const WheelAccessoryTicketV1* t) {
  if(!t||t->bytes!=sizeof(*t)||t->version!=kAccessoryAbi||t->reserved)return nullptr;
  return rex::hid::sdl3::sdl_origins.FindPhysicalWheel(t->wheel_pad,t->wheel_connection,t->wheel_instance);
}
}
extern "C" __declspec(dllexport) bool FullAuto_SelectRawAccessoryTicketV1(
    const WheelAccessoryTicketV1* ticket,const RawAccessorySelectionV1* request) noexcept try {
  const auto* driver=FromTicket(ticket);
  if(!driver||!request||request->bytes!=sizeof(*request)||request->version!=kAccessoryAbi||
      request->wheel_pad!=ticket->wheel_pad||request->wheel_connection!=ticket->wheel_connection||
      request->wheel_instance!=ticket->wheel_instance)return false;
  return FullAuto_SelectRawAccessoryV1(driver,request);
}catch(...){return false;}
extern "C" __declspec(dllexport) bool FullAuto_SampleRawAccessoryTicketV1(
    const WheelAccessoryTicketV1* ticket,unsigned channel,std::uint64_t epoch,RawAccessoryReadingV1* output) noexcept try {
  const auto* source=FromTicket(ticket);
  if(!source)return false;
  if(channel>=slots.size()||!epoch||!output||output->bytes!=sizeof(*output)||
     output->version!=kAccessoryAbi)return false;
  std::lock_guard<std::mutex> lock(accessory_lock);
  auto& state=slots[channel];
  if(state.driver!=source||state.epoch!=epoch||state.wheel!=ticket->wheel_pad||
     state.connection!=ticket->wheel_connection||state.wheel_instance!=ticket->wheel_instance)return false;
  if(!CurrentWheel(source,state.wheel,state.connection,state.wheel_instance)){Clear(state);return false;}
  const auto sample=state.device.Sample(GetTickCount64(),true);
  if(!sample||sample->virtual_device||sample->id!=state.accessory_instance||sample->generation!=epoch)return false;
  *output={sizeof(*output),kAccessoryAbi,epoch,sample->sequence,sample->sample_time,sample->buttons,
        sample->id,sample->axis_count,sample->button_count,sample->axes};
  return true;
}catch(...){return false;}
extern "C" __declspec(dllexport) void FullAuto_ReleaseRawAccessoryTicketV1(
    const WheelAccessoryTicketV1* ticket) noexcept try {
  const auto* source=FromTicket(ticket);
  if(!source)return;
  std::lock_guard<std::mutex> lock(accessory_lock);
  for (auto& state:slots) {
    if(state.driver==source&&state.wheel==ticket->wheel_pad&&state.connection==ticket->wheel_connection&&
       state.wheel_instance==ticket->wheel_instance)Clear(state);
  }
}catch(...){}
}

namespace full_auto::wheel {
// Compare against the exact outstanding reservation rather than attempting to
// rediscover a detached physical wheel. A stale connection/epoch may not
// clear a newer reservation or touch its sibling lane.
extern "C" __declspec(dllexport) bool FullAuto_ReleaseRawAccessoryLaneV1(
    const WheelAccessoryTicketV1* ticket,unsigned channel,std::uint64_t epoch) noexcept try {
  if(!ticket||channel>=slots.size())return false;
  std::lock_guard<std::mutex> lock(accessory_lock);
  auto& state=slots[channel];
  if(!state.driver||!OwnsAccessoryLane(ticket,channel,static_cast<unsigned>(slots.size()),epoch,
      state.wheel,state.connection,state.wheel_instance,state.epoch))return false;
  Clear(state);
  return true;
}catch(...){return false;}
}
