#include <unordered_map>
#include "opening_skip_gate.h"
#include "boot_media_timeline.h"
#include <rex/xam/input.h>
#include "guest_bridge.h"
#include "voice_chat.h"
#include "stock_record_native.h"
#include "native_mouse.h"
#include "full_auto_crash.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstring>
#include <mutex>
#include <utility>

#include <rex/kernel/guest_memory.h>
#include <rex/kernel/heap.h>
#include <rex/kernel/object/notification_broadcaster.h>
#include <rex/kernel/object/object_table.h>
#include <rex/kernel/types/io.h>
#include <rex/logging/log_category.h>
#include <rex/settings_registry.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include "guest.h"
#include "live.h"
#include "live_sessions.h"

namespace {
using namespace rexglue_guide;
using namespace rexglue_guide::guest;
using rex::kernel::GetProcessRuntime;
std::mutex account_mutex;
LiveSnapshot account_snapshot;
std::vector<std::function<void(Backend&)>> callbacks;
Backend* ui_backend = nullptr;
std::atomic<full_auto::GuestGuidePage> requested_page{full_auto::GuestGuidePage::kNone};
std::atomic<uint64_t> requested_card{0};
std::atomic<bool> front_end{false};
std::atomic<bool> race_scene{false};
std::atomic<bool> native_menu_selectable{false};
std::atomic<bool> pending_menu_relaunch{false};
std::mutex launch_data_mutex;
std::vector<uint8_t> guest_launch_data;
bool restore_launch_data = false;
constexpr uint32_t kMenuRelaunchCaller = 0x820E8DC8;  // TU1 Full Auto restart path.
constexpr uint32_t kMaxTitleLaunchData = 3072;

bool IsFullAutoSelfLaunch(PPCContext& ctx) {
  if (full_auto::GuestTitleId() != 0x534507D5 || ctx.lr != kMenuRelaunchCaller ||
      ctx.r4.u32 != 0 || !ctx.r3.u32) {
    return false;
  }
  std::string name;
  for (uint32_t i = 0; i < 128; ++i) {
    if (ctx.r3.u32 + i < ctx.r3.u32) return false;
    const auto* ch = full_auto::GuestAddress(ctx.r3.u32 + i);
    if (!ch) return false;
    if (!*ch) {
      return name == "default.xex" || name == "fullauto.exe" ||
             name == "game:\\default.xex" || name == "d:\\default.xex";
    }
    name += static_cast<char>(std::tolower(*ch));
  }
  return false;
}

void RestoreFullAutoLaunchData(PPCContext& caller, uint8_t* base) {
  std::vector<uint8_t> data;
  {
    std::lock_guard lock(launch_data_mutex);
    if (!restore_launch_data) return;
    restore_launch_data = false;
    data = std::move(guest_launch_data);
  }
  if (data.empty()) return;
  const auto size = static_cast<uint32_t>(data.size());
  const auto address = full_auto::GuestAllocate(size);
  if (!address) return;
  if (auto* out = full_auto::GuestOutput(address, size)) {
    std::memcpy(out, data.data(), size);
    auto context = caller;
    context.r3.u64 = address;
    context.r4.u64 = size;
    CallOriginal("__imp__XamLoaderSetLaunchData", context, base);
  }
  full_auto::GuestFree(address);
}
using CreditsClock = std::chrono::steady_clock;
std::atomic<CreditsClock::duration::rep> credits_until{0};
std::mutex intro_mutex;
using namespace full_auto::intro;
BootMediaTimeline intro_media;
OpeningSkipGate intro_keys;
std::uintptr_t intro_title{};
std::uint64_t intro_foreground{1}, intro_polled_at{};
std::optional<BootMediaLease> intro_polled, intro_pending;
std::uint64_t intro_expires{},intro_first_delivery{};
std::optional<BootMediaRole> intro_role;
bool intro_focused{};
std::uint64_t IntroNow() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(CreditsClock::now().time_since_epoch()).count();
}
MovieScope IntroScope(const BootMediaLease& lease) {
  return {lease.title,lease.generation,lease.generation,intro_foreground,
          lease.role==BootMediaRole::opening_brand?Stage::opening_clip:Stage::initial_attract};
}
void IntroOpened(std::string_view file) {
  auto* rt=GetProcessRuntime();
  const auto identity=reinterpret_cast<std::uintptr_t>(rt);
  std::lock_guard lock(intro_mutex);
  if(!intro_title||identity!=intro_title)return;
  const auto now=IntroNow();
  const auto before=intro_role?intro_media.ObservedAt(now,identity,*intro_role,true):std::nullopt;
  intro_media.OriginalOpened(identity,file,now,true);
  if(file=="pseudo720.wmv")intro_role=BootMediaRole::opening_brand;
  else if(file=="attractloop720.wmv"&&intro_role==BootMediaRole::opening_brand)
    intro_role=BootMediaRole::initial_attract;
  else if(file=="credits.wmv"||file=="attractloopalt_final.wmv"||file=="fa_frontend.pix")
    intro_role.reset();
  const auto after=intro_role?intro_media.ObservedAt(now,identity,*intro_role,true):std::nullopt;
  if(before==after)return;
  intro_polled.reset();intro_pending.reset();intro_first_delivery=0;
}
constexpr uint32_t kConnectionEstablished = 0x001510F0;
constexpr uint32_t kConnectionDisconnected = 0x001510F1;
constexpr uint32_t kOnlineXuid = 2;

