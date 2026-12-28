#pragma once
#include "native_car_badge_roles.h"
#include "full_auto_prompt_renderer_bridge.h"
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string_view>
#include <type_traits>

namespace full_auto::menu {
inline constexpr unsigned kPromptCarRoles=5;
inline constexpr unsigned kPromptCaptionBytes=28;
enum class BadgeWireKind : std::uint8_t { original, authored_art, binding_text };
struct NativePromptCarRoleV2 {
 std::uint32_t role;
 std::uint16_t authored_id;
 BadgeWireKind kind;
 std::uint8_t caption_bytes;
 std::array<char,kPromptCaptionBytes> caption{};
};
struct NativePromptCarSelectionV2 {
 std::uint32_t size{sizeof(NativePromptCarSelectionV2)},abi{2};
 NativePromptSelectionV1 base;
 std::uint64_t typed_car_draw_generation{};
 std::uint64_t authorized_catalog_revision{};
 std::array<NativePromptCarRoleV2,kPromptCarRoles> roles{};
};
static_assert(sizeof(NativePromptCarRoleV2)==36);
static_assert(sizeof(NativePromptCarSelectionV2)==296);
static_assert(std::is_trivially_copyable_v<NativePromptCarSelectionV2>);

inline constexpr std::array<std::string_view,16> kPinnedCarArt{{
 "playstation_button_color_cross","playstation_button_color_circle","playstation_button_color_square",
 "playstation_trigger_r1","playstation_trigger_l1",
 "switch_button_a","switch_button_b","switch_button_x","switch_button_y","switch_button_l","switch_button_r",
 "steam_controller_button_a","steam_controller_button_b","steam_controller_button_x",
 "steam_controller_right_bumper","steam_controller_left_bumper"}};

inline std::optional<NativePromptCarSelectionV2> BuildCarBadgeIntent(
 NativePromptSelectionV1 base, BadgeFamily family, const std::array<NativeFaceLabel,4>& faces,
 const CarPromptBindingRevision* keys,std::uint64_t car_generation,std::uint64_t catalog_revision) {
 if(base.size!=sizeof(base)||base.abi!=1||base.flags!=kVerifiedPromptEvent||!base.sequence||
    !base.title||!base.scene||!base.window||!base.presenter||!base.viewport||!base.bindings||!base.focus||
    !car_generation||!catalog_revision)return {};
 if(family==BadgeFamily::keyboard&&(!keys||!keys->Generation()||keys->Generation()!=base.bindings))return {};
 const auto expected=family==BadgeFamily::playstation?PromptDeviceFamily::playstation:
                     family==BadgeFamily::nintendo?PromptDeviceFamily::nintendo:
                     family==BadgeFamily::steam?PromptDeviceFamily::steam:
                     family==BadgeFamily::keyboard?PromptDeviceFamily::keyboard:PromptDeviceFamily::stock;
 if(expected==PromptDeviceFamily::stock||static_cast<std::uint32_t>(expected)!=base.family||
    (family==BadgeFamily::keyboard)==bool(base.selected_device))return {};
 NativePromptCarSelectionV2 out{};
 out.base=base;out.typed_car_draw_generation=car_generation;out.authorized_catalog_revision=catalog_revision;
 for(unsigned i=0;i<out.roles.size();++i){
  auto& row=out.roles[i];row.role=i;
  const auto art=CarNativeBadge(family,static_cast<CarPromptRole>(i),faces,keys);
  if(!art.authored_png.empty()){
   for(unsigned j=0;j<kPinnedCarArt.size();++j)if(kPinnedCarArt[j]==art.authored_png){
    row.kind=BadgeWireKind::authored_art;row.authored_id=std::uint16_t(j+1);break;
   }
  }else if(!art.binding_caption.empty()&&art.binding_caption.size()<row.caption.size()){
   bool safe=true;
   for(const char c:art.binding_caption)
    safe&=(c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c==' '||c=='/'||c=='-'||c=='+';
   if(!safe)continue;
   row.kind=BadgeWireKind::binding_text;row.caption_bytes=static_cast<std::uint8_t>(art.binding_caption.size());
   std::memcpy(row.caption.data(),art.binding_caption.data(),row.caption_bytes);
  }
 }
 return out;
}

inline std::optional<NativePromptCarRoleV2> SelectCarBadge(
 const NativePromptCarSelectionV2& wire,const NativePromptRenderScope& draw,
 std::uint64_t typed_car_draw,std::uint64_t expected_catalog,std::uint64_t owner,CarPromptRole role) {
 const auto index=static_cast<unsigned>(role);
 if(wire.size!=sizeof(wire)||wire.abi!=2||!(typed_car_draw&&typed_car_draw==wire.typed_car_draw_generation)||
    !expected_catalog||wire.authorized_catalog_revision!=expected_catalog||!wire.base.sequence||
    wire.base.flags!=kVerifiedPromptEvent||!MatchPromptScope(wire.base,draw)||index>=wire.roles.size())return {};
 const auto family=static_cast<PromptDeviceFamily>(wire.base.family);
 if(family!=PromptDeviceFamily::playstation&&family!=PromptDeviceFamily::nintendo&&
    family!=PromptDeviceFamily::steam&&family!=PromptDeviceFamily::keyboard)return {};
 if(family==PromptDeviceFamily::keyboard?(wire.base.selected_device||owner):(!owner||wire.base.selected_device!=owner))return {};
 auto v=wire.roles[index];
 if(v.role!=index||v.caption_bytes>=v.caption.size())return {};
 if(v.kind==BadgeWireKind::authored_art&&family!=PromptDeviceFamily::keyboard&&
    v.authored_id&&v.authored_id<=kPinnedCarArt.size()&&!v.caption_bytes){
   const auto n=kPinnedCarArt[v.authored_id-1];
   if(family==PromptDeviceFamily::playstation&&!n.starts_with("playstation_"))return {};
   if(family==PromptDeviceFamily::nintendo&&!n.starts_with("switch_"))return {};
   if(family==PromptDeviceFamily::steam&&!n.starts_with("steam_"))return {};
   // Reject same-family but wrong fixed button. A Switch face's true label is
   // supplied by the verified pad; L/R roles still must match their own art.
   const auto actual=CarNativeBadge(
       family==PromptDeviceFamily::playstation?BadgeFamily::playstation:
       family==PromptDeviceFamily::steam?BadgeFamily::steam:BadgeFamily::nintendo,role,{},nullptr);
   if(!actual.authored_png.empty()&&actual.authored_png!=n)return {};
   if(family==PromptDeviceFamily::nintendo&&index<3&&(n=="switch_button_l"||n=="switch_button_r"))return {};
   return v;
 }
 if(v.kind==BadgeWireKind::binding_text&&family==PromptDeviceFamily::keyboard&&
    !v.authored_id&&v.caption_bytes&&v.caption[v.caption_bytes]==0){
   for(unsigned i=0;i<v.caption_bytes;++i) {
      const char c=v.caption[i];
      if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c==' '||c=='/'||c=='-'||c=='+'))return {};
   }
   return v;
 }
 return {};
}
}

