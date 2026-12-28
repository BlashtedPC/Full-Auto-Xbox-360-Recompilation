#include "manual_wheel_title.h"
#include "wheel_owner_lifecycle.h"
#include "windows_accessory_lane_client.h"
#include "independent_accessory_pump.h"
#include "accessory_sample_feed.h"
#include "sequential_shifter_route.h"
#include "local_accessory_pair_file.h"
#include "local_media_root.h"
#include <rex/path_settings.h>
#include <rex/logging/log_category.h>
#include "active_stock_drive_proof.h"
#include "race_paddle_edges.h"
#include "wheel_native_race_arm.h"
#include "windows-wii-drive-owner.host.h"
#include "full_auto_wii_ui.h"
#include "wii_tilt_protected_file.h"
#include "guest_bridge.h"
#include "stock_record_app_link.h"
#include <rex/kernel/title_runtime.h>
#include <rex/ppc/context.h>
#include <rex/ppc/call.h>
#include <windows.h>

namespace {
using namespace full_auto::driving;
using full_auto::progression_qa::AppStockRecordLink;
constexpr std::uint32_t kTitle=0x534507D5;
constexpr std::uint32_t kRoundPointer=0x8274E3DC;
constexpr std::uint32_t kPrimaryPointer=0x82750320;
constexpr std::uint32_t kOnlineFlag=0x827186DC;
constexpr std::uint32_t kRaceMode=0x8271A6A4;
struct Runtime {
  std::atomic<std::uint64_t> active{};
  full_auto::wheel::WheelOwnerLifecycle lifecycle;
  WindowsWheelShiftOwner app;
  full_auto::sdl_origin::WindowsWiiMotionTicket wii_ticket;
  full_auto::sdl_origin::WiiTitleRuntime<full_auto::sdl_origin::WindowsWiiMotionTicket> wii{wii_ticket};
  std::uint32_t wii_setup_instance{};
  std::array<std::uint64_t,5> wii_restore_attempt{};
  full_auto::wheel::WindowsAccessoryLaneClient accessory;
  std::optional<full_auto::wheel::SavedAccessoryPairs> saved_accessories;
  full_auto::wheel::IndependentAccessoryPump<full_auto::wheel::WindowsAccessoryLaneClient> accessory_pump;
  bool accessory_sampling{};
  full_auto::wheel::AccessorySampleFeed accessory_feed;
  StockDriveProof proof;
  SequentialShifterRoute<> external_shifter;
  RacePaddleEdges edges; // one stream even when native workers change
  FixedHandoff<7> started; // sole writer: original, positively owned native race-start
  std::atomic<std::uint64_t> attempt{};
};
Runtime& State(){static auto* const s=new Runtime;return *s;}
struct NativeFrame {
  StockDriveContext proof;
  StockManualInputs inputs;
};
thread_local NativeFrame frame;
thread_local WheelNativeRaceArm start;
std::optional<std::uint32_t> Word(std::uint32_t addr){
  const auto* p=full_auto::GuestAddress(addr,4);if(!p)return {};
  return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|(std::uint32_t(p[2])<<8)|p[3];
}
std::optional<ExactLocalRace> Current() {
  const auto enabled=State().active.load();
  const auto* runtime=rex::kernel::GetProcessRuntime();
  if(!enabled||!runtime||!runtime->IsRunning()||full_auto::GuestTitleId()!=kTitle)return {};
  const auto app=AppStockRecordLink().Current(runtime);
  const auto t=AppStockRecordLink().View(app);
  if(!t||app->scope.epoch!=enabled)return {};
  const auto started=State().started.Read();
  if(!started)return {};
  const auto& r=*started;
  if(r[0]!=enabled||r[1]!=t->local.stock_owner||r[2]!=t->authority_revision||
     !r[3]||!r[4]||r[4]>UINT32_MAX-64||!r[5]||r[5]>UINT32_MAX-64||Word(kRaceMode)!=r[6])return {};
  const auto id=ExactLocalRace{r[0],r[1],r[2],r[3],static_cast<uint32_t>(r[4]),static_cast<uint32_t>(r[5])};
  if(!State().proof.CurrentRace(id))return {};
  return id;
}
std::optional<NativeDriveStartFrame> CaptureWheelStart(const PPCContext& ctx,std::uint32_t round) {
  const auto active=State().active.load();
  const auto* runtime=rex::kernel::GetProcessRuntime();
  if(!active||!runtime||!runtime->IsRunning()||full_auto::GuestTitleId()!=kTitle||
     !round||round>UINT32_MAX-64||ctx.r1.u32>UINT32_MAX-rex::ppc::kRedZone)return {};
  const auto app=AppStockRecordLink().Current(runtime);
  const auto t=AppStockRecordLink().View(app);
  if(!t||app->scope.epoch!=active||!t->local.stock_owner||!t->authority_revision)return {};
  const auto live_round=Word(kRoundPointer),primary=Word(kPrimaryPointer),mode=Word(kRaceMode),phase=Word(round+64);
  const auto* online=full_auto::GuestAddress(kOnlineFlag,1);
  if(!live_round||!primary||!mode||!phase||!online)return {};
  return NativeDriveStartFrame{active,t->local.stock_owner,t->authority_revision,round,*live_round,*primary,
        ctx.r1.u32+rex::ppc::kRedZone,*mode,*phase,*online==0};
}
bool StockActive(const ExactLocalRace& scope){
  const auto* net=full_auto::GuestAddress(kOnlineFlag,1);
  const auto* pause=full_auto::GuestAddress(0x82718E34,1);
  const auto* body=full_auto::GuestAddress(scope.native_primary_pack,65);
  return net&&!*net&&pause&&!*pause&&body&&(body[64]&0x80)&&
      Word(0x827186F8)==0u&&Word(0x82718E30)==0u&&Word(kRoundPointer)==scope.native_round&&
      Word(kPrimaryPointer)==scope.native_primary_pack&&Word(scope.native_round+64)==2u;
}
bool OnSameStockFrame(const PPCContext& ctx,bool automatic){
  if(!frame.inputs.override_stock||!frame.proof.original_stack||
     (automatic?ctx.r18.u32:ctx.r24.u32)!=frame.proof.drivetrain||
     ctx.r1.u32!=frame.proof.original_stack)return false;
  const auto now=GetTickCount64();
  if(now<frame.proof.now||now-frame.proof.now>PaddleButtons::kFreshMs)return false;
  const auto current=Current();
  return current&&*current==frame.proof.expected&&StockActive(*current);
}
}

