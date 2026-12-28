#pragma once
#include "native_footer_scene_policy.h"
#include "native_car_badge_wire.h"
namespace full_auto::menu {
// Proposed private adapter. Keep old V2 fields/exports stable until both hosts
// deliberately select this ABI. Rendering requires independent current scope.
struct NativeFooterSelectionV3 {
  std::uint32_t size{sizeof(NativeFooterSelectionV3)}, abi{3};
  std::uint32_t page{}, authorized_roles{};
  std::uint64_t scene_epoch{};
  NativePromptCarSelectionV2 artwork{};
};
static_assert(sizeof(NativeFooterSelectionV3)==320);
static_assert(std::is_trivially_copyable_v<NativeFooterSelectionV3>);
inline std::optional<NativeFooterSelectionV3> TrackParentHintWireFromObservedSelection(
    const NativePromptCarSelectionV2& verified) {
  if(!IsTrackParentHintScene(verified.base.scene)||!verified.base.focus||
     verified.typed_car_draw_generation!=verified.base.scene)return {};
  NativeFooterSelectionV3 wire{};
  wire.page=static_cast<unsigned>(NativeFooterPage::track_parent_hint);
  wire.authorized_roles=4;wire.scene_epoch=verified.base.focus;
  wire.artwork=verified;
  for(unsigned i=0;i<wire.artwork.roles.size();++i)if(i!=2){
     wire.artwork.roles[i]={};wire.artwork.roles[i].role=i;
  }
  return wire;
}
inline std::optional<NativeFooterSelectionV3> TrackFooterWireFromObservedSelection(
    const NativePromptCarSelectionV2& verified) {
  if(!IsTrackFooterScene(verified.base.scene)||!verified.base.focus||
     verified.typed_car_draw_generation!=verified.base.scene)return {};
  NativeFooterSelectionV3 wire{};
  wire.page=static_cast<unsigned>(NativeFooterPage::track_setup);
  wire.authorized_roles=7;wire.scene_epoch=verified.base.focus;
  wire.artwork=verified;
  for(unsigned i=3;i<wire.artwork.roles.size();++i){
     wire.artwork.roles[i]={};wire.artwork.roles[i].role=i;
  }
  return wire;
}
inline std::optional<NativeFooterSelectionV3> LoadoutFooterWireFromObservedSelection(
    const NativePromptCarSelectionV2& verified) {
  if(!IsLoadoutFooterScene(verified.base.scene)||!verified.base.focus||
     verified.typed_car_draw_generation!=verified.base.scene)return {};
  NativeFooterSelectionV3 wire{};
  wire.page=static_cast<unsigned>(NativeFooterPage::loadout);
  wire.authorized_roles=ScopedNativeFooterMask(verified.base.scene);wire.scene_epoch=verified.base.focus;
  wire.artwork=verified;
  for(unsigned i=0;i<wire.artwork.roles.size();++i)if(!(wire.authorized_roles&(1u<<i))){
     wire.artwork.roles[i]={};wire.artwork.roles[i].role=i;
  }
  return wire;
}
inline std::optional<NativeFooterSelectionV3> PauseSettingsFooterWireFromObservedSelection(
    const NativePromptCarSelectionV2& verified) {
  if(!IsPauseSettingsFooterScene(verified.base.scene)||!verified.base.focus||
     verified.typed_car_draw_generation!=verified.base.scene)return {};
  NativeFooterSelectionV3 wire{};
  wire.page=static_cast<unsigned>(NativeFooterPage::pause_settings);
  wire.authorized_roles=3;wire.scene_epoch=verified.base.focus;
  wire.artwork=verified;
  for(unsigned i=2;i<wire.artwork.roles.size();++i){
     wire.artwork.roles[i]={};wire.artwork.roles[i].role=i;
  }
  return wire;
}
inline std::optional<NativeFooterSelectionV3> ArcadeBackFooterWireFromObservedSelection(
    const NativePromptCarSelectionV2& verified) {
  const auto scene=verified.base.scene;
  if((!IsArcadeBackFooterScene(scene)&&!IsArcadeAcceptBackFooterScene(scene))||!verified.base.focus||
     verified.typed_car_draw_generation!=verified.base.scene)return {};
  NativeFooterSelectionV3 wire{};
  wire.page=static_cast<unsigned>(NativeFooterPage::arcade_back);
  wire.authorized_roles=ScopedNativeFooterMask(scene);wire.scene_epoch=verified.base.focus;
  wire.artwork=verified;
  for(unsigned i=0;i<wire.artwork.roles.size();++i)if(!(wire.authorized_roles&(1u<<i))){
     wire.artwork.roles[i]={};wire.artwork.roles[i].role=i;
  }
  return wire;
}
inline std::optional<NativeFooterSelectionV3> PauseMainSelectFooterWireFromObservedSelection(
    const NativePromptCarSelectionV2& verified) {
  if(!IsPauseMainSelectFooterScene(verified.base.scene)||!verified.base.focus||
     verified.typed_car_draw_generation!=verified.base.scene)return {};
  NativeFooterSelectionV3 wire{};
  wire.page=static_cast<unsigned>(NativeFooterPage::pause_main_select);
  wire.authorized_roles=1;wire.scene_epoch=verified.base.focus;wire.artwork=verified;
  for(unsigned i=1;i<wire.artwork.roles.size();++i){
    wire.artwork.roles[i]={};wire.artwork.roles[i].role=i;
  }
  return wire;
}
inline std::optional<NativeFooterSelectionV3> HomeFooterWireFromObservedSelection(
    const NativePromptCarSelectionV2& verified) {
  const auto scene=verified.base.scene;
  if(!IsHomeFooterScene(scene)||!verified.base.focus||
     verified.typed_car_draw_generation!=scene)return {};
  NativeFooterSelectionV3 wire{};
  wire.page=static_cast<unsigned>(NativeFooterPage::home);
  wire.authorized_roles=9u;wire.scene_epoch=verified.base.focus;wire.artwork=verified;
  for(unsigned i=0;i<wire.artwork.roles.size();++i)if(!(9u&(1u<<i))){
    wire.artwork.roles[i]={};wire.artwork.roles[i].role=i;
  }
  return wire;
}
inline std::optional<NativeFooterSelectionV3> MakeNativeFooterWire(
    NativePromptSelectionV1 base, const NativeFooterLease& lease,
    BadgeFamily family, const std::array<NativeFaceLabel,4>& faces,
    const CarPromptBindingRevision* keys,std::uint64_t catalog) {
  if (base.scene!=lease.scene_key||!lease.epoch||
      !NativeFooterAuthorizes(lease,lease,0)) return {};
  const unsigned exact=lease.page==NativeFooterPage::car_select?31u:7u;
  if(lease.roles!=exact||(lease.scene_key&3u)!=static_cast<unsigned>(lease.page))return {};
  if(auto art=BuildCarBadgeIntent(base,family,faces,keys,lease.scene_key,catalog)){
    for (unsigned i=0;i<art->roles.size();++i) if(!(exact&(1u<<i))){
       art->roles[i]={};art->roles[i].role=i;
    }
    NativeFooterSelectionV3 wire{};
    wire.page=static_cast<unsigned>(lease.page);wire.authorized_roles=exact;
    wire.scene_epoch=lease.epoch;wire.artwork=*art;return wire;
  }
  return {};
}
inline std::optional<NativePromptCarRoleV2> SelectNativeFooterWire(
    const NativeFooterSelectionV3& wire,const NativeFooterLease& rendered,
    const NativePromptRenderScope& draw,std::uint64_t catalog,
    std::uint64_t selected_device,unsigned role) {
  if(wire.size!=sizeof(wire)||wire.abi!=3||wire.page!=static_cast<unsigned>(rendered.page)||
      wire.authorized_roles!=rendered.roles||wire.scene_epoch!=rendered.epoch||
      !rendered.epoch||draw.input.scene!=rendered.scene_key||
      (rendered.scene_key&3u)!=wire.page||
      !NativeFooterAuthorizes(rendered,rendered,role))return {};
  return SelectCarBadge(wire.artwork,draw,rendered.scene_key,catalog,
                       selected_device,static_cast<CarPromptRole>(role));
}
}
