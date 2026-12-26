#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
#include <charconv>
#include <algorithm>
#include <nlohmann/json.hpp>

namespace full_auto::lobby_directory {
using nlohmann::json;
inline constexpr std::string_view kTitle="534507D5";
inline constexpr std::size_t kMaxReply=2u*1024u*1024u,kMaxEntries=8192u;
struct Entry {
  std::string id,host;
  std::uint64_t host_xuid{};
  std::optional<std::uint32_t> players;
  bool ranked{},in_progress{};
};
struct Snapshot {
  std::size_t active{};
  std::vector<Entry> list;
};
inline std::optional<std::uint64_t> Hex16(std::string_view s){
  if(s.size()!=16)return {};
  std::uint64_t value{};
  const auto result=std::from_chars(s.data(),s.data()+s.size(),value,16);
  if(result.ec!=std::errc{}||result.ptr!=s.data()+s.size()||!value)return {};
  return value;
}
inline std::optional<std::uint32_t> Uint32(const json& item) noexcept {
  if(item.is_number_unsigned()) {
    const auto v=item.get<std::uint64_t>();
    return v<=UINT32_MAX ? std::optional(static_cast<std::uint32_t>(v)) : std::nullopt;
  }
  if(item.is_number_integer()) {
    const auto v=item.get<std::int64_t>();
    return v>=0&&v<=UINT32_MAX ? std::optional(static_cast<std::uint32_t>(v)) : std::nullopt;
  }
  return {};
}
inline bool ExactOrScopedTitle(const json& row) {
  if(!row.is_object())return false;
  const auto t=row.find("title_id");
  if(t==row.end())return true; // server queried for precisely this title
  if(t->is_string()) {
    const auto& s=t->get_ref<const std::string&>();
    return s.size()==8&&std::equal(s.begin(),s.end(),kTitle.begin(),[](char a,char b){
      const auto upper=a>='a'&&a<='f'?static_cast<char>(a-'a'+'A'):a;
      return upper==b;
    });
  }
  return Uint32(*t)==0x534507D5u;
}
inline std::string_view String(const json& row,const char* name) {
  const auto f=row.find(name);
  return f!=row.end()&&f->is_string() ? f->get_ref<const std::string&>() : std::string_view{};
}
inline std::optional<std::uint32_t> Players(const json& row) {
  const auto a=row.find("filled_public"),b=row.find("filled_private");
  if(a==row.end()||b==row.end())return {};
  const auto pub=Uint32(*a),priv=Uint32(*b);
  if(!pub||!priv||*priv>UINT32_MAX-*pub)return {};
  return *pub+*priv;
}
inline std::optional<Snapshot> ParseScopedResponse(std::string_view body) {
  if(body.empty()||body.size()>kMaxReply)return {};
  struct DirectoryTooDeep {};
  try {
    const json root=json::parse(body.begin(),body.end(),[](int depth,json::parse_event_t,json&) {
      if(depth>24)throw DirectoryTooDeep{};
      return true;
    });
    if(!root.is_object())return {};
    const auto rows=root.find("sessions");
    if(rows==root.end()||!rows->is_array()||rows->size()>kMaxEntries)return {};
    Snapshot result;
    std::unordered_set<std::uint64_t> matches,listed;
    for(const auto& row:*rows) {
      if(!ExactOrScopedTitle(row))continue;
      const auto full=String(row,"info");
      const auto native=Hex16(full.substr(0,16));
      const auto session=Hex16(String(row,"session_id"));
      const auto legacy=Hex16(String(row,"id"));
      const auto identity=native.value_or(session.value_or(legacy.value_or(0)));
      if(!identity)continue;
      matches.insert(identity);
      const auto host=row.find("host");
      if(!native||host==row.end()||!host->is_object()||!listed.insert(*native).second)continue;
      const auto flags=row.find("flags"),active=row.find("in_progress");
      const auto name=String(*host,"gamertag");
      result.list.push_back({std::string(full.substr(0,16)),name.size()<=80?std::string(name):std::string{},
        Hex16(String(*host,"xuid")).value_or(0),Players(row),
        flags!=row.end()&&(Uint32(*flags).value_or(0)&0x10u)!=0,
        active!=row.end()&&active->is_boolean()&&active->get<bool>()});
    }
    result.active=matches.size();
    return result;
  } catch(const DirectoryTooDeep&) {return {};}
    catch(const json::exception&) {return {};}
}
}
