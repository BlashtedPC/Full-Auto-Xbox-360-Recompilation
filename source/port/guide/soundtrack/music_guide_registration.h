#pragma once
#include "music_guide_mailbox.h"
#include <limits>
namespace full_auto::music_guide {
struct GuideSession {std::uint64_t local_owner{},generation{};};
struct GuidePort {
  Mailbox* mailbox{};
  // Process-static mailbox and bounded cached read only. The callback must
  // not call the registry or touch the filesystem/network.
  GuideSession (*read_current_local_profile)(){};
};
struct GuideBinding {
  const GuidePort* port{};
  std::uint64_t serial{};
  friend bool operator==(GuideBinding,GuideBinding)=default;
};
class GuideRegistry {
 public:
  std::optional<GuideBinding> Register(const GuidePort* port) {
    const std::lock_guard lock(mutex_);
    return RegisterLocked(port);
  }
  // Existing single-instance harnesses attach a process-lifetime port.
  bool RegisterProcessPort(const GuidePort* port) {
    const std::lock_guard lock(mutex_);
    if(binding_)return port&&binding_->port==port;
    return RegisterLocked(port).has_value();
  }
  bool Withdraw(GuideBinding ticket) {
    const std::lock_guard lock(mutex_);
    if(!binding_||*binding_!=ticket)return false;
    binding_.reset();
    return true;
  }
  Snapshot View() const {
    const std::lock_guard lock(mutex_);
    if(!binding_)return {};
    const auto* p=binding_->port;
    const auto scope=p->read_current_local_profile();
    auto view=p->mailbox->ReadForViewer(scope.local_owner,scope.generation);
    if(view.library)view.binding_serial=binding_->serial;
    return view;
  }
  bool Request(const Snapshot& view,Selection choice) {
    const std::lock_guard lock(mutex_);
    if(!binding_||!view.library||view.binding_serial!=binding_->serial)return false;
    const auto* p=binding_->port;
    const auto scope=p->read_current_local_profile();
    if(scope.local_owner!=view.owner||scope.generation!=view.session)return false;
    // A different registration may have an equal owner, scope and revision.
    // Only accept the exact immutable library actually shown to the player.
    const auto live=p->mailbox->ReadForViewer(scope.local_owner,scope.generation);
    if(live.library!=view.library)return false;
    return p->mailbox->Submit(scope.local_owner,scope.generation,view.library->revision,choice);
  }
 private:
  std::optional<GuideBinding> RegisterLocked(const GuidePort* p) {
    if(binding_||!p||!p->mailbox||!p->read_current_local_profile||
       serial_==std::numeric_limits<std::uint64_t>::max())return {};
    return binding_=GuideBinding{p,++serial_};
  }
  mutable std::mutex mutex_;
  std::optional<GuideBinding> binding_;
  std::uint64_t serial_{};
};
inline GuideRegistry guide_registry;
inline bool InstallGuidePort(const GuidePort* port) {
  return guide_registry.RegisterProcessPort(port);
}
inline Snapshot ViewMusicSettings() {return guide_registry.View();}
inline bool RequestMusicSetting(const Snapshot& view,Selection choice) {
  return guide_registry.Request(view,choice);
}
}