void SetGamertag(uint8_t* out, uint32_t size, const std::string& name) {
  const auto length = std::min<size_t>(size - 1, name.size());
  std::memcpy(out, name.data(), length);
  out[length] = 0;
}

std::string_view FullAutoBootMovieLeaf(const PPCContext& p) {
 auto* title=GetProcessRuntime();
 if(!title||title->GetTitleID()!=0x534507D5||!p.r5.u32)return {};
 auto& mem=title->GetGuestMemory();
 const auto oa=mem.Load<rex::kernel::X_OBJECT_ATTRIBUTES>(p.r5.u32);
 if(!oa||!oa->name_ptr)return {};
 const auto nm=mem.Load<rex::kernel::X_ANSI_STRING>(oa->name_ptr);
 if(!nm||nm->length<4||nm->length>512)return {};
 const auto bytes=mem.GetReadOnlySpan(nm->pointer,nm->length);
 if(!bytes)return {};
 const std::string_view full{reinterpret_cast<const char*>(bytes->data()),bytes->size()};
 std::string leaf(full.substr(full.find_last_of("/\\")+1));
 std::ranges::transform(leaf,leaf.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
 for(const std::string_view key:{"pseudo720.wmv","attractloop720.wmv","attractloopalt_final.wmv","credits.wmv","fa_frontend.pix"})
   if(leaf==key)return key;
 return {};
}

// The preparing screen only covers the picture, so the intro movie is held back until it is done.
// Same limits as the screen itself (PreparingDialog).
void WaitForShaders() {
  static std::atomic<bool> held{false};  // the movie file is opened more than once
  if (held.exchange(true)) return;
  using Progress = void (*)(unsigned*, unsigned*);
  const HMODULE plugin = GetModuleHandleW(L"rexgpu-xenos-d3d12.dll");
  const auto progress = plugin ? reinterpret_cast<Progress>(GetProcAddress(plugin, "FullAutoPrewarmProgress")) : nullptr;
  if (!progress) return;
  const auto start = std::chrono::steady_clock::now();
  auto changed = start;
  unsigned best = 0;
  for (;;) {
    unsigned done = 0, total = 0;
    progress(&done, &total);
    if (!total || done >= total) break;
    const auto now = std::chrono::steady_clock::now();
    if (done > best) { best = done; changed = now; }
    const auto idle = now - changed;
    if ((idle > std::chrono::seconds(2) && done >= total * 9 / 10) || idle > std::chrono::seconds(30) ||
        now - start > std::chrono::seconds(180)) break;
    Sleep(50);
  }
  REXSYS_INFO("Intro held for shader preparation: {} ms",
              std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count());
}

void TrackFrontEndFile(const PPCContext& ctx) {
  auto* runtime = GetProcessRuntime();
  if (!runtime || runtime->GetTitleID() != 0x534507D5 || !ctx.r5.u32) {
    return;
  }
  auto& memory = runtime->GetGuestMemory();
  const auto attributes = memory.Load<rex::kernel::X_OBJECT_ATTRIBUTES>(ctx.r5.u32);
  if (!attributes || !attributes->name_ptr) {
    return;
  }
  const auto name = memory.Load<rex::kernel::X_ANSI_STRING>(attributes->name_ptr);
  if (!name || name->length < 6 || name->length > 512) {
    return;
  }
  const auto path = memory.GetReadOnlySpan(name->pointer, name->length);
  if (!path) {
    return;
  }
  const std::string_view text(reinterpret_cast<const char*>(path->data()), path->size());
  std::string file(text.substr(text.find_last_of("/\\") + 1));
  std::ranges::transform(file, file.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  if (file == "credits.wmv") {
    native_menu_selectable.store(false);
    credits_until.store((CreditsClock::now() + std::chrono::seconds(8)).time_since_epoch().count(),
                        std::memory_order_relaxed);
    front_end = false;
    race_scene = false;
  } else if (file == "fa_frontend.pix") {
    full_auto::ResetCrashLightbar();
    front_end = true;
    race_scene = false;
  } else if ((file.ends_with(".pix") && file.size() == 11 && file.starts_with("fa_t")) ||
             file == "dw_pilx2.pix" || file.starts_with("attractloop")) {
    full_auto::ResetCrashLightbar();
    race_scene = file.starts_with("fa_t");
    front_end = false;
    native_menu_selectable.store(false);
  }
}
}  // namespace

// Generated only from the verified TU1 image. r3 is the same native check
// used by XUI for activating Arcade Races: nonzero blocks input in transitions.
void FullAutoObserveMenuGate(PPCContext& context) {
  native_menu_selectable.store(context.r3.u32 == 0);
  FullAutoNativeMenuTick(context);
}

// Continue through the title's immediate-present arm after its earlier
// pending-blank check. This hook bypasses only the associated conditional branch.
bool FullAutoUseImmediateRacePresent() {
  return race_scene.load(std::memory_order_relaxed);
}

#ifdef _WIN32
// Read only the already-established native race-scene flag. The presentation
// thread must not read guest memory or acquire any title/UI mutex.
extern "C" __declspec(dllexport) unsigned FullAutoPresentRaceScopeV1() noexcept {
  return FullAutoUseImmediateRacePresent() ? 1u : 0u;
}
#endif

namespace full_auto {
uint8_t* GuestAddress(uint32_t address, uint32_t size) {
  auto* runtime = GetProcessRuntime();
  if (!runtime || !address || !size) {
    return nullptr;
  }
  const auto bytes = runtime->GetGuestMemory().GetReadOnlySpan(address, size);
  return bytes ? reinterpret_cast<uint8_t*>(const_cast<std::byte*>(bytes->data())) : nullptr;
}

uint8_t* GuestOutput(uint32_t address, uint32_t size) {
  auto* runtime = GetProcessRuntime();
  if (!runtime || !address || !size) {
    return nullptr;
  }
  const auto bytes = runtime->GetGuestMemory().GetWritableSpan(address, size);
  return bytes ? reinterpret_cast<uint8_t*>(bytes->data()) : nullptr;
}

uint32_t GuestAllocate(uint32_t size) {
  auto* runtime = GetProcessRuntime();
  return runtime ? runtime->GetGuestHeap().SystemHeapAlloc(size) : 0;
}

void GuestFree(uint32_t address) {
  if (auto* runtime = GetProcessRuntime(); runtime && address) {
    runtime->GetGuestHeap().SystemHeapFree(address);
  }
}

uint32_t GuestTitleId() {
  auto* runtime = GetProcessRuntime();
  return runtime ? runtime->GetTitleID() : 0;
}

void GuestNotify(uint32_t id, uint32_t value) {
  if (auto* runtime = GetProcessRuntime(); runtime && runtime->IsRunning()) {
    runtime->GetNotificationBroadcaster().BroadcastNotification(id, value);
  }
}

void GuestSignalEvent(uint32_t handle) {
  if (auto* runtime = GetProcessRuntime()) {
    if (auto event = runtime->GetObjectTable().Get<rex::kernel::IGuestEvent>(handle)) {
      event->Set();
    }
  }
}

void GuestComplete(const PPCContext& caller, uint32_t overlap, uint32_t result,
                   uint32_t extended, uint32_t length) {
  auto* runtime = GetProcessRuntime();
  if (!runtime || !overlap) {
    return;
  }
  auto context = caller;
  context.r3.u64 = overlap;
  context.r4.u64 = result;
  context.r5.u64 = extended;
  context.r6.u64 = length;
  CallOriginal("__imp__XMsgCompleteIORequest", context, runtime->GetMembase().GetBase());
}

void PublishGuestAccount(const LiveSnapshot& account) {
  bool changed;
  {
    std::lock_guard lock(account_mutex);
    changed = account.signed_in != account_snapshot.signed_in ||
              account.connected != account_snapshot.connected || account.me.xuid != account_snapshot.me.xuid;
    account_snapshot = account;
  }
  if (changed) {
    REXSYS_INFO("RexLiveless guest account state: {}", account.connected ? "online" : "offline");
    GuestNotify(0x0000000A, 1);
    GuestNotify(0x02000001, account.connected ? kConnectionEstablished : kConnectionDisconnected);
  }
}

unsigned RouteHomeXboxLive(uint32_t native_result) {
  // Called only from the proven stock home menu's Xbox Live selection arm.
  if (!IsFullAutoFrontEnd() || !native_result || !GuestOutput(native_result,4)) return 0u;
  auto page = GuestGuidePage::kHomeSignIn;
  {
    std::lock_guard lock(account_mutex);
    if (account_snapshot.signed_in && account_snapshot.me.xuid) {
      // A remembered local identity intentionally survives a network outage.
      // Only a live connection should enter the title-owned online menu.
      if (account_snapshot.connected) {
        // A current native online selection supersedes only old Home-owned prompts.
        auto pending = requested_page.load();
        if (pending == GuestGuidePage::kHomeSignIn || pending == GuestGuidePage::kHomeConnection)
          (void)requested_page.compare_exchange_strong(pending, GuestGuidePage::kNone);
        return 2u;
      }
      page = GuestGuidePage::kHomeConnection;
    }
  }
  auto pending = GuestGuidePage::kNone;
  if (!requested_page.compare_exchange_strong(pending, page) &&
      (pending == GuestGuidePage::kAccount || pending == GuestGuidePage::kHomeSignIn ||
       pending == GuestGuidePage::kHomeConnection)) {
    // Replace only a generic account prompt or earlier Home online intent.
    (void)requested_page.compare_exchange_strong(pending, page);
  }
  return 1u;  // Stay on Home while sign-in or a previously queued Guide action shows.
}

uint64_t GuestGamercardXuid() { return requested_card.load(); }

void RequestGuestGuidePage(GuestGuidePage page) { requested_page = page; }

GuestGuidePage TakeGuestGuideRequest() {
  return requested_page.exchange(GuestGuidePage::kNone);
}

bool IsFullAutoFrontEnd() {
  auto* runtime = GetProcessRuntime();
  return runtime && runtime->IsRunning() && front_end.load() && native_menu_selectable.load();
}

// Art alone may continue during the stock non-selectable transition. The
// selectable gate remains mandatory for every clickable/input owner above.
bool IsFullAutoFrontEndPaintActive() {
  auto* runtime = GetProcessRuntime();
  return runtime && runtime->IsRunning() && front_end.load() && !race_scene.load();
}

bool IsFullAutoRaceScene() {
  auto* runtime = GetProcessRuntime();
  return runtime && runtime->IsRunning() && race_scene.load();
}

bool TakeFullAutoMenuRelaunch() {
  return pending_menu_relaunch.exchange(false);
}

void ResetFullAutoFrontEnd() {
  {
    std::lock_guard lock(intro_mutex);
    intro_title=reinterpret_cast<std::uintptr_t>(GetProcessRuntime());
    intro_media.Begin(intro_title);
    intro_keys.ResetTitle();intro_polled.reset();intro_pending.reset();intro_role.reset();
  }
  ResetNativeMouse();
  race_scene = false;
  native_menu_selectable.store(false);
  front_end = false;
  credits_until = 0;
  requested_page = GuestGuidePage::kNone;
}

void FullAutoIntroContext(bool focused) {
  std::lock_guard lock(intro_mutex);
  if(intro_focused==focused)return;
  intro_focused=focused;
  if(++intro_foreground==0)++intro_foreground;
  intro_pending.reset();
  intro_polled.reset();
}
bool FullAutoIntroInput(unsigned key,bool down,bool repeat,bool blocked) {
  std::lock_guard lock(intro_mutex);
  const auto now=IntroNow();
  const auto live=intro_role?intro_media.ObservedAt(now,intro_title,*intro_role,true):std::nullopt;
  const bool proven=live&&intro_polled==live&&now-intro_polled_at<250000000ull;
  const auto scope=proven?IntroScope(*live):MovieScope{};
  intro_keys.Observe({scope,proven,proven});
  const auto outcome=intro_keys.Edge(static_cast<DeviceKey>(key),down,repeat,scope,blocked||!intro_focused);
  if(outcome.trigger_original_skip&&live){intro_pending=live;intro_expires=now+250000000ull;intro_first_delivery=0;}
  return outcome.consumed;
}

bool IsFullAutoCreditsIntro() {
  auto* runtime = GetProcessRuntime();
  return runtime && runtime->IsRunning() && CreditsClock::now().time_since_epoch().count() <
      credits_until.load(std::memory_order_relaxed);
}
}  // namespace full_auto

namespace rexglue_guide::guest {
static Func Lookup(const char* name);
Func Original(const char* name) {
  // Hooks call this on every guest call (input is read many times a frame): look each name up once.
  static thread_local std::unordered_map<const char*, Func> found;
  if (const auto it = found.find(name); it != found.end()) return it->second;
  const auto func = Lookup(name);
  if (func) found.emplace(name, func);
  return func;
}
static Func Lookup(const char* name) {
#ifdef _WIN32
  const auto runtime = GetModuleHandleW(L"rexkernel.dll");
  return runtime ? reinterpret_cast<Func>(GetProcAddress(runtime, name)) : nullptr;
#else
  return reinterpret_cast<Func>(dlsym(RTLD_NEXT, name));
#endif
}
}  // namespace rexglue_guide::guest

namespace rexglue_guide::live {
LiveSnapshot Snapshot(int user) {
  std::lock_guard lock(account_mutex);
  return user == 0 ? account_snapshot : LiveSnapshot{};
}

bool Online() { return Snapshot().connected; }

void Post(std::function<void(Backend&)> work) {
  std::lock_guard lock(account_mutex);
  callbacks.push_back(std::move(work));
}

void Attach(int user, Backend* backend) {
  if (!user) {
    ui_backend = backend;
  }
}

void Pump() {
  std::vector<std::function<void(Backend&)>> pending;
  {
    std::lock_guard lock(account_mutex);
    pending.swap(callbacks);
  }
  if (ui_backend) {
    for (auto& callback : pending) {
      callback(*ui_backend);
    }
  }
}

std::string LeaderboardBlocked() {
  return Online() ? std::string{} : "Connect to RexLiveless to submit scores.";
}

const std::string& Build() {
  static const std::string build = "1.0.1";
  return build;
}
}  // namespace rexglue_guide::live

extern "C" REX_FUNC(__imp__XamUserGetSigninState) {
  const auto account = live::Snapshot(ctx.r3.u32);
  if (!account.signed_in) {
    return CallOriginal("__imp__XamUserGetSigninState", ctx, base);
  }
  Return(ctx, 2);
}

extern "C" REX_FUNC(__imp__XamUserGetXUID) {
  const auto account = live::Snapshot(ctx.r3.u32);
  auto* out = full_auto::GuestOutput(ctx.r5.u32, sizeof(uint64_t));
  if (!account.signed_in || !(ctx.r4.u32 & kOnlineXuid) || !out) {
    const auto slot=ctx.r3.u32,mask=ctx.r4.u32,out_address=ctx.r5.u32;
    CallOriginal("__imp__XamUserGetXUID", ctx, base);
    full_auto::stock_record::OriginalPrimary(slot,mask,out_address,ctx.r3.u32);
    return;
  }
  Store64(out, account.me.xuid);
  Return(ctx, 0);
}

extern "C" REX_FUNC(__imp__XamContentCreate) {
  const auto site=std::uint32_t(ctx.lr),async=ctx.r9.u32;
  full_auto::stock_record::BeforeOpen(site,ctx.r5.u32,ctx.r6.u32,async);
  CallOriginal("__imp__XamContentCreate",ctx,base);
  full_auto::stock_record::AfterOpen(site,ctx.r3.u32,async);
}
extern "C" REX_FUNC(__imp__NtReadFile) {
  const auto site=std::uint32_t(ctx.lr);
  full_auto::stock_record::BeforeRead(site,ctx.r3.u32,ctx.r9.u32,ctx.r8.u32,ctx.r7.u32,ctx.r10.u32);
  CallOriginal("__imp__NtReadFile",ctx,base);
  full_auto::stock_record::AfterRead(site,ctx.r3.u32);
}

extern "C" REX_FUNC(__imp__XamUserGetSigninInfo) {
  const auto account = live::Snapshot(ctx.r3.u32);
  const auto flags = ctx.r4.u32;
  auto* out = full_auto::GuestOutput(ctx.r5.u32, 0x28);
  CallOriginal("__imp__XamUserGetSigninInfo", ctx, base);
  if (!account.signed_in || !out || ctx.r3.u32) {
    return;
  }
  if (flags != 1) {
    Store64(out, account.me.xuid);
  }
  Store32(out + 8, Load32(out + 8) | 1);
  Store32(out + 0xC, 2);
  SetGamertag(out + 0x18, 16, account.me.gamertag);
}

extern "C" REX_FUNC(__imp__XamUserGetName) {
  const auto account = live::Snapshot(ctx.r3.u32);
  const auto length = ctx.r5.u32;
  auto* out = full_auto::GuestOutput(ctx.r4.u32, length);
  if (!account.signed_in || !out) {
    return CallOriginal("__imp__XamUserGetName", ctx, base);
  }
  SetGamertag(out, length, account.me.gamertag);
  Return(ctx, 0);
}

extern "C" REX_FUNC(__imp__XamShowSigninUI) {
  if (live::Snapshot().signed_in) {
    return CallOriginal("__imp__XamShowSigninUI", ctx, base);
  }
  requested_page = full_auto::GuestGuidePage::kAccount;
  Return(ctx, 0);
}

extern "C" REX_FUNC(__imp__XamShowFriendsUI) {
  requested_page = live::Online() ? full_auto::GuestGuidePage::kFriends
                                  : full_auto::GuestGuidePage::kAccount;
  Return(ctx, 0);
}

// The lobby's "view gamercard" button: show the Guide's player card instead.
extern "C" REX_FUNC(__imp__XamShowGamerCardUIForXUID) {
  requested_card = ctx.r4.u64;
  requested_page = full_auto::GuestGuidePage::kGamercard;
  Return(ctx, 0);
}

// The lobby's "Player Review" does what Send Feedback on a gamercard does.
extern "C" REX_FUNC(__imp__XamShowPlayerReviewUI) {
  requested_page = full_auto::GuestGuidePage::kPlayerReview;
  Return(ctx, 0);
}

extern "C" REX_FUNC(__imp__XamShowMarketplaceUI) {
  // The game's Xbox LIVE Marketplace opens the Guide's Download Content page.
  requested_page = full_auto::GuestGuidePage::kDownloadContent;
  Return(ctx, 0);
}

extern "C" REX_FUNC(__imp__XamLoaderLaunchTitle) {
  if (IsFullAutoSelfLaunch(ctx)) {
    {
      std::lock_guard lock(launch_data_mutex);
      restore_launch_data = true;
    }
    full_auto::ResetFullAutoFrontEnd();
    pending_menu_relaunch = true;
    REXSYS_INFO("Full Auto requested a return to its main menu");
  }
  CallOriginal("__imp__XamLoaderLaunchTitle", ctx, base);
}

extern "C" REX_FUNC(__imp__XamLoaderSetLaunchData) {
  const uint32_t size = ctx.r4.u32;
  const auto* data = size && size <= kMaxTitleLaunchData
      ? full_auto::GuestAddress(ctx.r3.u32, size) : nullptr;
  std::vector<uint8_t> copy;
  if (data) copy.assign(data, data + size);
  CallOriginal("__imp__XamLoaderSetLaunchData", ctx, base);
  if (ctx.r3.u32 == 0) {
    std::lock_guard lock(launch_data_mutex);
    guest_launch_data = std::move(copy);
    restore_launch_data = false;
  }
}

extern "C" REX_FUNC(__imp__XamLoaderGetLaunchData) {
  RestoreFullAutoLaunchData(ctx, base);
  CallOriginal("__imp__XamLoaderGetLaunchData", ctx, base);
}

extern "C" REX_FUNC(__imp__XamLoaderGetLaunchDataSize) {
  RestoreFullAutoLaunchData(ctx, base);
  CallOriginal("__imp__XamLoaderGetLaunchDataSize", ctx, base);
}

namespace {
// Milliseconds on the steady clock: when a requested Start press lapses, and when its first poll got it.
std::atomic<std::int64_t> start_wanted_until{0};
std::atomic<std::int64_t> start_first_poll{0};
std::int64_t StartClockMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
// Menu steps still to be played (up or right is positive), and when the current one began.
std::atomic<int> stick_steps{0};
std::atomic<bool> stick_sideways{false};
std::atomic<std::int64_t> stick_step_start{0};
std::atomic<int> stick_step_way{0};
}  // namespace
namespace full_auto {
void StepTitleStick(int steps,bool sideways) {
  if(stick_sideways.exchange(sideways)!=sideways)stick_steps.store(0);
  stick_steps.store(std::clamp(stick_steps.load()+steps,-4,4));
}
void PressTitleStart() {
  start_first_poll.store(0);
  start_wanted_until.store(StartClockMs() + 1500);
}
}  // namespace full_auto

extern "C" REX_FUNC(__imp__XamInputGetState) {
  const auto user=ctx.r3.u32,flags=ctx.r4.u32,dest=ctx.r5.u32;
  const auto return_site=ctx.lr;
  CallOriginal("__imp__XamInputGetState",ctx,base);
  if(return_site!=0x820E89DC||user!=0||flags!=0||!dest||ctx.r3.u32!=0)return;
  auto* rt=GetProcessRuntime();
  if(!rt||rt->GetTitleID()!=0x534507D5)return;
  if(const auto until=start_wanted_until.load()){
    const auto now=StartClockMs();
    std::int64_t first=0;
    if(start_first_poll.compare_exchange_strong(first,now))first=now;
    // Held for a few frames, then let go.
    if(now<until&&now-first<120){
      const auto existing=rt->GetGuestMemory().Load<rex::xam::X_INPUT_STATE>(dest);
      auto* out=full_auto::GuestOutput(dest,sizeof(rex::xam::X_INPUT_STATE));
      if(existing&&out){
        auto updated=*existing;
        updated.packet_number=static_cast<std::uint32_t>(updated.packet_number)+1;
        updated.gamepad.buttons=static_cast<std::uint16_t>(updated.gamepad.buttons)|rex::xam::kXInputGamepadStart;
        std::memcpy(out,&updated,sizeof(updated));
      }
    } else start_wanted_until.store(0);
  }
  if(const unsigned held=full_auto::CarCameraArrows()){  // car select: turn the camera
    const auto existing=rt->GetGuestMemory().Load<rex::xam::X_INPUT_STATE>(dest);
    auto* out=full_auto::GuestOutput(dest,sizeof(rex::xam::X_INPUT_STATE));
    if(existing&&out){
      auto updated=*existing;
      updated.packet_number=static_cast<std::uint32_t>(updated.packet_number)+1;
      const auto axis=[](bool minus,bool plus){return static_cast<std::int16_t>(minus==plus?0:plus?32767:-32767);};
      updated.gamepad.thumb_rx=axis(held&1,held&2);
      updated.gamepad.thumb_ry=axis(held&8,held&4);
      std::memcpy(out,&updated,sizeof(updated));
    }
  }
  if(full_auto::RaceBoostHeld()){  // Shift: the left bumper, which is boost
    const auto existing=rt->GetGuestMemory().Load<rex::xam::X_INPUT_STATE>(dest);
    auto* out=full_auto::GuestOutput(dest,sizeof(rex::xam::X_INPUT_STATE));
    if(existing&&out){
      auto updated=*existing;
      updated.packet_number=static_cast<std::uint32_t>(updated.packet_number)+1;
      updated.gamepad.buttons=static_cast<std::uint16_t>(updated.gamepad.buttons)|0x0100;
      std::memcpy(out,&updated,sizeof(updated));
    }
  }
  {
    const auto now=StartClockMs();
    auto began=stick_step_start.load();
    // Each step: the stick held 60 ms, then let go for 60 ms so the next one registers.
    if(now-began>=120&&stick_steps.load()){
      const int way=stick_steps.load()>0?1:-1;
      stick_steps.fetch_sub(way);stick_step_way.store(way);stick_step_start.store(began=now);
    }
    if(began&&now-began<60){
      const auto existing=rt->GetGuestMemory().Load<rex::xam::X_INPUT_STATE>(dest);
      auto* out=full_auto::GuestOutput(dest,sizeof(rex::xam::X_INPUT_STATE));
      if(existing&&out){
        auto updated=*existing;
        updated.packet_number=static_cast<std::uint32_t>(updated.packet_number)+1;
        const auto push=static_cast<std::int16_t>(stick_step_way.load()*32767);
        if(stick_sideways.load())updated.gamepad.thumb_lx=push; else updated.gamepad.thumb_ly=push;
        std::memcpy(out,&updated,sizeof(updated));
      }
    }
  }
  std::lock_guard lock(intro_mutex);
  if(!intro_focused||!intro_role||reinterpret_cast<std::uintptr_t>(rt)!=intro_title)return;
  const auto now=IntroNow();
  const auto live=intro_media.ObservedAt(now,intro_title,*intro_role,true);
  if(!live)return;
  intro_polled=live;intro_polled_at=now;
  // Skip Intro Videos: the same button a player would press, once the video has been up a
  // moment, and again after two seconds if it is still playing.
  if(!intro_pending){
    static std::optional<BootMediaLease> seen;
    static std::uint64_t seen_at=0,pressed_at=0;
    if(seen!=live){seen=live;seen_at=now;pressed_at=0;}
    const auto skip=REX_SETTINGS().Find("full_auto.skip_intro");
    if(skip&&(*skip)->GetText()=="true"&&IntroScope(*live).Live()&&now-seen_at>=500000000ull&&
        (!pressed_at||now-pressed_at>=2000000000ull)){
      pressed_at=now;intro_pending=live;intro_expires=now+250000000ull;intro_first_delivery=0;
    }
  }
  if(!intro_pending||intro_pending!=live||now>intro_expires||
      (intro_first_delivery&&now-intro_first_delivery>=75000000ull)){
    intro_pending.reset();return;
  }
  const auto existing=rt->GetGuestMemory().Load<rex::xam::X_INPUT_STATE>(dest);
  auto* out=full_auto::GuestOutput(dest,sizeof(rex::xam::X_INPUT_STATE));
  if(!existing||!out)return;
  auto updated=*existing;
  const auto button=live->role==BootMediaRole::opening_brand
    ?rex::xam::kXInputGamepadStart:rex::xam::kXInputGamepadA;
  updated.gamepad.buttons=static_cast<std::uint16_t>(updated.gamepad.buttons)|button;
  std::memcpy(out,&updated,sizeof(updated));
  if(!intro_first_delivery){
    intro_first_delivery=now;
    REXSYS_INFO("Full Auto intro shortcut routed to stock action {}",unsigned(button));
  }
}

extern "C" REX_FUNC(__imp__NtCreateFile) {
  const auto leaf=FullAutoBootMovieLeaf(ctx);
  if(leaf=="pseudo720.wmv")WaitForShaders();
  TrackFrontEndFile(ctx);
  CallOriginal("__imp__NtCreateFile", ctx, base);
  if(ctx.r3.u32==0&&!leaf.empty())IntroOpened(leaf);
}

extern "C" REX_FUNC(__imp__NtOpenFile) {
  const auto leaf=FullAutoBootMovieLeaf(ctx);
  if(leaf=="pseudo720.wmv")WaitForShaders();
  TrackFrontEndFile(ctx);
  CallOriginal("__imp__NtOpenFile", ctx, base);
  if(ctx.r3.u32==0&&!leaf.empty())IntroOpened(leaf);
}

extern "C" REX_FUNC(__imp__XamUserCheckPrivilege) {
  const auto account = live::Snapshot(ctx.r3.u32 == 0xFF ? 0 : ctx.r3.u32);
  auto* out = full_auto::GuestOutput(ctx.r5.u32, sizeof(uint32_t));
  if (!account.signed_in || !out) {
    return CallOriginal("__imp__XamUserCheckPrivilege", ctx, base);
  }
  Store32(out, account.connected ? 1 : 0);
  Return(ctx, 0);
}

extern "C" REX_FUNC(__imp__XMsgInProcessCall) {
  if (ctx.r3.u32 == 0xFC) {
    switch (ctx.r4.u32) {
      case 0x00058003:
        return Return(ctx, live::Online() ? kConnectionEstablished : kConnectionDisconnected);
      case 0x00058023:
        return Return(ctx, sessions::FillAcceptedInvite(ctx.r6.u32) ? 0 : 0x80004005);
    }
  }
  CallOriginal("__imp__XMsgInProcessCall", ctx, base);
}

// The lobby's own speaker pictures, fed by our voice chat. The game fetches a row by number and then
// sets its pictures with "has voice" in r4 and "talking" in r5, both false without an Xbox headset.
// The row's gamertag is in the title's own lobby name list, which the levels and flags read too.
namespace {
constexpr uint32_t kLobbyNames = 0x82751718u, kLobbyNameStride = 0x580u;
thread_local uint32_t t_lobby_row = 8;
}  // namespace

extern "C" REX_FUNC(__imp__sub_8210B340);
extern "C" REX_FUNC(sub_8210B340) {
  t_lobby_row = ctx.r4.u32;
  __imp__sub_8210B340(ctx, base);
}

extern "C" REX_FUNC(__imp__sub_8210AFB8);
extern "C" REX_FUNC(sub_8210AFB8) {
  // An empty row passes itself as its record; a departed player's name can still be in the list.
  if (const uint32_t row = t_lobby_row; row < 8 && ctx.r3.u32 != ctx.r31.u32) {
    const auto* text = reinterpret_cast<const char*>(base + kLobbyNames + kLobbyNameStride * row);
    const std::string name(text, strnlen(text, 16));
    if (const int icon = full_auto::voice_chat::LobbyIcon(name); icon >= 0) {
      ctx.r4.u64 = 1;
      ctx.r5.u64 = uint64_t(icon);
    }
  }
  __imp__sub_8210AFB8(ctx, base);
}
