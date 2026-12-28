#include "full_auto_soundtrack.h"

#include "app_music_scope.h"
#include "guest_bridge.h"
#include "music_guide_registration.h"
#include "music_availability_fence.h"
#include "native_lease_port.h"
#include "scoped_installed_music.h"
#include "stock_music_retirement_fence.h"
#include "tu1_music_archive_attestation.h"

#include <rex/app/app.h>
#include <rex/kernel/title_runtime.h>
#include <rex/path_settings.h>

#include <windows.h>
#include <bcrypt.h>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <mutex>
#include <utility>

namespace full_auto::soundtrack {
namespace {
namespace bank=full_auto::custom_music::tu1;
namespace music=full_auto::music_guide;
using Proof=music::NativeLeasePort::NativeTicket;
struct EngineProof {
  std::uint64_t epoch{};
  std::uint32_t engine{},settings{},relative_gains{};
};
std::atomic<std::uint64_t> bank_epoch{},app_epoch{},guide_epoch{};
std::mutex proof_mutex;
EngineProof verified;
music::WorkerScope worker;
music::NativeLeasePort mixer;
std::optional<PinnedMixerWorker> working_thread; // guarded by proof_mutex
std::uint64_t working_title{};
struct RetiringBank {
  PinnedMixerWorker worker;
  const rex::app::App* app{};
  std::uintptr_t runtime{};
  std::uint64_t old_title{},request{};
  bool observed_unload{};
};
// Audio settings callbacks are from the app's serialized pump; the guest
// callbacks own the thread-local ticket and never take the app/host lock.
bool Quiet(const music::MixEvidence& evidence) {return mixer.RequestQuiet(evidence,GetTickCount64());}
void Restore(const music::MixEvidence& evidence) {mixer.RequestRestore(evidence,GetTickCount64());}
music::ScopedInstalledMusic& Service() {
  static music::ScopedInstalledMusic s{music::StockPort{Quiet,Restore}};
  return s;
}
music::GuideSession GuideViewer() {
  // Music belongs to the local mounted installation, not a service identity.
  const auto e=guide_epoch.load(std::memory_order_acquire);
  return e?music::GuideSession{e,e}:music::GuideSession{};
}
const music::GuidePort& GuidePort() {
  static const music::GuidePort p{&Service().Settings(),GuideViewer};
  return p;
}
std::mutex app_mutex;
music::AppMusicScope scope;
std::optional<music::TitleMountTicket> mount;
std::optional<music::GuideBinding> guide;
const rex::app::App* owner{};
std::uint64_t registration_epoch{};
MusicAvailabilityFence menu_availability;
std::optional<RetiringBank> retiring;
std::uint64_t restart_watermark{},bracket{};
thread_local std::uint64_t pending_generation{},pending_ticket{};
thread_local std::uint32_t pending_engine{};
thread_local bank::SettingsAttestation pending_bank;
thread_local std::optional<Proof> permit;
thread_local std::optional<float> readback;

std::optional<std::uint32_t> Word(std::uint32_t address) {
  if(address>UINT32_MAX-3)return {};
  const auto* p=full_auto::GuestAddress(address,4);
  if(!p)return {};
  return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|(std::uint32_t(p[2])<<8)|p[3];
}
bool Bytes(std::uint32_t address,std::span<std::uint8_t> out) {
  if(out.size()!=bank::kSettingsBankSize||address>UINT32_MAX-(out.size()-1))return false;
  const auto* p=full_auto::GuestAddress(address,static_cast<std::uint32_t>(out.size()));
  if(!p)return false;
  std::memcpy(out.data(),p,out.size());return true;
}
std::optional<bank::Digest> Hash(std::span<const std::uint8_t> bytes) {
  BCRYPT_ALG_HANDLE alg{};
  if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)!=0)return {};
  bank::Digest digest{};
  const auto status=BCryptHash(alg,nullptr,0,const_cast<std::uint8_t*>(bytes.data()),
      static_cast<ULONG>(bytes.size()),digest.data(),static_cast<ULONG>(digest.size()));
  BCryptCloseAlgorithmProvider(alg,0);
  return status==0?std::optional(digest):std::nullopt;
}
std::uint64_t Bump(std::atomic<std::uint64_t>& generation) {
  auto e=generation.load(std::memory_order_relaxed);
  for(;;) {
    if(e==std::numeric_limits<std::uint64_t>::max())return 0;
    if(generation.compare_exchange_weak(e,e+1))return e+1;
  }
}
std::uint64_t InvalidateNative() {
  const std::lock_guard lock(proof_mutex);
  const auto next=Bump(bank_epoch);
  verified={};worker={};
  // Clearing a native binding only forbids further substitutions. It does
  // not certify that the old stock mixer was restored or destroyed.
  mixer.BindNative({});
  return next;
}
bool ExactTitle() {
  return app_epoch.load(std::memory_order_acquire)!=0&&full_auto::GuestTitleId()==bank::kTitle;
}
bool ExactChild(std::uint32_t caller,std::uint32_t category) {
  return (caller==0x82188444&&category==3)||(caller==0x82188114&&category==8);
}
bool ExactEngine(std::uint32_t engine) {
  return engine&&engine<=UINT32_MAX-171&&Word(bank::kEngineSlot)==engine&&
    Word(engine)==bank::kEngineVtable&&Word(bank::kEngineVtable+48)==bank::kSetCategoryVolume;
}
void WithdrawGuide() {
  guide_epoch.store(0,std::memory_order_release);
  if(guide)(void)music::guide_registry.Withdraw(*guide);
  guide.reset();menu_availability.Withdraw(registration_epoch);registration_epoch=0;
}
}

