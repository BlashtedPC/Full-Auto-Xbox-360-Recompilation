#include "manual_wheel_title.h"
#include "stock_active_tick_admission.h"
#include "down_back_obs_start_scope.h"
#include "rampage_obs_start_scope.h"
#include "obs_dual_native_fence.h"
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
  // OBS and wheel proofs have distinct producer mailboxes. Only the native
  // phase-two update callbacks may write this OBS proof.
  std::atomic<std::uint64_t> obs_demand{}; // odd: active request, even: retired
  std::atomic<std::uint64_t> obs_attempt_floor{};
  std::atomic_flag obs_tick_writer{};
  std::atomic<std::uint64_t> obs_native_fence{1};
  FixedHandoff<7> obs_tick; // main tick only
  FixedHandoff<7> obs_promotion; // main tick only; scope, not freshness
  std::atomic_flag obs_paint_writer{};
  FixedHandoff<7> obs_paint; // independent exact phase-two paint only
  full_auto::streamer_obs::StockActiveTickAdmission obs_admission;
  std::uint64_t obs_writer_demand{},obs_writer_fence{}; // guarded by obs_tick_writer
  FixedHandoff<7> obs_down_back_start; // OBS-only mode2; never visible to wheel proof
  FixedHandoff<7> obs_rampage_start; // OBS-only mode5; never visible to wheel proof
  FixedHandoff<7> started; // sole writer: original, positively owned native race-start
  std::atomic<std::uint64_t> attempt{};
};
Runtime& State(){static auto* const s=new Runtime;return *s;}
void RetireObsNativeFence(Runtime& lane) noexcept {
  auto old=lane.obs_native_fence.load(std::memory_order_acquire);
  while(old!=UINT64_MAX&&!lane.obs_native_fence.compare_exchange_weak(old,old+1)){}
}
struct ReleaseObsWriter {
  std::atomic_flag& flag;
  ~ReleaseObsWriter(){flag.clear(std::memory_order_release);}
};
struct NativeFrame {
  StockDriveContext proof;
  StockManualInputs inputs;
};
thread_local NativeFrame frame;
thread_local WheelNativeRaceArm start;
thread_local full_auto::streamer_obs::DownBackObsArm<NativeDriveStartFrame> down_back_obs_start;
thread_local full_auto::streamer_obs::RampageObsStartArm<NativeDriveStartFrame> rampage_obs_start;
std::optional<std::array<std::uint64_t,7>> LatestObsStart(Runtime& s) noexcept {
  const auto wheel=s.started.Read(), own=s.obs_down_back_start.Read();
  const auto established=(own&&(!wheel||(*own)[3]>(*wheel)[3]))?own:wheel;
  const auto rampage=s.obs_rampage_start.Read();
  if(rampage&&(!established||(*rampage)[3]>(*established)[3]))return rampage;
  return established;
}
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
std::optional<ExactLocalRace> CurrentObsStart(Runtime& native) {
  const auto newest=LatestObsStart(native);
  if(!newest)return {};
  if((*newest)[6]!=2&&(*newest)[6]!=5)return Current();
  const auto active=native.active.load(std::memory_order_acquire);
  const auto* runtime=rex::kernel::GetProcessRuntime();
  if(!active||!runtime||!runtime->IsRunning()||full_auto::GuestTitleId()!=kTitle)return {};
  const auto live=AppStockRecordLink().Current(runtime);
  const auto current=AppStockRecordLink().View(live);
  const auto& x=*newest;
  if(!live||!current||live->scope.epoch!=active||x[0]!=active||!x[1]||x[1]!=current->local.stock_owner||
     !x[2]||x[2]!=current->authority_revision||!x[3]||!x[4]||x[4]>UINT32_MAX-64||
     !x[5]||x[5]>UINT32_MAX-64||Word(kRaceMode)!=x[6]||LatestObsStart(native)!=newest)return {};
  return ExactLocalRace{x[0],x[1],x[2],x[3],static_cast<std::uint32_t>(x[4]),static_cast<std::uint32_t>(x[5])};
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

namespace full_auto::streamer_obs {
void RequestStockTickObsProof(bool enable) noexcept try {
  auto& lane=State().obs_demand;
  auto token=lane.load(std::memory_order_acquire);
  while(static_cast<bool>(token&1)!=enable){
    if(token>=UINT64_MAX-1)return; // saturates disabled rather than reusing a lease
    if(lane.compare_exchange_weak(token,token+1))return;
  }
}catch(...){}
std::uint64_t ReadVerifiedPostCountdownObsAttempt(const void* runtime) noexcept try {
  auto& native=State();
  const auto epoch=native.active.load(std::memory_order_acquire);
  const auto demand=native.obs_demand.load(std::memory_order_acquire);
  if(!epoch||!runtime||!(demand&1))return 0;
  auto& app=AppStockRecordLink();
  const auto live=app.Current(runtime);
  const auto authority=app.View(live);
  const auto started=LatestObsStart(native);
  const auto fence=native.obs_native_fence.load(std::memory_order_acquire);
  const auto promotion=native.obs_promotion.Read();
  if(!authority||!live||live->scope.epoch!=epoch||!authority->local.stock_owner||
     !started||!promotion||(*started)[0]!=epoch||(*started)[1]!=authority->local.stock_owner||
     (*started)[2]!=authority->authority_revision)return 0;
  const auto attempt=(*started)[3], mode=(*started)[6];
  if(!MatchesDualNativeScope(*promotion,epoch,authority->authority_revision,attempt,mode,demand,fence)||
     attempt<=native.obs_attempt_floor.load(std::memory_order_acquire))return 0;
  const auto tick=native.obs_tick.Read(), paint=native.obs_paint.Read();
  const auto now=GetTickCount64();
  const auto fresh=[&](const auto& sample){return sample&&
       FreshDualNativeProof(*sample,epoch,authority->authority_revision,attempt,mode,demand,fence,now);};
  if(!(fresh(tick)||fresh(paint))||native.active.load(std::memory_order_acquire)!=epoch||
     LatestObsStart(native)!=started||app.Current(runtime)!=live)return 0;
  const auto current=app.View(live);
  return current&&current->authority_revision==authority->authority_revision&&
      current->local.stock_owner==authority->local.stock_owner&&
      attempt>native.obs_attempt_floor.load(std::memory_order_acquire)&&
      native.obs_native_fence.load(std::memory_order_acquire)==fence&&
      native.obs_demand.load(std::memory_order_acquire)==demand?attempt:0;
}catch(...){return 0;}
// Discord uses both the verified offline post-countdown lease and the original
// solo HUD getter witness. Unverified/non-solo modes stay generic.
bool VerifiedDiscordSoloRace(const void* runtime) noexcept try {
  const auto attempt=ReadVerifiedPostCountdownObsAttempt(runtime);
  const auto current=Current();
  return attempt&&current&&current->attempt==attempt&&StockActive(*current)&&
    State().proof.HasFreshSoloHud(*current,GetTickCount64());
}catch(...){return false;}
}

void FullAutoObsStockActiveTick(const PPCContext& ctx) noexcept try {
  auto& native=State();
  const auto demand=native.obs_demand.load(std::memory_order_acquire);
  if(!(demand&1)||native.obs_tick_writer.test_and_set(std::memory_order_acquire))return;
  const ReleaseObsWriter restart{native.obs_tick_writer};
  try {
  const auto fence=native.obs_native_fence.load(std::memory_order_acquire);
  if(fence==UINT64_MAX)return;
  if(native.obs_writer_demand!=demand||native.obs_writer_fence!=fence){
    native.obs_writer_demand=demand;
    native.obs_writer_fence=fence;
    native.obs_admission.Invalidate();
  }
  const auto current=CurrentObsStart(native);
  const auto started=LatestObsStart(native);
  const auto deny=[&] {RetireObsNativeFence(native);native.obs_admission.Invalidate();(void)native.obs_tick.Store({});};
  if(!current||!started||(*started)[3]!=current->attempt||
      !full_auto::streamer_obs::SupportedClocklessOfflineMode((*started)[6])||
      current->attempt<=native.obs_attempt_floor.load(std::memory_order_acquire)||
      current->native_round!=ctx.r30.u32||ctx.r3.u32!=ctx.r30.u32||!StockActive(*current)){
    deny();return;
  }
  const auto decision=native.obs_admission.Decide(
      {current->runtime,current->authority,current->attempt,GetTickCount64(),(*started)[6]},
      ctx.f31.f64,true);
  if(native.obs_demand.load(std::memory_order_acquire)!=demand||
      native.obs_native_fence.load(std::memory_order_acquire)!=fence||LatestObsStart(native)!=started){
    deny();return;
  }
  using full_auto::streamer_obs::StockTickDisposition;
  if(decision.disposition==StockTickDisposition::kRetainPriorWithoutRenewal)return;
  if(!decision.fresh||decision.disposition!=StockTickDisposition::kPublish){
    (void)native.obs_tick.Store({});return;
  }
  const auto& sample=*decision.fresh;
  using namespace full_auto::streamer_obs;
  const DualNativeProofLease proof{sample.runtime_epoch,sample.authority_revision,sample.attempt,
                                   sample.at_ms,sample.mode,demand,fence};
  const auto established=native.obs_promotion.Read();
  if(!established||!MatchesDualNativeScope(*established,current->runtime,current->authority,
      current->attempt,sample.mode,demand,fence)){
    // Scope only: timestamp erased so this record can never be mistaken for evidence.
    auto promotion=proof;promotion[3]=0;
    if(!native.obs_promotion.Store(promotion)){deny();return;}
  }
  (void)native.obs_tick.Store(proof);
  }catch(...){RetireObsNativeFence(native);native.obs_admission.Invalidate();(void)native.obs_tick.Store({});}
}catch(...){}

void FullAutoObsPhaseTwoPaint(const PPCContext& ctx) noexcept try {
  using namespace full_auto::streamer_obs;
  auto& native=State();
  const auto demand=native.obs_demand.load(std::memory_order_acquire);
  if(!(demand&1)||native.obs_paint_writer.test_and_set(std::memory_order_acquire))return;
  const ReleaseObsWriter writer{native.obs_paint_writer};
  const auto fence=native.obs_native_fence.load(std::memory_order_acquire);
  const auto started=LatestObsStart(native);
  const auto promotion=native.obs_promotion.Read();
  const auto current=CurrentObsStart(native);
  // Only the exact stock paint path's original matching round may act.
  // Unrelated paint callers cannot clear or renew a valid round.
  if(!started||!promotion||!current||current->native_round!=ctx.r28.u32||ctx.r3.u32!=ctx.r28.u32||
      current->attempt<=native.obs_attempt_floor.load(std::memory_order_acquire)||
      !MatchesDualNativeScope(*promotion,current->runtime,current->authority,current->attempt,
                              (*started)[6],demand,fence))return;
  if(!StockActive(*current)){
    RetireObsNativeFence(native);(void)native.obs_paint.Store({});return;
  }
  const auto now=GetTickCount64();
  if(!now||native.obs_native_fence.load(std::memory_order_acquire)!=fence||
      native.obs_demand.load(std::memory_order_acquire)!=demand||LatestObsStart(native)!=started||
      current->attempt<=native.obs_attempt_floor.load(std::memory_order_acquire))return;
  const auto old=native.obs_paint.Read();
  if(old&&MatchesDualNativeScope(*old,current->runtime,current->authority,current->attempt,
                                 (*started)[6],demand,fence)&&now<=(*old)[3])return;
  (void)native.obs_paint.Store({current->runtime,current->authority,current->attempt,now,
                               (*started)[6],demand,fence});
}catch(...){}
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
  down_back_obs_start.Begin(pre.value_or(NativeDriveStartFrame{}),ctx.r4.u32);
  rampage_obs_start.Begin(pre.value_or(NativeDriveStartFrame{}),ctx.r4.u32);
  if(pre&&(pre->ReadyFor(1)||full_auto::streamer_obs::ExactDownBackStartFrame(*pre,1)||
           full_auto::streamer_obs::ExactRampageStartFrame(*pre,1))&&ctx.r4.u32==2) {
    auto& native=State();
    const auto retired=native.attempt.load(std::memory_order_acquire);
    auto old=native.obs_attempt_floor.load(std::memory_order_relaxed);
    while(old<retired&&!native.obs_attempt_floor.compare_exchange_weak(old,retired)){}
  }
  start.Begin(pre.value_or(NativeDriveStartFrame{}), ctx.r4.u32);
}catch(...){rampage_obs_start.Begin({},0);down_back_obs_start.Begin({},0);start.Begin({},0);}

