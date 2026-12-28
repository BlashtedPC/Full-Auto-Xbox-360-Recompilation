#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <filesystem>
#include "discord_activity_runtime.h"
#include "discord_runtime_provenance.h"
namespace full_auto::streamer_obs {bool VerifiedDiscordSoloRace(const void*) noexcept;}
namespace full_auto::discord_presence {
bool HasVerifiedSoloRace(const void* runtime) noexcept{return full_auto::streamer_obs::VerifiedDiscordSoloRace(runtime);}
namespace {
const std::filesystem::path& RuntimeDirectory() noexcept {
 static const auto dir=[]{
  try {
   wchar_t exe[32768]{};const auto n=GetModuleFileNameW(nullptr,exe,32768);
   if(!n||n>=32768)return std::filesystem::path{};
   auto path=std::filesystem::path(std::wstring_view(exe,n)).parent_path();
   if(!path.is_absolute()||!std::filesystem::is_regular_file(path/L"discord_partner_sdk.dll")||
      !std::filesystem::is_regular_file(path/L"full_auto_discord_activity_bridge_v2.dll"))return std::filesystem::path{};
   return path;
  }catch(...){return std::filesystem::path{};}
 }();
 return dir;
}
struct PinnedProvider {
 fa_discord_bridge_v2 api{};
 bool Open() noexcept try {
  using namespace full_auto::streamer::discord_static::provenance;
  const auto& dir=RuntimeDirectory();if(dir.empty())return false;
  Handle directory(CreateFileW(dir.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
   nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr));
  if(!directory||!IsExpectedDirectory(directory.get()))return false;
  const auto canonical=Canonical(directory.get());if(canonical.empty())return false;
  FilePin sdk(canonical,L"discord_partner_sdk.dll",10021304,
              "96844824070e933c4c5da5a61eda2c9e647877a2ef6eea95f2acac06236730f2");
  FilePin bridge(canonical,L"full_auto_discord_activity_bridge_v2.dll",500736,
                 "c28ef0e65b2a3508103b2fde4f34a57d6f2345880f0735700f952cd6f400b956");
  if(!sdk||!bridge)return false;
  auto old_sdk=GetModuleHandleW(L"discord_partner_sdk.dll");
  auto old_bridge=GetModuleHandleW(L"full_auto_discord_activity_bridge_v2.dll");
  if((old_sdk&&!sdk.Owns(old_sdk))||(old_bridge&&!bridge.Owns(old_bridge)))return false;
  const auto h=LoadLibraryExW(bridge.path().c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
  if(!bridge.Owns(h)||!sdk.Owns(GetModuleHandleW(L"discord_partner_sdk.dll")))return false;
  const auto raw=GetProcAddress(h,"fa_discord_get_api_v2");
  if(!raw)return false;
  auto get=reinterpret_cast<fa_discord_get_api_v2_fn>(raw);
  fa_discord_bridge_v2 candidate{};
  if(!get(FA_DISCORD_BRIDGE_ABI_2,sizeof candidate,&candidate)||candidate.abi_version!=FA_DISCORD_BRIDGE_ABI_2||
     candidate.table_size!=sizeof candidate||!candidate.submit||!candidate.pump||!candidate.clear||!candidate.shutdown)return false;
  api=candidate;return true;
 }catch(...){return false;}
 bool Submit(fa_discord_activity_v2 a)noexcept{return api.submit&&api.submit(a);}
 void Pump()noexcept{if(api.pump)api.pump();}
 void Clear()noexcept{if(api.clear)api.clear();}
 void Shutdown()noexcept{if(api.shutdown)api.shutdown();}
};
}
bool HasDynamicRuntime() noexcept{return !RuntimeDirectory().empty();}
struct DynamicPresence::Impl{ActivityOwner policy;PinnedProvider provider;};
DynamicPresence::DynamicPresence():impl_(std::make_unique<Impl>()){}
DynamicPresence::~DynamicPresence(){
 if(!impl_||!impl_->policy.Opened())return;
 impl_->policy.Revoke(impl_->provider);
 impl_->provider.Shutdown();
 const auto deadline=GetTickCount64()+750;
 do {impl_->provider.Pump();Sleep(5);}while(GetTickCount64()<deadline);
}
void DynamicPresence::Update(bool enabled,fa_discord_activity_v2 a) noexcept try {
 if(impl_)impl_->policy.Tick(impl_->provider,enabled,a);
}catch(...){if(impl_)impl_->policy.Revoke(impl_->provider);}
}
