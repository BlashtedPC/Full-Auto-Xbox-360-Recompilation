#include "bounded_version_cache.h"
#include "http.h"
#include <rex/platform/process.h>
#include <thread>
namespace full_auto::version_gate {
namespace {
bool OfflineMock() {
  return rex::platform::GetEnvironmentValue("REXLIVELESS_MOCK") == "1";
}
Decision Fetch(){
  if (OfflineMock()) return Decision::Unavailable;
  const auto response=rexglue_guide::http::Request({"api.github.com",443,true},"GET",
       "/repos/BlashtedPC/Full-Auto-Xbox-360-Recompilation/releases?per_page=20",
       "", "", "application/json", 2500);
  return Evaluate(response.status,response.body);
}
VersionNotices notices;
void NotifyVersion(Decision resolved){notices.Background(resolved);}
DecisionCache latest(Fetch,NotifyVersion);
}
void CheckAtBoot(){
  if (OfflineMock()) return;
  (void)latest.Query(std::chrono::milliseconds(0));
}
Decision CheckForOnlinePlay(){
  if (OfflineMock()) return Decision::Unavailable;
  return latest.Query(std::chrono::milliseconds(350));
}
void SetNotice(Decision decision){ notices.Interactive(decision); }
const char* TakeNotice(bool home_ready){
  switch(notices.Take(home_ready)){
    case Decision::Update:return kUpdate;
    case Decision::Unavailable:return kUnavailable;
    default:return nullptr;
  }
}
}
