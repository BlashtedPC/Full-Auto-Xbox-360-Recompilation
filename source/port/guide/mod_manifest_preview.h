#pragma once
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
namespace full_auto::mods {
using Json=nlohmann::json;
inline constexpr std::size_t kMaximumManifest=8*1024;
inline constexpr std::string_view kTitleId="534507D5";
enum class Kind { license_plate,decal,nameplate,paint_job };
struct ManifestPreview {std::string id,label,file_name;Kind kind{};friend bool operator==(const ManifestPreview&,const ManifestPreview&)=default;};
inline bool SafeId(std::string_view id) {
  if(id.empty()||id.size()>48||id.front()=='-'||id.back()=='-'||
     id.starts_with("prestige-")||id.starts_with("master-")||id.starts_with("founders-")||
     id.starts_with("weekend-")||id.starts_with("streak-")||id.starts_with("holiday-"))return false;
  for(auto ch:id)if(!((ch>='a'&&ch<='z')||(ch>='0'&&ch<='9')||ch=='-'))return false;
  return true;
}
inline bool SafeLabel(std::string_view label) {
  if(label.empty()||label.size()>80||label.front()==' '||label.back()==' ')return false;
  // This small v1 profile uses readable ASCII label text, no hidden controls
  // or custom markup; names are printed as data rather than formats.
  for(unsigned char c:label)if(c<32||c>126||c=='<'||c=='>'||c=='%'||c=='#')return false;
  return true;
}
inline bool PlainPng(std::string_view name){
  if(!name.ends_with(".png")||name.size()>52)return false;
  name.remove_suffix(4);
  if(!SafeId(name))return false;
  if(name=="con"||name=="prn"||name=="nul"||name=="aux"||
     name=="clock"||((name.starts_with("com")||name.starts_with("lpt"))&&
                      name.size()==4&&name.back()>='0'&&name.back()<='9'))return false;
  return true;
}
inline std::optional<ManifestPreview> ReadManifest(std::string_view bytes){
  if(bytes.empty()||bytes.size()>kMaximumManifest)return {};
  unsigned depth=0;
  bool malformed=false;
  Json::parser_callback_t check=[&](int nesting,Json::parse_event_t event,Json& value){
    if(nesting>2)malformed=true;
    if(event==Json::parse_event_t::key){
      if(nesting!=1||!value.is_string())malformed=true;
      const auto key=value.get_ref<const std::string&>();
      unsigned bit=0;
      if(key=="schema")bit=1;else if(key=="title")bit=2;else if(key=="update")bit=4;
      else if(key=="id")bit=8;else if(key=="name")bit=16;else if(key=="kind")bit=32;else if(key=="preview")bit=64;
      if(!bit||(depth&bit))malformed=true;
      depth|=bit;
    }
    return true;
  };
  auto j=Json::parse(bytes,check,false);
  if(malformed||depth!=127||!j.is_object()||j.size()!=7||!j["schema"].is_number_unsigned()||
     j["schema"]!=1||!j["title"].is_string()||j["title"].get_ref<const std::string&>()!=kTitleId||!j["update"].is_number_unsigned()||j["update"]!=1)return {};
  for(auto* key:{"id","name","kind","preview"})if(!j[key].is_string())return {};
  const auto& id=j["id"].get_ref<const std::string&>();
  const auto& name=j["name"].get_ref<const std::string&>();
  const auto& kind=j["kind"].get_ref<const std::string&>();
  const auto& preview=j["preview"].get_ref<const std::string&>();
  if(!SafeId(id)||!SafeLabel(name)||!PlainPng(preview))return {};
  const std::optional<Kind> k=kind=="decal"?Kind::decal:kind=="paint_job"?Kind::paint_job:
    kind=="nameplate"?Kind::nameplate:kind=="license_plate"?Kind::license_plate:std::optional<Kind>{};
  if(!k)return {};
  return ManifestPreview{id,name,preview,*k};
}
}
