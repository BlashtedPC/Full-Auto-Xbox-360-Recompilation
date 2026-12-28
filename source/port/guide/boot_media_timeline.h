#pragma once
#include <cstdint>
#include <optional>
#include <string_view>

namespace full_auto::intro {
enum class BootMediaRole : std::uint8_t { opening_brand, initial_attract };
struct BootMediaLease {
 std::uint64_t title{},generation{},media_started{};
 BootMediaRole role{};
 bool operator==(const BootMediaLease&)const=default;
};
class BootMediaTimeline {
 public:
  void Begin(std::uint64_t running_title) {
    title_=running_title;started_=0;active_.reset();saw_opening_=false;front_end_=false;closed_=false;
  }
  void OriginalOpened(std::uint64_t running_title,std::string_view exact_leaf,std::uint64_t at_ns,bool success) {
    if(!success||!title_||running_title!=title_||!at_ns||front_end_||closed_)return;
    if(exact_leaf=="fa_frontend.pix") { front_end_=true;closed_=true;active_.reset();return; }
    if(exact_leaf=="credits.wmv") { closed_=true;active_.reset();return; }
    if(exact_leaf=="pseudo720.wmv"){
      if(saw_opening_)return;
      saw_opening_=true;started_=at_ns;
      Set(BootMediaRole::opening_brand,at_ns);return;
    }
    if(!saw_opening_||at_ns<started_)return;
    if(exact_leaf=="attractloop720.wmv"){
      if(active_&&active_->role==BootMediaRole::opening_brand)Set(BootMediaRole::initial_attract,at_ns);
      return;
    }
    if(exact_leaf=="attractloopalt_final.wmv"){closed_=true;active_.reset();}
  }
  std::optional<BootMediaLease> ObservedAt(std::uint64_t now,std::uint64_t running_title,
       BootMediaRole rendered_role,bool original_decoder_actively_presented)const {
    if(!original_decoder_actively_presented||running_title!=title_||!active_||closed_||front_end_||
       active_->role!=rendered_role||now<active_->media_started)return {};
    return active_;
  }
 private:
  void Set(BootMediaRole role,std::uint64_t at_ns){
    if(epoch_==UINT64_MAX){closed_=true;active_.reset();return;}
    active_={title_,++epoch_,at_ns,role};
  }
  std::uint64_t title_{},epoch_{},started_{};
  bool saw_opening_{},front_end_{},closed_{};
  std::optional<BootMediaLease> active_;
};
}