void Attach(const rex::app::App& app,rex::kernel::TitleRuntime& title) {
  Detach();
  if(title.GetTitleID()!=bank::kTitle)return;
  const std::lock_guard lock(app_mutex);
  // These tokens are opaque local installation lifetimes, not XUIDs.
  static std::uint64_t previous=0;
  if(previous==UINT64_MAX)return;
  const auto next=previous+1;
  mount=scope.Loaded(title.GetTitleID(),reinterpret_cast<std::uintptr_t>(&title),
     next,REX_PATHS().config_file.Get(),REX_PATHS().user_root.Get());
  if(!mount)return;
  // AppMusicScope has exactly one successful Loaded per published lifetime.
  previous=next;
  if(mount->generation!=next){(void)scope.Withdraw(*mount);mount.reset();return;}
  owner=&app;
  if(retiring&&bracket&&retiring->request==bracket&&retiring->app==&app&&
     retiring->runtime==mount->runtime&&retiring->old_title<next&&title.IsLoaded()){
    // OnTitleLaunch within the original explicit restart bracket is only
    // reached after the pinned SDK did UnloadTitle() then loaded a new image.
    // This does not prove a timed-out worker exited; its pinned handle decides.
    retiring->observed_unload=true;
  }
  (void)InvalidateNative(); // no previous bank survives a new title lifetime
  app_epoch.store(next,std::memory_order_release);
}
void Detach() {
  const auto old_scope=app_epoch.exchange(0,std::memory_order_acq_rel);
  const std::lock_guard lock(app_mutex);
  WithdrawGuide();
  if(mount) {
    const auto old=mount->generation;
    if(old_scope==old) {
      const std::lock_guard native(proof_mutex);
      if(working_thread&&working_title==old) {
         if(!retiring)retiring.emplace(RetiringBank{std::move(*working_thread),owner,mount->runtime,old});
         working_thread.reset();working_title=0;
      }
    }
    if(scope.Withdraw(*mount))Service().CompleteTitle(old,GetTickCount64());
  }
  mount.reset();owner=nullptr;
}
std::uint64_t BeginOwnedSdkRestart(const rex::app::App& app,rex::kernel::TitleRuntime& title) {
  const std::lock_guard lock(app_mutex);
  if(bracket||!retiring||retiring->observed_unload||retiring->app!=&app||
     retiring->runtime!=reinterpret_cast<std::uintptr_t>(&title)||
     restart_watermark==UINT64_MAX)return 0;
  const auto req=++restart_watermark;
  if(!retiring->worker.ExpectUnload(retiring->old_title,req))return 0;
  retiring->request=req;bracket=req;
  return req;
}
void EndOwnedSdkRestart(std::uint64_t request) {
  const std::lock_guard lock(app_mutex);
  if(!request||bracket!=request)return;
  bracket=0;
  if(retiring&&retiring->request==request&&!retiring->observed_unload)retiring.reset();
}
void Pump() {
  const std::lock_guard lock(app_mutex);
  if(!owner&&!guide&&!mount)return;
  music::MediaMountSnapshot selected;
  const auto e=app_epoch.load(std::memory_order_acquire);
  if(owner&&mount&&e==mount->generation&&owner->GetPhase()==rex::app::AppPhase::kTitleRunning) {
    (void)scope.Running(*mount,mount->runtime,bank::kTitle);
    selected=scope.Snapshot();
    if(selected.app_config!=REX_PATHS().config_file.Get()||selected.user_mount!=REX_PATHS().user_root.Get())
      selected={};
  }
  auto& service=Service();
  const auto now=GetTickCount64();
  const auto exact=mixer.Evidence(now);
  if(retiring&&retiring->observed_unload&&exact.Recent(now)) {
    const auto proof=retiring->worker.Take({retiring->old_title,retiring->request,
        exact.runtime_epoch,true,true});
    if(proof){(void)service.ConfirmNativeRetired(*proof);retiring.reset();}
  }
  const bool held=service.Reconcile(selected,exact,now);
  if(!held){WithdrawGuide();return;}
  if(!guide) {
    guide=music::guide_registry.Register(&GuidePort());
    if(!guide){service.CompleteTitle(selected.generation,now);return;}
    registration_epoch=selected.generation;
  }
  const auto visible=service.ViewScope();
  const bool usable=menu_availability.Visible(registration_epoch,exact,now);
  guide_epoch.store(usable&&visible&&visible.generation==registration_epoch?visible.generation:0,
                   std::memory_order_release);
}

