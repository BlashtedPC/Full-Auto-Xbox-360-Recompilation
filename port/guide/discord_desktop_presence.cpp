#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <filesystem>
#include "fa_discord_bridge_abi.h"
#include "discord_desktop_presence.h"
#include "discord_runtime_provenance.h"
namespace full_auto::streamer::discord_static {
namespace {
inline constexpr std::uint64_t kApprovedId=1584398394133053633ULL;
const std::filesystem::path& RuntimeDirectory() noexcept {
  static const auto dir=[] {
    try {
      wchar_t exe[32768]{};
      const auto n=GetModuleFileNameW(nullptr,exe,32768);
      if(!n||n>=32768)return std::filesystem::path{};
      auto path=std::filesystem::path(std::wstring_view(exe,n)).parent_path();
      if(!path.is_absolute()||!std::filesystem::is_regular_file(path/L"discord_partner_sdk.dll")||
         !std::filesystem::is_regular_file(path/L"full_auto_discord_bridge.dll"))return std::filesystem::path{};
      return path;
    } catch(...) {return std::filesystem::path{};}
  }();
  return dir;
}
class BridgeTransport final:public DesktopTransport {
 public:
  bool Open(std::uint64_t id) noexcept override {
    if(id!=kApprovedId||opened_)return false;
    try {
      if(!get_) {
        const auto& dir=RuntimeDirectory();
        if(dir.empty())return false;
        // Hold verified read-only file handles across LoadLibraryExW; no per-frame hashing.
        using namespace provenance;
        Handle directory(CreateFileW(dir.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
            nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr));
        if(!directory||!IsExpectedDirectory(directory.get()))return false;
        const auto canonical=Canonical(directory.get());
        if(canonical.empty())return false;
        FilePin sdk(canonical,L"discord_partner_sdk.dll",10021304,
                    "96844824070e933c4c5da5a61eda2c9e647877a2ef6eea95f2acac06236730f2");
        FilePin bridge(canonical,L"full_auto_discord_bridge.dll",499712,
                       "321fbd2d088f26a7ea7ec01aa6971bfbeeb0a7601111b5dd5c62c17355f0a095");
        if(!sdk||!bridge)return false;
        const auto existing_sdk=GetModuleHandleW(L"discord_partner_sdk.dll");
        const auto existing_bridge=GetModuleHandleW(L"full_auto_discord_bridge.dll");
        if((existing_sdk&&!sdk.Owns(existing_sdk))||(existing_bridge&&!bridge.Owns(existing_bridge)))return false;
        // Deliberately never unload: a vendor callback may finish asynchronously.
        const auto h=LoadLibraryExW(bridge.path().c_str(),nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!bridge.Owns(h)||!sdk.Owns(GetModuleHandleW(L"discord_partner_sdk.dll")))return false;
        auto raw=GetProcAddress(h,"fa_discord_get_api_v1");
        if(!raw)return false;
        get_=reinterpret_cast<fa_discord_get_api_fn>(raw);
      }
      if(!get_(FA_DISCORD_BRIDGE_ABI_1,sizeof api_,&api_)||
         api_.abi_version!=FA_DISCORD_BRIDGE_ABI_1||api_.table_size!=sizeof api_||
         !api_.begin_static||!api_.pump||!api_.clear||!api_.shutdown)return false;
      opened_=true;return true;
    } catch(...) { return false; }
  }
  bool PublishPlayingFullAuto(Completion completion) noexcept override {
    if(!opened_||!api_.begin_static())return false;
    done_=std::move(completion);return true;
  }
  void PumpCallbacks() noexcept override {
    if(!opened_)return;
    const auto result=api_.pump();
    if(result!=FA_DISCORD_PENDING)if(auto cb=std::exchange(done_,{}))cb(result==FA_DISCORD_ACTIVE);
  }
  void Clear() noexcept override {if(opened_)api_.clear();}
  void Close() noexcept override {
    if(opened_){api_.shutdown();opened_=false;}
    done_={};
  }
 private:
  fa_discord_get_api_fn get_{};
  fa_discord_bridge_v1 api_{};
  Completion done_;
  bool opened_{};
};
}
std::uint64_t ConfiguredProductAppId() noexcept {return RuntimeDirectory().empty()?0:kApprovedId;}
std::unique_ptr<DesktopTransport> MakeOfficialDesktopTransport(){
  if (RuntimeDirectory().empty()) return {};
  return std::make_unique<BridgeTransport>();
}
}
