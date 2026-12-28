#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>
#include <utility>

namespace full_auto::streamer::discord_static {
inline constexpr std::string_view kPublicGameLabel="Playing Full Auto (2006)";

class DesktopTransport {
 public:
  using Completion=std::function<void(bool)>;
  virtual ~DesktopTransport()=default;
  // These methods run on the title-owner thread. Completion may arrive late
  // and on another thread; it does not read game state.
  virtual bool Open(std::uint64_t authorized_product_app_id) noexcept=0;
  // No custom text, player state, start time, assets, party, button or join ID.
  virtual bool PublishPlayingFullAuto(Completion) noexcept=0;
  virtual void PumpCallbacks() noexcept=0;
  virtual void Clear() noexcept=0;
  virtual void Close() noexcept=0;
};

// Only an opted-in build with the approved Windows Discord Social SDK produces
// a transport. The normal beta/default build returns null, not an IPC fallback.
std::unique_ptr<DesktopTransport> MakeOfficialDesktopTransport();
std::uint64_t ConfiguredProductAppId() noexcept;

// Coordinates a single owner lifecycle. Pass a build/maintenance-approved app
// ID, not a user-entered ID or token. A zero ID or null transport disables it.
class Presence final {
 public:
  using Clock=std::chrono::steady_clock;
  enum class Status { NotConfigured, Off, Ready, Pending, Active, Clearing, Unavailable, Stopped };
  Presence(std::uint64_t app_id, std::unique_ptr<DesktopTransport> transport)
      : app_id_(app_id),transport_(std::move(transport)) {}
  ~Presence() {
    // Backup only. Normal title shutdown must call BeginShutdown() and pump
    // until Closed(), allowing clearing of a publisher acknowledgement race.
    FinishClose(true);
  }
  Presence(const Presence&)=delete;
  Presence& operator=(const Presence&)=delete;

  void SetOptIn(bool enabled, Clock::time_point now) {
    if(stopping_||enabled==opt_in_)return;
    opt_in_=enabled;
    if (enabled) attempted_=false;
    else Retire(now);
  }

  void BeginShutdown(Clock::time_point now) noexcept {
    stopping_=true;
    opt_in_=false;
    Retire(now);
  }

  void Tick(Clock::time_point now) {
    if (opened_) transport_->PumpCallbacks();
    if (retiring_) {
      if (!completion_ || completion_->value.load()!=kWaiting ||
          Elapsed(now,retired_at_,kRetireWait)) FinishClose(retire_had_pending_);
      return;
    }
    if (opened_ && !active_ && completion_) {
      const auto result=completion_->value.load();
      if (result==kSuccess) {
        active_=true;
        completion_.reset();
      } else if (result==kFailure || Elapsed(now,opened_at_,kPublishWait)) {
        Retire(now);
      }
      return;
    }
    if (!opened_&&!stopping_&&opt_in_&&!attempted_&&app_id_&&transport_) {
      attempted_=true;
      auto completion=std::make_shared<Reply>();
      if (!transport_->Open(app_id_)) return;
      opened_=true;
      opened_at_=now;
      completion_=std::move(completion);
      std::weak_ptr<Reply> weak=completion_;
      const bool queued=transport_->PublishPlayingFullAuto([weak](bool ok) noexcept {
        if (auto reply=weak.lock()) {
          unsigned expected=kWaiting;
          reply->value.compare_exchange_strong(expected,ok?kSuccess:kFailure);
        }
      });
      if (!queued) {
        // Do not leave a possibly submitted frame active when an adapter
        // cannot confirm queueing. Conservatively clear it before closing.
        unsigned expected=kWaiting;
        completion_->value.compare_exchange_strong(expected,kFailure);
        Retire(now);
      }
    }
  }
  Status GetStatus() const noexcept {
    if (retiring_)return Status::Clearing;
    if (stopping_)return Status::Stopped;
    if (!app_id_||!transport_)return Status::NotConfigured;
    if (!opt_in_)return Status::Off;
    if (active_)return Status::Active;
    if (opened_)return Status::Pending;
    return attempted_?Status::Unavailable:Status::Ready;
  }
  bool Closed() const noexcept { return !opened_; }
 private:
  static constexpr auto kPublishWait=std::chrono::seconds(2);
  static constexpr auto kRetireWait=std::chrono::milliseconds(750);
  static constexpr unsigned kWaiting=0,kSuccess=1,kFailure=2;
  struct Reply { std::atomic<unsigned> value{kWaiting}; };
  template<class D>
  static bool Elapsed(Clock::time_point now,Clock::time_point then,D limit) {
    return now>=then && now-then>=limit;
  }
  void Retire(Clock::time_point now) noexcept {
    if(!opened_||retiring_)return;
    active_=false;
    // Stop exposing presence immediately; a second clear after an in-flight
    // result closes the common late acknowledgement race.
    retire_had_pending_=completion_ && completion_->value.load()==kWaiting;
    transport_->Clear();

    if (retire_had_pending_) {
      retiring_=true;
      retired_at_=now;
    } else FinishClose(false);
  }
  void FinishClose(bool clear_again) noexcept {
    if (!opened_)return;

    transport_->PumpCallbacks();
    if (clear_again)transport_->Clear();
    transport_->Close();
    completion_.reset();
    opened_=active_=retiring_=retire_had_pending_=false;
  }
  const std::uint64_t app_id_;
  std::unique_ptr<DesktopTransport> transport_;
  std::shared_ptr<Reply> completion_;
  Clock::time_point opened_at_{},retired_at_{};
  bool opened_{},active_{},retiring_{},retire_had_pending_{};
  bool opt_in_{},attempted_{},stopping_{};
};
}