void EnginePublishing() {
  if(ExactTitle())(void)InvalidateNative();
}
void SettingsBegin(std::uint32_t engine,std::uint32_t argument) {
  pending_generation=pending_ticket=pending_engine=0;
  pending_bank.Invalidate();
  if(!ExactTitle())return;
  pending_generation=InvalidateNative();
  if(!pending_generation)return;
  pending_engine=engine;
  pending_ticket=pending_bank.Begin(bank::kTitle,bank::kSettingsInitCall,GetCurrentThreadId(),
                                      engine,argument,Word,Bytes,Hash);
}
void SettingsEnd(std::int32_t status) {
  if(!ExactTitle()||!pending_generation||pending_generation!=bank_epoch.load()||
     !pending_bank.Finish(bank::kTitle,bank::kSettingsInitReturn,GetCurrentThreadId(),pending_ticket,status,Word))return;
  const auto exact=pending_bank.ForLockedSample(GetCurrentThreadId(),pending_engine,Word);
  if(!exact)return;
  const std::lock_guard lock(proof_mutex);
  if(pending_generation==bank_epoch.load())verified={pending_generation,exact->engine,exact->settings,exact->gains};
}
void EngineClosing() {
  if(ExactTitle())(void)InvalidateNative();
}
std::uint64_t StockEnter(std::uint32_t caller,std::uint32_t engine,std::uint32_t category) {
  if(!ExactChild(caller,category)||!ExactTitle()||!ExactEngine(engine))return 0;
  const std::lock_guard lock(proof_mutex);
  if(!verified.epoch||verified.epoch!=bank_epoch.load()||verified.engine!=engine||
     Word(engine+124)!=verified.settings||Word(verified.settings+120)!=verified.relative_gains)return 0;
  return verified.epoch;
}
bool StockLocked(std::uint64_t epoch,std::uint32_t engine,std::uint32_t lock_addr) {
  if(!epoch||bank_epoch.load()!=epoch||!engine||engine>UINT32_MAX-171||lock_addr!=engine+144)return false;
  return Word(lock_addr+20)==1&&Word(lock_addr+24).value_or(0)!=0;
}
double Relative(std::uint64_t epoch,std::uint32_t caller,bool held,std::uint32_t category,
                std::uint32_t table,double original) {
  permit.reset();readback.reset();
  if(!epoch||!held||!ExactChild(caller,category)||!table||table>UINT32_MAX-84||
     !std::isfinite(original)||original<0||original>1)return original;
  const std::lock_guard lock(proof_mutex);
  if(verified.epoch!=epoch||bank_epoch.load()!=epoch||verified.relative_gains!=table)return original;
  const auto root=Word(table+4*bank::kMusic);
  if(!root||!std::isfinite(std::bit_cast<float>(*root)))return original;
  const music::WorkerScope s{verified.engine,epoch,0x1d565937239b8561ull,GetCurrentThreadId()};
  if(!worker.valid()){
    worker=s;mixer.BindNative(s);
    if(!working_thread){
      const auto title=app_epoch.load(std::memory_order_acquire);
      auto pinned=PinnedMixerWorker::Here(mixer.Evidence(GetTickCount64()),title);
      if(pinned){working_thread.emplace(std::move(*pinned));working_title=title;}
    }
  }
  if(worker!=s)return original;
  const auto value=mixer.BeforeStockWrite(s,caller,category,static_cast<float>(original),GetTickCount64(),true);
  if(!value.native_attempt)return original;
  permit=value;
  return value.proposal.music_substitution?0.0:original;
}
void Readback(std::uint64_t epoch,std::uint32_t caller,bool held,std::uint32_t category,
              std::uint32_t table,std::uint32_t actual_bits,double used,double base) {
  if(!held||!permit||epoch!=bank_epoch.load()||permit->proposal.scope.settings_generation!=epoch||
     permit->proposal.caller!=caller||permit->proposal.category!=category||
     !table||table>UINT32_MAX-84||!std::isfinite(used)||!std::isfinite(base)||used<0||base<0)return;
  const auto stock=Word(table+4*category);
  if(stock&&*stock==actual_bits&&float(used*base)==std::bit_cast<float>(actual_bits))
    readback=static_cast<float>(used);
}
void StockReturn(std::uint64_t epoch,std::uint32_t caller,std::uint32_t category,bool held,
                 std::uint32_t status) {
  if(permit&&held&&epoch==bank_epoch.load()&&readback&&
     permit->proposal.caller==caller&&permit->proposal.category==category)
    (void)mixer.AfterStockReturn(*permit,*readback,GetTickCount64(),status==0,true);
  permit.reset();readback.reset();
}
}

