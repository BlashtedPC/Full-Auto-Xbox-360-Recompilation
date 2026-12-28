#pragma once
#include "sdl/raw_accessory_wire.h"
#include "accessory_pedal_gate.h"
#include "../../FullAuto-ShiftDispatch-QA/native_paddle_feed.h"
#include <bit>

namespace full_auto::wheel {
class AccessorySampleFeed {
  using Grant=full_auto::driving::NativePaddleGrant;
  using Read=RawAccessoryReadingV1;
  using Packet=std::array<std::uint64_t,32>;
 public:
  struct ShiftButtons {
    unsigned up{},down{};
    bool Valid(unsigned count) const noexcept {return count<=64&&up<count&&down<count&&up!=down;}
  };
  struct MappedShift { Read reading; ShiftButtons buttons; };
  bool Publish(const Grant& g,const std::optional<Read>& pedals,const std::optional<Read>& shift,
      std::optional<ShiftButtons> map={},
      std::optional<full_auto::pedals::IndependentPedalAxes> values={}) noexcept {
    if(!g.Ready()||(!pedals&&!shift))return Clear();
    if(pedals&&shift&&pedals->instance==shift->instance)return Clear();
    Packet v{g.title_epoch,g.race_epoch,g.profile,g.control_epoch,g.pad,g.topology,g.revision,g.station,g.instance,g.connection};
    if(pedals){
      Pack(v,10,*pedals,g);
      if(v[14]&&values)
        v[16]|=(std::uint64_t{1}<<24)|(std::uint64_t(values->brake)<<8)|(std::uint64_t(values->throttle)<<16);
    }
    if(shift){
      Pack(v,21,*shift,g);
      if(v[25]&&map&&map->Valid(shift->button_count))
        v[27]|=(std::uint64_t{1}<<24)|(std::uint64_t(map->up)<<8)|(std::uint64_t(map->down)<<16);
    }
    return handoff_.Store(v);
  }
  bool Clear() noexcept {return handoff_.Store({});}
  std::optional<Read> Sample(const Grant& g,unsigned lane,std::uint64_t now) const noexcept {
    return ReadLane(g,lane,now,nullptr,nullptr);
  }
  std::optional<MappedShift> MappedShifter(const Grant& g,std::uint64_t now) const noexcept {
    std::optional<ShiftButtons> buttons;
    const auto reading=ReadLane(g,1,now,&buttons,nullptr);
    if(!reading||!buttons)return {};
    return MappedShift{*reading,*buttons};
  }
  std::optional<ScopedPedalValue> CalibratedPedals(const Grant& g,std::uint64_t now) const noexcept {
    std::optional<full_auto::pedals::IndependentPedalAxes> values;
    const auto r=ReadLane(g,0,now,nullptr,&values);
    if(!r||!values)return {};
    return ScopedPedalValue{r->epoch,r->sequence,r->captured,r->instance,*values};
  }
 private:
  std::optional<Read> ReadLane(const Grant& g,unsigned lane,std::uint64_t now,
      std::optional<ShiftButtons>* map,
      std::optional<full_auto::pedals::IndependentPedalAxes>* values) const noexcept {
    if(lane>1||!g.Ready())return {};
    const auto row=handoff_.Read();
    if(!row||(*row)[0]!=g.title_epoch||(*row)[1]!=g.race_epoch||(*row)[2]!=g.profile||
      (*row)[3]!=g.control_epoch||(*row)[4]!=g.pad||(*row)[5]!=g.topology||
      (*row)[6]!=g.revision||(*row)[7]!=g.station||(*row)[8]!=g.instance||(*row)[9]!=g.connection)return {};
    const auto& v=*row;const auto i=lane?21u:10u;
    if(!v[i]||!v[i+1]||!v[i+2]||now<v[i+2]||now-v[i+2]>70||!v[i+4])return {};
    Read out{sizeof(Read),kAccessoryAbi,v[i],v[i+1],v[i+2],v[i+3],
      static_cast<std::uint32_t>(v[i+4]),static_cast<std::uint32_t>(v[i+5]),static_cast<std::uint32_t>(v[i+6]&0xff),{}};
    if(map&&(v[i+6]&(std::uint64_t{1}<<24))){
      ShiftButtons candidate{static_cast<unsigned>((v[i+6]>>8)&0xff),
                             static_cast<unsigned>((v[i+6]>>16)&0xff)};
      if(candidate.Valid(out.button_count))*map=candidate;
    }
    if(values&&(v[i+6]&(std::uint64_t{1}<<24)))
      *values=full_auto::pedals::IndependentPedalAxes{
        static_cast<std::uint8_t>(v[i+6]>>8),static_cast<std::uint8_t>(v[i+6]>>16)};
    for(unsigned a=0;a<16;++a)
      out.axes[a]=std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(v[i+7+a/4]>>(16*(a%4))));
    return out;
  }
  static void Pack(Packet& v,unsigned i,const Read& r,const Grant& g) noexcept {
    if(r.bytes!=sizeof(r)||r.version!=kAccessoryAbi||!r.epoch||!r.sequence||!r.captured||
      !r.instance||r.instance==g.instance||r.axes_count>16||r.button_count>64)return;
    v[i]=r.epoch;v[i+1]=r.sequence;v[i+2]=r.captured;v[i+3]=r.buttons;
    v[i+4]=r.instance;v[i+5]=r.axes_count;v[i+6]=r.button_count;
    for(unsigned a=0;a<r.axes_count;++a)
      v[i+7+a/4]|=std::uint64_t(std::bit_cast<std::uint16_t>(r.axes[a]))<<(16*(a%4));
  }
  full_auto::driving::FixedHandoff<32> handoff_;
};
}