namespace full_auto::driving {
bool StockWiiDeviceCanCalibrate(std::uint32_t instance) noexcept {
  auto& state=State();
  const auto owner=state.lifecycle.TryPump();
  return owner&&state.active.load()&&state.wii_ticket.DescribeSetup(instance).has_value();
}
WiiSetupStatus StockWiiSetup(WiiSetupAction action,std::uint32_t instance,bool focused) noexcept try {
  using namespace full_auto::sdl_origin;
  auto& state=State();
  const auto owner=state.lifecycle.TryPump();
  if(!owner)return {};
  if(action==WiiSetupAction::Cancel||!focused){
    state.wii.CancelSetup();state.wii_setup_instance=0;return {};
  }
  const auto title=state.active.load();
  const auto* runtime=rex::kernel::GetProcessRuntime();
  const auto* net=full_auto::GuestAddress(kOnlineFlag,1);
  if(!title||!runtime||!runtime->IsRunning()||!net||*net||!state.wii_ticket.SupportsSetup()){
    state.wii.CancelSetup();state.wii_setup_instance=0;return {};
  }
  const auto app=AppStockRecordLink().Current(runtime);
  const auto proof=AppStockRecordLink().View(app);
  if(!proof||!proof->local.stock_owner||app->scope.epoch!=title){
    state.wii.CancelSetup();state.wii_setup_instance=0;return {};
  }
  const auto profile=proof->local.stock_owner;
  const auto desc=state.wii_ticket.DescribeSetup(instance);
  bool ok=false,persisted=false;
  if(action==WiiSetupAction::Begin){
    ok=desc&&state.wii.BeginSetup(title,profile,*desc,true,true,true);
    state.wii_setup_instance=ok?instance:0;
  }else if(state.wii_setup_instance&&instance==state.wii_setup_instance&&
           state.wii.KeepSetup(title,profile,desc,true,true)){
    if(action==WiiSetupAction::Capture)ok=state.wii.CaptureSetup(GetTickCount64());
    else if(action==WiiSetupAction::Use) {
      ok=state.wii.ConfirmSetup();
      if(ok){
        state.wii_setup_instance=0;
        if(const auto& known=state.wii.Calibration())try {
          const auto id=state.wii_ticket.ReadStable(known->pad,known->connection,known->instance);
          const auto folder=full_auto::local_media::DataRoot(REX_PATHS().config_file.Get(),REX_PATHS().user_root.Get());
          ProtectedWiiTiltFile file;
          if(id&&folder&&file.Open(*folder))
            persisted=file.Save({known->profile,*id,known->geometry});
        }catch(...){/* Calibration remains available for the current session. */}
      }
    }
    else ok=true;
  }else if(state.wii_setup_instance){
    state.wii.CancelSetup();state.wii_setup_instance=0;
  }
  const auto stage=state.wii.SetupStep();
  return {true,desc.has_value(),ok,persisted,stage?1u+static_cast<unsigned>(*stage):0u};
}catch(...){return {};}

bool StockWheelShiftAvailable() noexcept {
  return State().active.load(std::memory_order_acquire)!=0;
}
bool AttachStockWheelShift(rex::hid::IInputSystem& input,const void* runtime,std::uint64_t title)noexcept{
  if(!runtime||!title)return false;
  const auto owner=State().lifecycle.Transition();
  if(State().active.load(std::memory_order_acquire)||
     !State().app.Attach(input,runtime,title,State().accessory_feed,&State().wii))return false;
  const bool accessory_sdk=State().accessory.Attach();
  const bool wii_sdk=State().wii_ticket.Attach();
  REXSYS_INFO("Full Auto Wii ticket SDK: {}",wii_sdk?"ready; no calibrated remote":"unavailable; stock input");
  State().saved_accessories.reset();
  try {
    if(const auto root=full_auto::local_media::DataRoot(REX_PATHS().config_file.Get(),REX_PATHS().user_root.Get())){
      State().saved_accessories=full_auto::wheel::LocalAccessoryPairFile(*root).Load();
      const auto& saved=State().saved_accessories;
      REXSYS_INFO("Full Auto wheel accessory settings: {}",
        !saved?"invalid; stock input":saved->pedals||saved->shifter?"loaded; awaiting pairing":"no saved devices");
    }
  }catch(...) {State().saved_accessories.reset();}
  REXSYS_INFO("Full Auto raw accessory SDK: {}",accessory_sdk?"ready; no device paired":"unavailable; stock input");
  State().active.store(title,std::memory_order_release);
  return true;
}
void DetachStockWheelShift(const void* runtime,std::uint64_t title)noexcept{
  if(!runtime||!title)return;
  const auto owner=State().lifecycle.Transition();
  if(title!=State().active.load(std::memory_order_acquire))return;
  const auto current=AppStockRecordLink().Current(runtime);
  if(!current||current->scope.epoch!=title)return;
  State().active.store(0);
  State().proof.RetireRuntime(title);
  State().edges.Withdraw();
  State().external_shifter.Unassign();
  (void)State().accessory_feed.Clear();
  State().accessory_pump.Reset(State().accessory);
  State().accessory_sampling=false;
  State().saved_accessories.reset();
  State().accessory.Detach();
  State().wii.Reset();
  State().wii_setup_instance=0;
  State().wii_restore_attempt={};
  State().wii_ticket.Detach();
  State().app.Detach(runtime,title);
}
void PumpStockWheelShift(const void* runtime,std::uint64_t title,bool focus,bool guide_or_modal,bool manual)noexcept {
  PumpStockWheelAndWii(runtime,title,focus,guide_or_modal,manual,false);
}
void PumpStockWheelAndWii(const void* runtime,std::uint64_t title,bool focus,bool guide_or_modal,
                         bool manual,bool tilt)noexcept {
  if(!runtime||!title)return;
  const auto owner=State().lifecycle.TryPump();
  if(!owner||title!=State().active.load(std::memory_order_acquire))return;
  try {
  const auto r=Current();
  const bool active=r&&StockActive(*r);
  const auto now=GetTickCount64();
  auto& state=State();
  const auto seen=state.app.ObserveWii(title,now);
  const auto context=AppStockRecordLink().Current(runtime);
  const auto facts=AppStockRecordLink().View(context);
  const std::uint64_t owner_id=facts?facts->local.stock_owner:0;
  if(tilt&&active&&focus&&!guide_or_modal&&owner_id&&seen&&!seen->stock_axis){
    const auto& configured=state.wii.Calibration();
    const std::array<std::uint64_t,5> key{title,owner_id,seen->pad,seen->connection,seen->instance};
    const bool matched=configured&&configured->title==title&&configured->profile==owner_id&&
      configured->pad==seen->pad&&configured->connection==seen->connection&&configured->instance==seen->instance;
    if(!matched&&state.wii_restore_attempt!=key){
      state.wii_restore_attempt=key;
      try{
        const auto id=state.wii_ticket.ReadStable(seen->pad,seen->connection,seen->instance);
        const auto folder=full_auto::local_media::DataRoot(REX_PATHS().config_file.Get(),REX_PATHS().user_root.Get());
        full_auto::sdl_origin::ProtectedWiiTiltFile file;
        if(id&&folder&&file.Open(*folder))if(const auto saved=file.Read(owner_id,*id))
          (void)state.wii.InstallCalibration({title,owner_id,seen->pad,seen->connection,seen->instance,*saved},true);
      }catch(...){/* Missing or foreign settings leave stock steering. */}
    }
  }
  state.wii.Tick({title,r?r->attempt:0,owner_id,active,focus,!active,guide_or_modal,tilt,
                 seen&&seen->stock_axis},seen,now);
  const bool pedals=state.saved_accessories&&state.saved_accessories->pedals.has_value();
  state.app.Tick(runtime,{title,r?r->attempt:0,r?r->profile:0,active,active,active,
                          focus,guide_or_modal,manual||pedals},now,manual,pedals);
  bool sampling=false;
  if(state.saved_accessories&&(state.saved_accessories->pedals||state.saved_accessories->shifter)){
    const auto permit=active&&focus&&!guide_or_modal&&(manual||pedals)?
        state.app.StockInput(title,r->attempt,r->profile,now,true):std::nullopt;
    if(permit&&permit->current.instance<=UINT32_MAX){
      const auto& g=permit->current;
      using namespace full_auto::wheel;
      const WheelAccessoryTicketV1 t{sizeof(WheelAccessoryTicketV1),kAccessoryAbi,g.pad,g.connection,
                                    static_cast<std::uint32_t>(g.instance),0};
      const auto samples=state.accessory_pump.Tick(state.accessory,*state.saved_accessories,
            {t,g.control_epoch,true},now,[](auto wheel){return ScanRawAccessories(wheel);});
      if(samples.unchanged_tick)return;
      sampling=samples.pedals.has_value()||samples.shifter.has_value();
      if(sampling){
        std::optional<AccessorySampleFeed::ShiftButtons> shift_buttons;
        if(state.saved_accessories->shifter)
          shift_buttons=AccessorySampleFeed::ShiftButtons{
              state.saved_accessories->shifter->up,state.saved_accessories->shifter->down};
        const auto pedal_values=samples.pedals&&state.saved_accessories->pedals?
            NormalizeOwnerPedals(*state.saved_accessories->pedals,*samples.pedals):std::nullopt;
        (void)state.accessory_feed.Publish(g,samples.pedals,samples.shifter,shift_buttons,pedal_values);
      }
    }else state.accessory_pump.Reset(state.accessory);
  }
  if(!sampling&&state.accessory_sampling)(void)state.accessory_feed.Clear();
  if(sampling!=state.accessory_sampling){
    REXSYS_INFO("Full Auto accessory observation: {}",sampling?"ready; stock controls retained":"ended");
    state.accessory_sampling=sampling;
  }
  }catch(...){(void)State().accessory_feed.Clear();}
}
}

