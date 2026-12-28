#pragma once
#include "stock_profile_statistics.h"
namespace full_auto::progression_qa {
struct LocalProfileLease {
  std::uint64_t stock_owner{},local_epoch{},runtime_epoch{};
  friend bool operator==(LocalProfileLease,LocalProfileLease)=default;
  bool Ready()const{return stock_owner&&local_epoch&&runtime_epoch;}
  NativeSaveRoute::Scope Native()const{return {stock_owner,local_epoch,runtime_epoch};}
};
struct OnlineAssociation {
  LocalProfileLease local;
  std::uint64_t service_account{},service_epoch{};
  bool authenticated{},selected_record_bound{};
  friend bool operator==(OnlineAssociation,OnlineAssociation)=default;
  bool Ready()const{return local.Ready()&&service_account&&service_epoch&&authenticated&&selected_record_bound;}
};
// Only the owning app's real primary profile provider and authenticated
// service can supply the association. Local SDK owner and service account may
// differ; matching a name or raw guest claim is not a substitute.
class ProfileAssociationFence {
 public:
  bool Update(LocalProfileLease selected,std::optional<OnlineAssociation> mapping, std::uint64_t authority_revision) {
    if(!authority_revision||authority_revision<=high_)return false;
    high_=authority_revision;
    local_=selected.Ready()?selected:LocalProfileLease{};
    online_.reset();
    if(mapping&&mapping->Ready()&&mapping->local==local_)online_=*mapping;
    return true;
  }
  struct Ticket {
    LocalProfileLease local;
    std::optional<OnlineAssociation> online;
    std::uint64_t authority_revision{};
    friend bool operator==(const Ticket&,const Ticket&)=default;
  };
  std::optional<Ticket> Current()const{
    if(!local_.Ready())return {};
    return Ticket{local_,online_,high_};
  }
  bool CurrentLocal(const Ticket& t)const{
    // Local record belongs to the selected stock profile only. Signing out
    // changes the same authority revision, fencing prior callbacks.
    return local_.Ready()&&t.local==local_&&t.authority_revision==high_;
  }
  bool CurrentOnline(const Ticket& t)const{
    return CurrentLocal(t)&&online_&&t.online&&*online_==*t.online;
  }
 private:
  LocalProfileLease local_{};
  std::optional<OnlineAssociation> online_;
  std::uint64_t high_{};
};
}
