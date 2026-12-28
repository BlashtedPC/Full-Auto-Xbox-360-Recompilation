#pragma once
#include "fa_discord_bridge_v2.h"
#include <optional>
namespace full_auto::discord_presence {
inline bool ValidActivity(fa_discord_activity_v2 a) {
 return a.phase<=FA_DISCORD_ONLINE&&((!a.lap&&!a.total)||
   (a.phase>=FA_DISCORD_SOLO&&a.lap&&a.lap<=a.total&&a.total<=999));
}
inline bool SameActivity(fa_discord_activity_v2 a,fa_discord_activity_v2 b) {
 return a.phase==b.phase&&a.lap==b.lap&&a.total==b.total;
}
// Owner thread only. One outstanding publish, latest submitted state wins.
// A clear always requires re-clear after an in-flight result before next send.
class ActivityQueue {
 public:
 bool Submit(fa_discord_activity_v2 a){
  if(!ValidActivity(a))return false;
  desired_=a;return true;
 }
 void Clear(){desired_.reset();committed_.reset();if(pending_)withdrawn_=true;}
 std::optional<fa_discord_activity_v2> Next(){
  if(pending_||!desired_||(committed_&&SameActivity(*committed_,*desired_)))return {};
  pending_=desired_;return pending_;
 }
 bool Complete(bool ok){
  if(!pending_)return false;
  const bool must_clear=withdrawn_;
  if(!must_clear&&ok)committed_=pending_;
  if(!ok&&desired_&&SameActivity(*pending_,*desired_))desired_.reset();
  pending_.reset();withdrawn_=false;return must_clear;
 }
 private:
 std::optional<fa_discord_activity_v2> desired_,pending_,committed_;
 bool withdrawn_=false;
};
}