void FullAutoScopedWheelAtStartPre(const PPCContext& ctx) noexcept try {
  const auto pre=CaptureWheelStart(ctx,ctx.r3.u32);
  start.Begin(pre.value_or(NativeDriveStartFrame{}), ctx.r4.u32);
}catch(...){start.Begin({},0);}

void FullAutoScopedWheelAtStartPost(const PPCContext& ctx) noexcept try {
  const auto post=CaptureWheelStart(ctx,ctx.r30.u32);
  auto last=State().attempt.load();
  if(last==UINT64_MAX||!State().attempt.compare_exchange_strong(last,last+1)){
    (void)start.Complete({},0);
    return;
  }
  const auto r=start.Complete(post.value_or(NativeDriveStartFrame{}),last+1);
  if(r&&post&&State().proof.Start(*r))
    (void)State().started.Store({r->runtime,r->profile,r->authority,r->attempt,
                    r->native_round,r->native_primary_pack,post->mode});
}catch(...){(void)start.Complete({},0);}

void FullAutoWheelHudObserve(PPCContext& ctx) noexcept try {
  const auto r=Current();
  // Original solo HUD local car getter call-site. Never infer a valid owner
  // from a renderer address alone, and do not use a spectator or result HUD.
  if(!r||!StockActive(*r)||ctx.lr!=0x821F8040||ctx.r27.u32!=r->native_primary_pack||!ctx.r3.u32)return;
  (void)State().proof.PublishHud(*r,ctx.r3.u32,GetTickCount64(),true);
}catch(...){}

