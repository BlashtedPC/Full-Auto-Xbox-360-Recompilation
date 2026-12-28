#include "bounded_version_cache.h"
#include "http.h"
#include <rex/platform/process.h>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#include <string>
#endif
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
#ifdef _WIN32
std::wstring UpdateScript(){
  std::wstring value(32768,L'\0');
  const auto size=GetEnvironmentVariableW(L"FULL_AUTO_UPDATE_SCRIPT",value.data(),static_cast<DWORD>(value.size()));
  if(!size||size>=value.size())return {};
  value.resize(size);
  return value;
}
#endif
}
bool CanUpdateAndRestart(){
#ifdef _WIN32
  return !OfflineMock() && !UpdateScript().empty() &&
         latest.Query(std::chrono::milliseconds(0))==Decision::Update;
#else
  return false;
#endif
}
bool StartUpdateAndRestart(){
#ifdef _WIN32
  const auto script=UpdateScript();
  wchar_t system[MAX_PATH]{};
  const auto size=GetSystemDirectoryW(system,MAX_PATH);
  if(script.empty()||!size||size>=MAX_PATH)return false;
  const auto shell=std::wstring(system)+L"\\WindowsPowerShell\\v1.0\\powershell.exe";
  std::wstring command=L"\""+shell+L"\" -NoProfile -STA -ExecutionPolicy Bypass -File \""+script+
      L"\" -UpdateNow -WaitPid "+std::to_wstring(GetCurrentProcessId());
  STARTUPINFOW startup{sizeof(startup)};
  PROCESS_INFORMATION process{};
  if(!CreateProcessW(shell.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NEW_CONSOLE,
                     nullptr,nullptr,&startup,&process))return false;
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  return true;
#else
  return false;
#endif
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
    case Decision::Update:
      return CanUpdateAndRestart() ? "Open the Guide, then Preferences > Update and Restart." : kUpdate;
    case Decision::Unavailable:return kUnavailable;
    default:return nullptr;
  }
}
}
