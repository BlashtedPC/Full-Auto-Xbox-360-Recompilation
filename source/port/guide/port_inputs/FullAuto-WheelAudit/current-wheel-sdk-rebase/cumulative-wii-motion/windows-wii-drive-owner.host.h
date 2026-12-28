#pragma once
#include "wheel_paddle_accessory_lease.pointing-observer.h"
#include "accessory_sample_feed.h"
#include "../FullAuto-InputOwnerBridge/wire-runtime/driver-origin-v2/exact_loaded_input_modules.h"

#include "attested_wii_seat.host.h"

#include "wii_title_runtime.host.h"
#include "windows_wii_motion_ticket.host.h"

namespace full_auto::driving {
class WindowsWheelShiftOwner {
  using Read=full_auto::input_owner::wire::NativeReadV2;
  using Edits=full_auto::input_owner::wire::NativeEditsV1;
  using Wii=full_auto::sdl_origin::WiiTitleRuntime<full_auto::sdl_origin::WindowsWiiMotionTicket>;
  using Describe=full_auto::sdl_origin::DescribeOriginV1;
  using Published=std::array<std::uint64_t,13>;
  static constexpr std::uint64_t kManual=1,kPedals=2;
 public:
  // App lifecycle only, one live title. No SDK module loaded by this class.
  bool Attach(rex::hid::IInputSystem& input,const void* runtime,std::uint64_t title_epoch,
      full_auto::wheel::AccessorySampleFeed& feed,const Wii* motion) noexcept {
    using namespace full_auto::input_owner::wire;
    if(!runtime||!title_epoch||runtime_||title_epoch<=retired_)return false;
    const TitleProviderV2 view{sizeof(TitleProviderV2),kVersion2,Pedals|WheelX,0,this,&Step};
    if(!modules_.Bind(input,view))return false;
    runtime_=runtime;
    pedal_feed_.store(&feed);
    wii_.store(motion);
    live_.store(title_epoch);
    origin_.store(modules_.Describe());
    return true;
  }

  void Detach(const void* runtime,std::uint64_t title_epoch)noexcept {
    if(!runtime||runtime!=runtime_||title_epoch!=live_.load())return;
    origin_.store(nullptr);
    live_.store(0);
    pedal_feed_.store(nullptr);
    wii_.store(nullptr);
    lease_.Invalidate();
    (void)published_.Store({});
    modules_.Reset(); // waits for the elected callback before releasing DLL references
    runtime_=nullptr;
    retired_=title_epoch;
  }

  void Tick(const void* current,AttestedRacePermit permit,std::uint64_t now,
      bool manual,bool pedals)noexcept {
    if(!current||current!=runtime_||permit.title!=live_.load()||!permit.title)return;
    const auto allowed=lease_.Publish(permit,rex::hid::kPadRightShoulder,
                                     rex::hid::kPadLeftShoulder,now);
    (void)published_.Store(allowed?Encode(*allowed,(manual?kManual:0)|(pedals?kPedals:0)):Published{});
  }

  std::optional<full_auto::sdl_origin::WiiOwnerObservation> ObserveWii(
      std::uint64_t title,std::uint64_t now) const noexcept {
    const auto row=wii_seat_.Read();
    if(!title||live_.load()!=title||!row||(*row)[0]!=title||!(*row)[5]||
       (*row)[5]>now||now-(*row)[5]>60||wii_seat_.Read()!=row||live_.load()!=title)return {};
    return full_auto::sdl_origin::WiiOwnerObservation{(*row)[1],(*row)[2],(*row)[3],(*row)[4],
      (*row)[5],static_cast<std::uint32_t>((*row)[6]),static_cast<std::uint32_t>((*row)[7]),bool((*row)[8])};
  }

  struct Binding {
    NativePaddleGrant current;
    PaddleSnapshot snapshot;
  };