void FullAutoWheelBeginNativeDrive(PPCContext& ctx) noexcept try {
  frame={};
  const auto r=Current();
  if(!r||!StockActive(*r)){State().edges.Withdraw();State().external_shifter.Unassign();return;}
  if(!ctx.r24.u32||ctx.r24.u32>UINT32_MAX-521||
     !ctx.r27.u32||ctx.r27.u32>UINT32_MAX-29||ctx.r1.u32>UINT32_MAX-rex::ppc::kRedZone||
     ctx.r30.u32!=0x82750F78||ctx.r28.u32!=0x82751048)return;
  const auto* slot=full_auto::GuestAddress(ctx.r27.u32+29,1);
  const auto* now=full_auto::GuestAddress(ctx.r30.u32+40,2);
  const auto* previous=full_auto::GuestAddress(ctx.r28.u32+40,2);
  const auto* gear=full_auto::GuestAddress(ctx.r24.u32+520,2);
  const auto* transmission=full_auto::GuestAddress(ctx.r24.u32+140,1);
  if(!slot||*slot||!now||!previous||!gear||!transmission)return;
  const auto at=GetTickCount64();
  const StockDriveContext scoped{*r,ctx.r24.u32,ctx.r1.u32+rex::ppc::kRedZone,at,true,true,true,false,false};
  if(!State().proof.MatchesLive(scoped))return;
  const auto sample=State().app.StockInput(r->runtime,r->attempt,r->profile,at);
  if(!sample){State().edges.Withdraw();State().external_shifter.Unassign();return;}
  const auto controls=sample->current;
  const NativeShiftContext proof{r->runtime,r->attempt,ctx.r27.u32,scoped.drivetrain,
          scoped.original_stack,0,true,true,true,true,true,controls.control_epoch};
  const StockShiftCall stock{proof,*transmission!=0,now[0]!=0,now[1]!=0,previous[0]!=0,previous[1]!=0,
                        gear[1],static_cast<std::int8_t>(gear[0])};
  auto& state=State();
  const auto paddle=state.edges.Read(stock,NativePaddleFeed::BindingFor(controls),sample->snapshot,at);
  if(paddle)frame={scoped,*paddle};
  const auto mapped=state.accessory_feed.MappedShifter(controls,at);
  if(!mapped){state.external_shifter.Unassign();return;}
  // This sample can only be published by the physical-only driver owner
  // pump. Keep stock buttons plus a claimed wheel-paddle edge ahead of it.
  const bool idle=paddle&&paddle->override_stock&&!(sample->snapshot.bits&3)&&
      !paddle->up&&!paddle->down&&!stock.stock_up_previous&&!stock.stock_down_previous;
  const auto& v=mapped->reading;
  const SequentialShifterSelection selected{{v.instance,v.epoch,controls.control_epoch,
      static_cast<std::uint8_t>(mapped->buttons.up),static_cast<std::uint8_t>(mapped->buttons.down)},
      controls.instance,true};
  const SequentialShifterSample ext{v.instance,v.epoch,v.sequence,v.captured,v.buttons,
      v.button_count,true,true,true};
  if(const auto action=state.external_shifter.Read(stock,selected,ext,at,true,true,idle);
      action&&(action->up||action->down))frame={scoped,*action};
}catch(...){frame={};State().edges.Withdraw();State().external_shifter.Unassign();}

bool FullAutoWheelUseNativeManual(const PPCContext& ctx,bool automatic) noexcept try {
  return OnSameStockFrame(ctx,automatic)&&frame.inputs.manual;
}catch(...){return false;}

bool FullAutoWheelUseNativeEdge(const PPCContext& ctx,bool up) noexcept try {
  if(!OnSameStockFrame(ctx,false)||ctx.r30.u32!=0x82750F78||ctx.r28.u32!=0x82751048)return false;
  return up?frame.inputs.up:frame.inputs.down;
}catch(...){return false;}
