#pragma once
#include <array>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <nlohmann/json.hpp>
namespace full_auto::version_gate {
using Json = nlohmann::json;
using Version = std::array<unsigned,3>;
inline constexpr std::string_view kBuild = "1.3.0";
inline constexpr uint32_t kWire = 1;
inline constexpr uint32_t kContext = 0x7FF04641;
enum class Decision { Allow, Update, Unavailable };
inline constexpr const char* kUpdate = "Update via RecompLauncher or GitHub Releases to play online.";
inline constexpr const char* kUnavailable = "Couldn't verify the Full Auto version. Try online again shortly. Offline play is still available.";
inline std::optional<std::pair<Version,bool>> Parse(std::string_view in) {
  if (in.starts_with('v')) in.remove_prefix(1);
  const bool stable = !in.ends_with("-beta");
  if (!stable) in.remove_suffix(5);
  Version value{};
  for (size_t i = 0; i < value.size(); ++i) {
    const auto dot = in.find('.');
    if ((dot == in.npos) != (i == 2)) return {};
    const auto part = in.substr(0,dot);
    if (part.empty() || part.size()>6 || (part.size()>1 && part.front()=='0')) return {};
    const auto p = std::from_chars(part.data(),part.data()+part.size(),value[i]);
    if (p.ec != std::errc{} || p.ptr != part.data()+part.size()) return {};
    if (dot != in.npos) in.remove_prefix(dot+1);
  }
  return std::pair{value,stable};
}
inline std::optional<uint32_t> SessionCode(std::string_view build, uint32_t wire=kWire) {
  const auto release=Parse(build);
  if(!release||!wire||wire>255)return {};
  const auto& [v,stable]=*release;
  if(v[0]>127||v[1]>127||v[2]>255)return {};
  // Same reserved service context, but bind it to both the wire protocol and
  // the exact release. A stable build does not silently accept its old beta.
  return (wire<<23)|(uint32_t(stable)<<22)|(v[0]<<15)|(v[1]<<8)|v[2];
}
inline bool DigestSyntax(std::string_view digest) {
  return digest.size()==71&&digest.starts_with("sha256:")&&
    digest.substr(7).find_first_not_of("0123456789abcdefABCDEF")==std::string_view::npos;
}
inline bool IsPublishedWindowsPackage(const Json& assets,std::string_view remote_tag,Version version) {
  constexpr std::string_view repo="BlashtedPC/Full-Auto-Xbox-360-Recompilation";
  constexpr std::string_view prefix="https://github.com/";
  const auto name="FullAuto-v"+std::to_string(version[0])+"."+std::to_string(version[1])+"."+
      std::to_string(version[2]);
  const auto modern=name+"-Windows-x64.zip";
  const auto legacy=name+"-ToolsOnly-Windows-x64.zip";
  auto find=[&](const std::string& exact){
    std::pair<const Json*,std::size_t> found{};
    for(const auto& item:assets){
      if(!item.is_object())continue;
      const auto it=item.find("name");
      if(it!=item.end()&&it->is_string()&&*it==exact){found.first=&item;++found.second;}
    }
    return found;
  };
  auto found=find(modern);
  if(!found.second)found=find(legacy);
  if(found.second!=1||!found.first)return false;
  const auto& a=*found.first;
  const auto status=a.find("state"),size=a.find("size"),digest=a.find("digest"),download=a.find("browser_download_url");
  if(status==a.end()||*status!="uploaded"||size==a.end()||!size->is_number_unsigned()||
     digest==a.end()||!digest->is_string()||download==a.end()||!download->is_string())return false;
  const auto n=size->get<std::uint64_t>();
  const auto url=std::string(prefix)+std::string(repo)+"/releases/download/"+std::string(remote_tag)+"/"+
     a.at("name").get_ref<const std::string&>();
  return n&&n<=134217728u&&DigestSyntax(digest->get_ref<const std::string&>())&&*download==url;
}
inline Decision Evaluate(int status, std::string_view body, std::string_view build = kBuild) {
  const auto current = Parse(build);
  if (status != 200 || !current || !SessionCode(build) || body.size() > 512*1024) return Decision::Unavailable;
  const auto releases = Json::parse(body,nullptr,false);
  if (!releases.is_array() || releases.size()>20) return Decision::Unavailable;
  bool has_exact_release=false;
  for (const auto& release : releases) {
    if (!release.is_object())continue;
    const auto draft=release.find("draft"),pre=release.find("prerelease"),
      name=release.find("tag_name"),assets=release.find("assets");
    if (draft==release.end()||!draft->is_boolean()||draft->get<bool>()||
        pre==release.end()||!pre->is_boolean()||name==release.end()||!name->is_string()||
        assets==release.end()||!assets->is_array())continue;
    const auto& tag=name->get_ref<const std::string&>();
    const auto version=tag.starts_with('v') ? Parse(tag) : std::nullopt;
    if (!version) continue;
    const bool remote_stable=version->second&&!pre->get<bool>();
    if ((current->second&&!remote_stable) ||
        !IsPublishedWindowsPackage(*assets,tag,version->first)) continue;
    if (version->first == current->first && remote_stable == current->second) has_exact_release=true;
    // A published stable package supersedes its beta even at the same
    // X.Y.Z. A numeric tag marked prerelease never masquerades as stable.
    if (version->first > current->first ||
        (version->first == current->first && remote_stable && !current->second))
      return Decision::Update;
  }
  return has_exact_release ? Decision::Allow : Decision::Unavailable;
}
// Reserve one wire context regardless of guest/context input, without
// touching any other behavior or coercing unknown fields into stock zeroes.
inline std::optional<uint32_t> ReadContextU32(const Json& node) {
  if (node.is_number_unsigned()) {
    const auto v=node.get<uint64_t>();
    if (v<=UINT32_MAX) return static_cast<uint32_t>(v);
  } else if (node.is_number_integer()) {
    const auto v=node.get<int64_t>();
    if (v>=0 && v<=UINT32_MAX) return static_cast<uint32_t>(v);
  }
  return {};
}
inline Json PublishContexts(const Json& contexts, std::string_view build=kBuild) {
  Json out=Json::array();
  if (contexts.is_array()) for(const auto& c:contexts) {
    if(!c.is_object()||!c.contains("id")||c["id"]==kContext)continue;
    out.push_back(c);
  }
  if(const auto code=SessionCode(build))out.push_back({{"id",kContext},{"value",*code}});
  return out;
}
inline std::optional<std::pair<uint32_t,uint32_t>> GuestContext(const Json& c) {
  if(!c.is_object()||!c.contains("id")||!c.contains("value"))return {};
  const auto id=ReadContextU32(c["id"]);
  const auto value=ReadContextU32(c["value"]);
  if(!id||!value||*id==kContext)return {};
  return std::pair{*id,*value};
}
inline bool IsOnlineCreate(uint32_t flags, const uint8_t* info) {
  return (!(flags&1) && info && (info[0]&0xF0)==0x80) ||
      (flags&8) || (flags&0x22)==0x22;
}
inline bool Compatible(const Json& session, std::string_view title, std::string_view build=kBuild) {
  const auto code=SessionCode(build);
  if(!code)return false;
  if (!session.is_object() || !session.contains("title_id") || !session["title_id"].is_string() ||
      !session.contains("contexts") || !session["contexts"].is_array()) return false;
  const auto& remote_title = session["title_id"].get_ref<const std::string&>();
  constexpr auto canonical=[](char c)->char {
    if(c>='0'&&c<='9') return c;
    if(c>='A'&&c<='F') return c;
    if(c>='a'&&c<='f') return char(c-('a'-'A'));
    return 0;
  };
  if(remote_title.size()!=8 || title.size()!=8) return false;
  for(size_t i=0;i<8;++i) {
    const auto c=canonical(remote_title[i]);
    if(!c||c!=canonical(title[i])) return false;
  }
  bool matched=false;
  for (const auto& context : session["contexts"]) {
    if (!context.is_object() || !context.contains("id") || context["id"] != kContext) continue;
    const auto& id=context["id"];
    if (!id.is_number_integer() || matched || !context.contains("value")) return false;
    const auto& wire=context["value"];
    const auto value=ReadContextU32(wire);
    if (!value || *value!=*code) return false;
    matched=true;
  }
  return matched;
}
void CheckAtBoot();
Decision CheckForOnlinePlay();
void SetNotice(Decision decision);
const char* TakeNotice(bool home_ready);
// True when this is a standalone install and a newer release is known.
bool CanUpdateAndRestart();
// Starts the updater in its own window. The caller then closes the game.
bool StartUpdateAndRestart();
}