  // Engine lane uses original validated stock context, not UI labels. This
  // method doesn't override stock mode/gear and refuses expired SDL polls.
  std::optional<Binding> StockInput(std::uint64_t title,std::uint64_t race,
                                    std::uint64_t profile,std::uint64_t now,
                                    bool accessory_poll=false)const noexcept {
    if(!title||!race||!profile||live_.load()!=title)return {};
    const auto row=published_.Read();
    if(!row||(*row)[1]!=title||(*row)[2]!=race||(*row)[3]!=profile||
       !((*row)[12]&(accessory_poll?(kManual|kPedals):kManual)))return {};
    const auto exact=Decode(*row);
    const auto sample=lease_.Sample(exact,now);
    if(!sample||published_.Read()!=row||live_.load()!=title)return {};
    return Binding{exact,*sample};
  }
 private:
  static Published Encode(NativePaddleGrant g,std::uint64_t scope)noexcept {
    return {g.control_epoch,g.title_epoch,g.race_epoch,g.profile,g.pad,g.topology,g.revision,
            g.station,g.instance,g.connection,g.up,g.down,scope};
  }
  static NativePaddleGrant Decode(const Published& v)noexcept {
    return {v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9],
            static_cast<std::uint16_t>(v[10]),static_cast<std::uint16_t>(v[11])};
  }
  static bool Step(void* owner,const Read* read,Edits* out)noexcept {
    using namespace full_auto::input_owner::wire;
    if(!owner||!read||!out)return false;
    auto& app=*static_cast<WindowsWheelShiftOwner*>(owner);
    const auto title=app.live_.load();
    if(!title)return false;
    const auto now=GetTickCount64();
    AttestedPaddleOrigin observed{};
    full_auto::sdl_origin::OriginV1 actual{};
    (void)app.lease_.OnPremerge(*read,app.origin_.load(),now,&observed,&actual);
    if(read->snapshot.user==0){
      const auto w=full_auto::sdl_origin::ObserveWiiOwner(*read,actual,now);
      if(w)(void)app.wii_seat_.Store({title,w->topology,w->source_revision,w->pad,w->connection,w->at,w->source,w->instance,w->stock_axis});
      else (void)app.wii_seat_.Store({});
    }
    const auto* motion=app.wii_.load();
    if(motion) {
      const auto wii=motion->Premerge(*read,actual,title,now);
      if(wii&&app.live_.load()==title&&app.wii_.load()==motion){*out=*wii;return true;}
    }
    const auto fail=[&]() noexcept {app.pedal_gate_.Disarm();return false;};
    const auto row=app.published_.Read();
    const auto* source=app.pedal_feed_.load();
    if(!source||!row||(*row)[1]!=title||!((*row)[12]&kPedals))return fail();
    const auto g=Decode(*row);
    const auto& n=read->snapshot;
    if(!g.Ready()||g.instance!=observed.instance||g.connection!=observed.connection||
       g.pad!=n.pad||g.topology!=n.topology||g.revision!=n.source_revision||g.station!=n.source)return fail();
    const auto input=source->CalibratedPedals(g,now);
    const auto values=app.pedal_gate_.Apply(g.control_epoch,input,now);
    if(app.live_.load()!=title||app.published_.Read()!=row)return fail();
    if(!values)return false;
    *out={};
    out->bytes=sizeof(*out);
    out->axes=Pedals;
    out->brake=values->brake;
    out->accelerator=values->throttle;
    return true;
  }
  full_auto::input_owner::wire::ExactLoadedInputModules modules_;
  WheelPaddleLease lease_;
  FixedHandoff<13> published_;
  FixedHandoff<9> wii_seat_; // scalar observation only; does not grant motion
  std::atomic<const full_auto::wheel::AccessorySampleFeed*> pedal_feed_{};
  full_auto::wheel::FreshPedalGate pedal_gate_; // sole writer: serialized premerge callback
  std::atomic<std::uint64_t> live_{};
  std::atomic<Describe> origin_{};
  std::atomic<const Wii*> wii_{};
  const void* runtime_{};   // app lane only
  std::uint64_t retired_{}; // app lane only
};
}
