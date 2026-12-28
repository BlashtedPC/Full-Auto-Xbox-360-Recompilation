#include "full_auto_crash.h"
#include "crash_lightbar_bridge.h"
#include "guest_bridge.h"
#include <rex/ppc/context.h>
#include <chrono>

namespace {
// Full Auto (534507D5), verified TU1. The game's ordinary death/respawn
// simulation and its local-player debug command both consult these native
// records. Do not guess ownership from race order or SDL enumeration.
constexpr std::uint32_t kTitle = 0x534507D5;
constexpr std::uint32_t kRoster = 0x8274F680;
constexpr std::uint32_t kNativeLocalCars = 0x82750320;
constexpr std::uint32_t kRosterStride = 272;
constexpr std::uint32_t kLocalStride = 232;
constexpr unsigned kRaceSlots = 8;
constexpr unsigned kLocalUsers = rex::hid::IInputSystem::kMaxUsers;
constexpr std::uint8_t kPackActive = 0x80;

full_auto::CrashLightbarBridge& Effect() {
  static full_auto::CrashLightbarBridge effect;
  return effect;
}

std::uint32_t ReadBE32(const std::uint8_t* p) {
  return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|
         (std::uint32_t(p[2])<<8)|std::uint32_t(p[3]);
}

std::uint64_t Now() {
  using namespace std::chrono;
  return static_cast<std::uint64_t>(duration_cast<milliseconds>(
      steady_clock::now().time_since_epoch()).count());
}

void Publish(const PPCContext& ctx, full_auto::CrashLifecycle lifecycle) {
  if (full_auto::GuestTitleId()!=kTitle || !full_auto::IsFullAutoRaceScene()) return;
  const auto epoch=Effect().EpochForCurrentRace();
  const auto actor_address=ctx.r29.u32;
  const auto pack_address=ctx.r23.u32;
  const auto* actor=full_auto::GuestAddress(actor_address,168);
  const auto* pack=full_auto::GuestAddress(pack_address,65);
  if (!actor || !pack || ReadBE32(actor+4)!=pack_address) return;
  const auto slot=actor[59];
  if (slot>=kRaceSlots) return;
  const auto* roster=full_auto::GuestAddress(kRoster+slot*kRosterStride,kRosterStride);
  if (!roster || ReadBE32(roster+160)!=pack_address) return;
  const unsigned user=roster[152];
  if (user>=kLocalUsers) return;
  const auto* local=full_auto::GuestAddress(kNativeLocalCars+user*kLocalStride,4);
  if (!local || ReadBE32(local)!=pack_address) return;

  // At stock death scheduling the locally owned vehicle is already inactive
  // and the native delay has not yet been armed. At the post-restore node,
  // the same vehicle is active again and its pending delay was genuinely armed.
  const bool active=(pack[64]&kPackActive)!=0;
  const bool pending=actor[167]!=0;
  const bool dying=lifecycle==full_auto::CrashLifecycle::dying;
  if (active==dying || pending==dying) return;
  Effect().Observe(epoch,user,actor_address,pack_address,lifecycle,Now());
}
} // namespace

void FullAutoCrashDying(PPCContext& ctx) {
  Publish(ctx,full_auto::CrashLifecycle::dying);
}
void FullAutoCrashDyingAlt(PPCContext& ctx) {
  FullAutoCrashDying(ctx);
}
void FullAutoCrashRespawned(PPCContext& ctx) {
  Publish(ctx,full_auto::CrashLifecycle::respawned);
}

namespace full_auto {
void PumpCrashLightbar(rex::hid::IInputSystem& hid,bool foreground) {
  Effect().Tick(hid,Now(),IsFullAutoRaceScene(),foreground);
}
void ResetCrashLightbar() { Effect().ResetRace(); }
void StopCrashLightbar() { Effect().ClearOutput(Now()); }
} // namespace full_auto