void FullAutoScopedWheelAtStartPost(const PPCContext& ctx) noexcept try {
  const auto post=CaptureWheelStart(ctx,ctx.r30.u32);
  auto last=State().attempt.load();
  if(last==UINT64_MAX||!State().attempt.compare_exchange_strong(last,last+1)){
    (void)start.Complete({},0);
    (void)rampage_obs_start.Complete({});
    (void)down_back_obs_start.Complete({});
    return;
  }
  if(auto candidate=down_back_obs_start.Complete(post.value_or(NativeDriveStartFrame{}))){
    const auto& a=*candidate;
    (void)State().obs_down_back_start.Store({a.runtime,a.profile,a.authority,last+1,a.round,a.primary,a.mode});
  }
  if(auto candidate=rampage_obs_start.Complete(post.value_or(NativeDriveStartFrame{}))){
    const auto& a=*candidate;
    (void)State().obs_rampage_start.Store({a.runtime,a.profile,a.authority,last+1,a.round,a.primary,a.mode});
  }
  const auto r=start.Complete(post.value_or(NativeDriveStartFrame{}),last+1);
  if(r&&post&&State().proof.Start(*r))
    (void)State().started.Store({r->runtime,r->profile,r->authority,r->attempt,
                    r->native_round,r->native_primary_pack,post->mode});
}catch(...){(void)rampage_obs_start.Complete({});(void)down_back_obs_start.Complete({});(void)start.Complete({},0);}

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
