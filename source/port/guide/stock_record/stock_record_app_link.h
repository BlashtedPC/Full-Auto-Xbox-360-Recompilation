#pragma once
#include "stock_record_title_port.h"
#include "native_save_open_fence.h"
#include <filesystem>
#include <memory>

namespace full_auto::progression_qa {
struct SdkRecordSession {
  StockRecordTitlePort::Scope scope;
  std::filesystem::path root;
};

// Only the pinned app's title-load handler calls Start. Guest hooks consume
// a scoped, immutable root supplied by the real SDK, never an arbitrary path.
class StockRecordAppLink {
 public:
  using Session=std::shared_ptr<const SdkRecordSession>;
  Session Start(std::uint32_t title,const void* instance,std::filesystem::path save_root) {
    if(!save_root.is_absolute()||save_root.native().size()>1024)return {};
    const std::lock_guard lock(m_);
    if(active_)return {};
    const auto scope=port_.Start(title,instance);
    if(!scope)return {};
    try {
      active_=std::make_shared<const SdkRecordSession>(SdkRecordSession{*scope,std::move(save_root)});
    }catch(...){
      (void)port_.Stop(*scope);
      return {};
    }
    return active_;
  }
  bool Stop(const Session& exact) {
    const std::lock_guard lock(m_);
    if(!exact||active_!=exact)return false;
    active_.reset();
    return port_.Stop(exact->scope);
  }
  Session Current(const void* exact_live_runtime) const {
    const std::lock_guard lock(m_);
    return exact_live_runtime&&active_&&active_->scope.instance==exact_live_runtime?active_:Session{};
  }
  bool ObserveOriginalLocalIdentity(const Session& exact,std::uint64_t effective) {
    if(!exact)return false;
    return port_.ObserveLocalOwner(exact->scope,effective);
  }
  std::optional<ProfileAssociationFence::Ticket> View(const Session& exact) const {
    return exact?port_.Ticket(exact->scope):std::nullopt;
  }
  std::optional<OwnedOpenScope> OpenScope(const Session& exact) const {
    const auto t=View(exact);
    return t?std::optional(OwnedOpenScope{t->local.runtime_epoch,t->local.stock_owner,
                                         t->local.local_epoch}):std::nullopt;
  }
  StockRecordTitlePort& Port(){return port_;}
 private:
  mutable std::mutex m_;
  StockRecordTitlePort port_;
  Session active_;
};
inline StockRecordAppLink& AppStockRecordLink(){
  static const auto app=new StockRecordAppLink;
  return *app;
}
}

