#include "opening_skip_gate.h"
#include "port_inputs/FullAuto-MenuReadiness/track-slider-scope/track-slider-mouse-lane.h"
#include "track-arrow-pulse-press.h"
#include "car-footer-scope/loadout-footer-pointer-fence.h"
#include "generated/default/full_auto_pch.h"
#include "native_mouse.h"
#include "native_footer_scene_policy.h"
#include "home_footer_observer.h"
#include "pause_stock_rows.h"
#include "pause_stock_draw.h"
#include "pause_stock_selection.h"
#include "pause_resume_gesture.h"
#include "pause_settings_click_route.h"
#include "pause_settings_slots.h"
#include "pause_audio_registry.h"
#include "pause_settings_row_navigator.h"
#include "pause_audio_adjacent_click.h"
#include "car-footer-scope/car-footer-gesture.h"
#include "car-footer-scope/car-footer-ownership.h"
#include "track-setup-route-fence/track-setup-parent-route.h"
#include "setup_stock_focus_reader.h"
#include <rex/xam/input.h>
#include "mouse_gesture.h"
#include "arcade-back-gesture.h"
#include "arcade-render-ownership.h"
#include "arcade-projection-set.h"
#include <cstring>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <mutex>
#include <optional>
#include <utility>

#include <rex/platform/native_window.h>
#include <rex/ui/ui_system.h>
#include <rex/ui/ui_event.h>
#include <rex/kernel/title_runtime.h>

#include "guest_bridge.h"

#ifdef _WIN32
#include <windows.h>
#endif

DECLARE_REX_FUNC(sub_820F8F78);
DECLARE_REX_FUNC(sub_820EB1A8);
DECLARE_REX_FUNC(sub_820FDE28);
DECLARE_REX_FUNC(sub_82386320);

void FullAutoAchievementPointerInvalidate();
bool FullAutoAchievementPointerEdge(bool down,float x,float y,bool blocked);

namespace {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
using Point = std::array<float, 2>;
using Quad = std::array<Point, 4>;
void SetupSliderObserve(unsigned draw,unsigned camera,unsigned adjustment,float alpha);
bool SetupSliderEdge(bool down,bool blocked,std::optional<Point> point);
bool SetupSliderOwnsRelease();
void SetupSliderMotion(bool blocked,std::optional<Point> point);
bool SetupSliderDrain(PPCContext& c,void* output,bool empty);
void SetupSliderInvalidate();

using Matrix = std::array<float, 16>;

struct Card {
  uint32_t field = 0;
  uint32_t handle = 0;
  uint32_t element = 0;
  Quad quad{};
  Quad parent_quad{};
  Clock::time_point stamp{};
  unsigned stable = 0;
};

struct Hit {
  unsigned slot;
  Point point;
  uint32_t handle;
  Clock::time_point stamp;
};

std::mutex mouse_mutex;
std::array<Card, 5> cards;
full_auto::menu::PauseRows stock_pause_rows;
using PausePointerAction=full_auto::menu::PauseRows::Action;
struct PausePointerVisual {
  PausePointerAction action;
  full_auto::menu::PauseDraw draw;
  uint32_t leaf{};
};
std::array<PausePointerVisual,2> stock_pause_pointer_visuals{
  PausePointerVisual{PausePointerAction::resume,{},0},
  PausePointerVisual{PausePointerAction::settings,{},0},
};
void InvalidatePausePointerVisuals() {
  for(auto& item:stock_pause_pointer_visuals){item.draw.Invalidate();item.leaf=0;}
}
uint32_t stock_pause_receiver=0;
using full_auto::menu::SelectedResume;
using full_auto::menu::ResumePoint;
std::optional<SelectedResume> selected_resume;
full_auto::menu::ResumeGesture resume_gesture;
struct SettingsBackProof {uint32_t receiver{},root{},tid{},viewport{};uint64_t epoch{};};
SettingsBackProof settings_back_owner;
std::array<uint32_t,11> settings_back_bindings{};
struct SettingsBackVisual {uint32_t leaf{};full_auto::menu::PauseDraw draw;};
std::array<SettingsBackVisual,2> settings_back_visuals{};
std::array<SettingsBackVisual,2> settings_select_visuals{};
std::optional<SelectedResume> settings_select_hit;
full_auto::menu::ResumeGesture settings_select_gesture;

std::optional<SelectedResume> settings_back_hit;
full_auto::menu::ResumeGesture settings_back_gesture;
bool SettingsBackEnabled(){
#ifdef _WIN32
 return true;
#else
 return false;
#endif
}
void InvalidateSettingsBack() {
 settings_back_owner={};settings_back_bindings={};settings_back_visuals={};settings_back_hit.reset();settings_back_gesture.Cancel();
  settings_select_visuals={};settings_select_hit.reset();settings_select_gesture.Cancel();
}
using full_auto::menu::AudioSetting;
using full_auto::menu::AudioMenuOwner;
using full_auto::menu::AudioFrame;
full_auto::menu::PauseAudioRegistry pause_audio_rows;
full_auto::qa::NativeSliderDrag pause_audio_drag;
struct PauseAudioVisual {uint32_t bound{},leaf{};uint64_t at{};std::array<float,4> rect{};};
std::array<PauseAudioVisual,2> pause_audio_visuals{};
AudioMenuOwner pause_audio_owner{};
std::optional<AudioFrame> pause_audio_snapshot;
bool pause_audio_captured=false;
full_auto::menu::AdjacentAudioClick adjacent_audio_click;
std::optional<full_auto::menu::AdjacentAudioPick> adjacent_audio_snapshot;
bool pause_settings_blank_captured=false;
std::atomic<std::uint64_t> last_exact_in_race_menu_paint{0};
struct DirtyChoicePaint {uint32_t child{},leaf{};full_auto::menu::PauseDraw draw;};
struct DirtySettingsScope {
  uint32_t settings{},modal{},root{},tid{};
  uint64_t generation{},viewport{},sequence{};
};
DirtySettingsScope dirty_settings_scope{};
uint64_t dirty_settings_sequence{};
std::array<DirtyChoicePaint,2> dirty_choice_paints{};
std::array<std::optional<SelectedResume>,2> dirty_choice_hit{};
std::array<full_auto::menu::ResumeGesture,2> dirty_choice_gesture{};
int dirty_pointer_owner=-1;
bool dirty_pointer_output_pending=false;
bool dirty_modal_dispatched=false;
void InvalidateDirtySettings(){
 dirty_settings_scope={};dirty_choice_paints={};dirty_choice_hit={};dirty_modal_dispatched=false;
 dirty_pointer_output_pending=false;
 for(auto& gesture:dirty_choice_gesture)gesture.Cancel();
}
bool PauseAudioEnabled(){
#ifdef _WIN32
 return true;
#else
 return false;
#endif
}
void InvalidatePauseAudio(){
 adjacent_audio_snapshot.reset();adjacent_audio_click.Cancel();
 pause_audio_rows.Invalidate();pause_audio_owner={};pause_audio_visuals={};pause_audio_snapshot.reset();pause_audio_drag.Cancel();
}
using full_auto::menu::PauseFocusOwner;
using full_auto::menu::PauseFocusRow;
using full_auto::menu::PauseStockStep;
struct DistantSettings {
  SelectedResume target;
  PauseFocusOwner owner;
  PauseFocusRow focus;
};
std::optional<DistantSettings> reachable_settings;
full_auto::menu::ResumeGesture settings_click_capture;
full_auto::menu::PauseSettingsClickRoute settings_click_route;
void CancelDistantSettings() {
  reachable_settings.reset();
  settings_click_capture.Cancel();
  settings_click_route.Cancel();
}
uint64_t ResumeMs() {
  return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
      Clock::now().time_since_epoch()).count());
}
thread_local uint32_t stock_opacity_element=0;
thread_local double stock_opacity=0;

uint32_t owner = 0;
std::atomic<bool> enabled{false};
std::atomic<bool> native_mouse_activity{false};
bool permitted = false;
thread_local uint32_t drawn_element = 0;
thread_local uint32_t drawn_camera = 0;
bool ready = false;
bool swallowed = false;
bool require_release = false;
std::optional<Hit> press;
std::optional<Hit> steam_press;
uint32_t steam_scene{};
unsigned long long steam_native_epoch=1;
std::optional<Hit> pending;

uint32_t Word(uint32_t address, uint32_t offset = 0) {
  if (address == 0 || address > UINT32_MAX - offset - 3) return 0;
  const auto* p = full_auto::GuestAddress(address + offset, 4);
  return p ? uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3] : 0;
}

uint32_t RegistryObject(uint32_t handle) {
  const uint32_t index = handle & 0xffff;
  const uint32_t table = Word(0x8270F0F8);
  const uint64_t entry = uint64_t(table) + 12ull * index;
  if (!handle || !table || index >= Word(0x8270F0F8, 8) || entry > UINT32_MAX - 11) return 0;
  const auto signature = Word(static_cast<uint32_t>(entry));
  if (!(signature & 1) || (signature >> 16) != (handle >> 16)) return 0;
  return Word(static_cast<uint32_t>(entry), 4);
}

uint32_t ResolveElement(uint32_t handle) {
  const uint32_t base_class = Word(0x8270F080);
  if (!base_class) return 0;
  uint32_t object = RegistryObject(handle);
  for (unsigned depth = 0; object && depth < 16; ++depth) {
    if (Word(object, 20) == base_class) return Word(RegistryObject(Word(object)), 28);
    object = Word(object, 4);
  }
  return 0;
}

float Float(uint32_t address, uint32_t offset) {
  return std::bit_cast<float>(Word(address, offset));
}

Matrix ReadMatrix(uint32_t base, uint32_t offset, bool transpose = false) {
  Matrix result{};
  for (unsigned i = 0; i < 16; ++i) {
    result[i] = Float(base, offset + 4 * (transpose ? (i % 4) * 4 + i / 4 : i));
  }
  return result;
}

Matrix Multiply(const Matrix& left, const Matrix& right) {
  Matrix result{};
  for (unsigned i = 0; i < 4; ++i) {
    for (unsigned j = 0; j < 4; ++j) {
      for (unsigned k = 0; k < 4; ++k) result[4 * i + j] += left[4 * i + k] * right[4 * k + j];
    }
  }
  return result;
}

float Cross(Point a, Point b, Point p) {
  return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]);
}

bool Inside(const Quad& quad, Point point, float inset) {
  const float orientation = Cross(quad[0], quad[1], quad[2]) > 0 ? 1.0f : -1.0f;
  for (unsigned i = 0; i < 4; ++i) {
    const auto& a = quad[i];
    const auto& b = quad[(i + 1) % 4];
    const float edge = std::hypot(b[0] - a[0], b[1] - a[1]);
    if (edge < 0.001f || orientation * Cross(a, b, point) <= inset * edge) return false;
  }
  return true;
}

std::optional<Quad> ProjectCard(uint32_t element, uint32_t context, uint32_t adjustment) {
  const uint32_t device = Word(context);
  const float w = Float(element, 12);
  const float h = Float(element, 16);
  if (!(w > 0 && w < 8192 && h > 0 && h < 8192) || !device ||
      !full_auto::GuestAddress(element, 224) ||
      !full_auto::GuestAddress(context, 132) ||
      !full_auto::GuestAddress(adjustment, 64) ||
      !full_auto::GuestAddress(device, 12832)) return {};
  // Require the full guest viewport. Event points are normalized from the
  // physical client area, so cropped and viewport-offset surfaces abstain.
  if (Word(device, 12808) || Word(device, 12812) ||
      Word(device, 12816) != 1280 || Word(device, 12820) != 720) return {};
  const Matrix transform = Multiply(
      Multiply(Multiply(ReadMatrix(element, 160), ReadMatrix(context, 68)),
               ReadMatrix(adjustment, 0)), ReadMatrix(device, 1984, true));
  const Quad local{{{0, 0}, {w, 0}, {w, h}, {0, h}}};
  Quad quad{};
  for (unsigned i = 0; i < 4; ++i) {
    const auto [x, y] = local[i];
    const float depth = x * transform[3] + y * transform[7] + transform[15];
    if (!(depth > 1e-6f)) return {};
    const float u = (1 + (x * transform[0] + y * transform[4] + transform[12]) / depth) / 2;
    const float v = (1 - (x * transform[1] + y * transform[5] + transform[13]) / depth) / 2;
    if (!(u >= 0 && u <= 1 && v >= 0 && v <= 1)) return {};
    quad[i] = {u, v};
  }
  for (unsigned i = 0; i < 4; ++i) {
    const float a = Cross(quad[i], quad[(i + 1) % 4], quad[(i + 2) % 4]);
    const float b = Cross(quad[0], quad[1], quad[2]);
    if (std::abs(a) < 0.0001f || a * b <= 0) return {};
  }
  return quad;
}

full_auto::submenu::BackGesture arcade_click,steam_arcade_click;
std::optional<Point> steam_arcade_press,steam_arcade_release;
struct BackSnapshot {
  full_auto::submenu::BackOwner owner;
  DWORD thread{};
  uint64_t frame{}, gate_frame{};
  Quad visual{},control{},point{},point_visual{};
  uint32_t point_sender{}, point_element{}, cards_root{};
  Clock::time_point owned_stamp{},back_stamp{},point_stamp{},root_ready{},focused_arcade_accept{},focused_other_arcade_card{};
  unsigned stable{}, point_stable{};
  std::optional<full_auto::arcade::ArcadeProjectionSet> extras;
} arcade_menu;
std::optional<Point> arcade_press,arcade_release;
uint64_t arcade_generation=0;
full_auto::submenu::BackSample ArcadeSample(std::optional<Point> point, Clock::time_point now, bool focused) {
  const bool fresh=now-arcade_menu.owned_stamp<=100ms;
  const bool all_fresh=now-arcade_menu.back_stamp<=100ms && now-arcade_menu.point_stamp<=100ms;
  const bool over_back=point && (Inside(arcade_menu.visual,*point,0) || Inside(arcade_menu.control,*point,0));
  const bool over_point=point && (Inside(arcade_menu.point_visual,*point,0) || Inside(arcade_menu.point,*point,0));
  const bool hit_back=all_fresh && arcade_menu.stable>=2 && over_back &&
    Inside(arcade_menu.visual,*point,.006f) && Inside(arcade_menu.control,*point,.004f);
  const bool hit_point=all_fresh && arcade_menu.point_stable>=2 && over_point &&
    Inside(arcade_menu.point_visual,*point,.008f) && Inside(arcade_menu.point,*point,.004f);
  auto owner=arcade_menu.owner;
  if (hit_point && !over_back) {
    owner.sender=arcade_menu.point_sender;
    owner.resolved_sender=arcade_menu.point_element;
  }
  const auto stamp=static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count());
  const auto extra=point&&arcade_menu.extras?arcade_menu.extras->Pick({(*point)[0],(*point)[1]},stamp):
                       full_auto::arcade::ArcadePickResult{};
  const bool over_extra=extra.state!=full_auto::arcade::ArcadePickState::missed;
  const bool hit_extra=all_fresh&&extra.card&&!over_back&&!over_point;
  if(hit_extra){owner.sender=extra.card->sender;owner.resolved_sender=extra.card->element;}
  const bool conflict=(over_back&&over_point)||(over_extra&&(over_back||over_point))||
                      extra.state==full_auto::arcade::ArcadePickState::ambiguous;
  return {owner,arcade_menu.frame,stamp,
      focused,fresh,false,permitted,hit_back||hit_point||hit_extra,conflict,
      full_auto::IsFullAutoFrontEnd(),now-arcade_menu.root_ready<=100ms};
}

using namespace full_auto::menu;
TrackSetupParentRoute track_parent;
TrackSetupOpenProjection track_art;
std::optional<TrackSetupOpener> track_opener;
std::optional<Point> track_press;
CarFooterPick car_pick;
CarFooterGesture car_gesture;
CarFooterScope car_scope;
std::array<uint32_t,4> car_senders{};
uint64_t car_epoch{};
bool car_blank_release{};
CarFooterPick loadout_pick;
CarFooterGesture loadout_gesture;
CarFooterScope loadout_scope;

std::array<uint32_t,4> loadout_senders{};

uint64_t loadout_epoch{};
LoadoutFooterPointerFence loadout_pointer;
constexpr std::array kLoadoutFooters{
 CarFooterSlot{CarFooterIntent::back,0x82105CBC,12,"btnB",false},
 CarFooterSlot{CarFooterIntent::settings,0x82105C4C,712,"btnRB",true},
 // The actual rendered btnAccept is distinct from missing btnA. It is
 // authenticated by the direct live scene and exact authored leaf ancestry.
 CarFooterSlot{CarFooterIntent::accept,0,0,"btnAccept",false},

};

std::array<char,32> CarStockId(uint32_t element) {
  std::array<char,32> id{};
  const auto ptr=Word(element,4);
  if(!ptr||ptr>UINT32_MAX-64)return id;
  for(size_t j=0;j+1<id.size();++j) {
    const auto* p=full_auto::GuestAddress(ptr+2u*static_cast<uint32_t>(j),2);
    if(!p||p[0]||p[1]<32||p[1]>126)break;
    id[j]=static_cast<char>(p[1]);
  }
  return id;
}
bool CarFooterOwned(CarFooterIntent intent,uint32_t art) {
  const auto j=static_cast<unsigned>(intent);
  if(j>=car_senders.size())return false;
  const auto car_sender=car_senders[j];
  const auto& binding=kSoloCarFooters[j];
  if(binding.stock_mode_gated) {
    const auto* mode=full_auto::GuestAddress(kTrackSetupOpenModeByte,1);
    if(!mode||*mode==1)return false;
  }
  if(!car_scope.receiver||!car_sender||GetCurrentThreadId()!=car_scope.ui_thread||!permitted)return false;
  const auto scene=ResolveElement(car_scope.root);
  const auto menu=ResolveElement(Word(car_scope.receiver,4));
  const auto sender=ResolveElement(car_sender);
  const auto live_sender=ResolveElement(Word(car_scope.receiver,binding.offset));
  if(!scene||!menu||!sender||std::string_view(CarStockId(scene).data())!="carselect"||
     std::string_view(CarStockId(menu).data())!="Menu"||
     std::string_view(CarStockId(sender).data())!=binding.name||
     Word(sender,40)!=scene)return false;
  const auto focus=StockReceiverForSeat(true,0,[](uint32_t addr)->std::optional<uint32_t>{
    return full_auto::GuestAddress(addr,4)?std::optional(Word(addr)):std::nullopt;
  },[](uint32_t handle)->std::optional<uint32_t>{
    const auto el=ResolveElement(handle);return el?std::optional(el):std::nullopt;
  });
  return focus&&CarFooterOwnsNativeMenu(scene,menu,menu,sender,live_sender,art,focus->element,
                           false,(Word(sender,236)&4u)==0,[](uint32_t el){return Word(el,40);});
}


uint32_t LoadoutFooterSender(const CarFooterSlot& slot,uint32_t art) {
  if(!enabled||!permitted||!loadout_scope.receiver||
     GetCurrentThreadId()!=loadout_scope.ui_thread)return false;
  if(slot.stock_mode_gated) {
    const auto* mode=full_auto::GuestAddress(kTrackSetupOpenModeByte,1);
    if(!mode||*mode==1)return false;
  }
  const auto scene=ResolveElement(loadout_scope.root);

  auto parent=[](uint32_t el){return Word(el,40);};
  const auto glyph=parent(art);
  const bool accept=slot.intent==CarFooterIntent::accept;
  const auto sender=accept?parent(glyph):ResolveElement(loadout_senders[static_cast<unsigned>(slot.intent)]);
  const auto live_sender=accept?sender:ResolveElement(Word(loadout_scope.receiver,slot.offset));
  const std::string_view glyph_name=accept?"A_Button1":slot.intent==CarFooterIntent::back?"B_Button1":"RB_Button";
  if(!scene||!sender||!art||!glyph||Word(loadout_scope.receiver,4)!=loadout_scope.root||
     std::string_view(CarStockId(scene).data())!="weaponselect_profile"||
     std::string_view(CarStockId(sender).data())!=slot.name||
     std::string_view(CarStockId(glyph).data())!=glyph_name||
     std::string_view(CarStockId(art).data())!="imgButtonBG"||
     (accept&&parent(sender)!=scene))return 0;
  const auto focus=StockReceiverForSeat(true,0,[](uint32_t addr)->std::optional<uint32_t>{
    return full_auto::GuestAddress(addr,4)?std::optional(Word(addr)):std::nullopt;
  },[](uint32_t handle)->std::optional<uint32_t>{
    const auto e=ResolveElement(handle);return e?std::optional(e):std::nullopt;
  });
  if(!focus)return false;
  const auto menu=parent(focus->element);
  return std::string_view(CarStockId(menu).data())=="Menu"&&parent(menu)==scene&&
    CarFooterOwnsRender(scene,sender,live_sender,art,focus->element,false,
                        (Word(sender,236)&4u)==0,parent)?sender:0;
}

uint64_t track_epoch=0;

uint32_t track_thread=0, track_child_root=0;
CarFooterScope setup_footer_scope;
CarFooterGesture setup_footer_gesture;
CarFooterPick setup_footer_pick;
LoadoutFooterPointerFence setup_footer_pointer;
uint64_t setup_footer_epoch{};

std::array<uint32_t,3> setup_footer_senders{};
CarFooterGesture setup_arrow_gesture;
CarFooterPick setup_arrow_pick;
TrackArrowPulsePress setup_arrow_pulse;
uint32_t setup_opponent_receiver{},setup_opponent_row{},setup_opponent_disabled{};

struct TrackSelectorSlot { unsigned field; const char* id; const char* disabled_id; uint32_t lookup,disabled_lookup,stack; };
constexpr std::array kTrackExtraSelectors{
  TrackSelectorSlot{44,"lstDifficulty","lstDifficultyDisabled",0x820FE520u,0x820FE534u,104},
  TrackSelectorSlot{48,"lstDirection","lstDirectionDisabled",0x820FE560u,0x820FE574u,100},
};
struct TrackSelectorBinding { CarFooterScope scope{}; uint32_t handle{},disabled{}; };
std::array<TrackSelectorBinding,2> setup_extra_selectors{};
uint32_t track_arrow_focus_row{};
uint32_t TrackSetupOpponentArrow(uint32_t art,CarFooterIntent side,uint32_t* verified_row=nullptr) {
  const auto receiver=setup_footer_scope.receiver;
  if(!enabled||!permitted||!art||!receiver||setup_footer_scope.root!=track_child_root||
     setup_footer_scope.ui_thread!=GetCurrentThreadId()||
     track_child_root!=Word(receiver,4))return 0;
  const auto root=ResolveElement(track_child_root);
  if(!root)return 0;
  auto parent_of=[](uint32_t node){return Word(node,40);};
  const auto root_art=Word(Word(art,40),40);
  uint32_t row{},disabled{};
  auto own=[&](uint32_t h,uint32_t d,unsigned f,std::string_view expected,std::string_view absent) {
    if(!h||receiver>UINT32_MAX-f||h!=Word(receiver,f)||!d||h==d)return;
    const auto r=ResolveElement(h),off=ResolveElement(d);
    if(!r||!off||r==off||std::string_view(CarStockId(r).data())!=expected||
       std::string_view(CarStockId(off).data())!=absent||!WithinCarScene(root_art,r,parent_of)||
       !WithinCarScene(r,root,parent_of)||!WithinCarScene(off,root,parent_of))return;
    row=r;disabled=off;
  };
  if(receiver==setup_opponent_receiver)own(setup_opponent_row,setup_opponent_disabled,52,"lstCars","lstCarsDisabled");
  for(unsigned j=0;!row&&j<kTrackExtraSelectors.size();++j) {
    const auto& k=kTrackExtraSelectors[j];
    const auto& v=setup_extra_selectors[j];
    if(v.scope==setup_footer_scope)own(v.handle,v.disabled,k.field,k.id,k.disabled_id);
  }
  if(!row||!disabled)return 0;
  auto parent=[](uint32_t node){return Word(node,40);};
  const auto wrapper=parent(art), control=parent(wrapper);
  const bool left=side==CarFooterIntent::accept;
  if(!wrapper||!control||!WithinCarScene(control,row,parent)||!WithinCarScene(row,root,parent)||
     (Word(row,236)&4u)||(Word(control,236)&4u)||
     std::string_view(CarStockId(art).data())!="arrow"||
     std::string_view(CarStockId(wrapper).data())!=(left?"XuiScrollEndLeft":"XuiScrollEndRight")||
     std::string_view(CarStockId(control).data())!=(left?"control_LeftArrow":"control_RightArrow"))return 0;
  const auto focus=StockReceiverForSeat(true,0,[](uint32_t addr)->std::optional<uint32_t>{
    return full_auto::GuestAddress(addr,4)?std::optional(Word(addr)):std::nullopt;
  },[](uint32_t handle)->std::optional<uint32_t>{
    const auto e=ResolveElement(handle);return e?std::optional(e):std::nullopt;
  });
  if(!focus||!WithinCarScene(focus->element,row,parent)||WithinCarScene(focus->element,disabled,parent))return 0;
  if(verified_row)*verified_row=row;
  return control;
}

constexpr std::array kSetupChildFooter{
  CarFooterSlot{CarFooterIntent::accept,0x820FE2B8,8,"btnA",false},
  CarFooterSlot{CarFooterIntent::back,0x820FE2E0,12,"btnB",false},
  // The third slot uses the internal X-intent index, but the stock child action is Reset.
  CarFooterSlot{CarFooterIntent::skin,0x820FE2F4,16,"btnX",false},
};
uint32_t TrackSetupChildFooterSender(const CarFooterSlot& slot,uint32_t art) {
  if(!enabled||!permitted||!art||!setup_footer_scope.receiver||setup_footer_scope.root!=track_child_root||
      setup_footer_scope.ui_thread!=GetCurrentThreadId()||
      setup_footer_scope.root!=Word(setup_footer_scope.receiver,4))return 0;
  const auto index=static_cast<unsigned>(slot.intent);
  if(index>=setup_footer_senders.size())return 0;
  const auto root=ResolveElement(setup_footer_scope.root);
  const auto send=setup_footer_senders[index];
  const auto sender=ResolveElement(send);
  const auto owner=Word(art,40);
  if(!root||!send||!sender||!owner||Word(owner,40)!=sender||
     Word(setup_footer_scope.receiver,slot.offset)!=send||
     std::string_view(CarStockId(sender).data())!=slot.name||
     std::string_view(CarStockId(art).data())!="imgButtonBG"||
     std::string_view(CarStockId(owner).data())!=(index==0?"A_Button1":index==1?"B_Button1":"X_Button1")||
     (Word(sender,236)&4u)!=0)return 0;
  const auto focus=StockReceiverForSeat(true,0,[](uint32_t addr)->std::optional<uint32_t>{
    return full_auto::GuestAddress(addr,4)?std::optional(Word(addr)):std::nullopt;
  },[](uint32_t handle)->std::optional<uint32_t>{
    const auto e=ResolveElement(handle);return e?std::optional(e):std::nullopt;
  });
  if(!focus)return 0;
  return CarFooterOwnsRender(root,sender,sender,art,focus->element,false,true,
    [](uint32_t e){return Word(e,40);})?sender:0;
}

thread_local uint32_t track_alpha_element=0;
thread_local float track_alpha=0;
uint64_t TrackMs() {
  return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
      Clock::now().time_since_epoch()).count());
}
void CancelTrackGesture() {
  track_parent.Invalidate();
  track_art.Reset();
  track_press.reset();
}
#ifdef _WIN32
bool IsPauseResumeBackground(uint32_t element) {
  const auto name=Word(element,4);
  const auto* ptr=name&&name<=UINT32_MAX-11?full_auto::GuestAddress(name,12):nullptr;
  constexpr std::array<uint8_t,12> expected{0,'i',0,'m',0,'g',0,'B',0,'G',0,0};
  return ptr&&std::equal(expected.begin(),expected.end(),ptr);
}
std::optional<full_auto::menu::PauseRect> PauseBounds(uint32_t leaf,uint32_t camera,uint32_t adjustment) {
  const auto q=ProjectCard(leaf,camera,adjustment);
  if(!q || std::abs((*q)[0][1]-(*q)[1][1])>=.0005f ||
           std::abs((*q)[2][1]-(*q)[3][1])>=.0005f ||
           std::abs((*q)[0][0]-(*q)[3][0])>=.0005f ||
           std::abs((*q)[1][0]-(*q)[2][0])>=.0005f) return {};
  return full_auto::menu::PauseRect{(*q)[0][0],(*q)[0][1],(*q)[2][0],(*q)[2][1]};
}

bool ReadDirtyModalIdentity() {
  if(!enabled||!permitted||full_auto::IsFullAutoFrontEnd())return false;
  const auto x=settings_back_owner;
  if(!x.epoch||!x.receiver||x.tid!=GetCurrentThreadId()||x.viewport!=steam_native_epoch||
     x.receiver>UINT32_MAX-364||Word(x.receiver,4)!=x.root||
     !settings_back_bindings[1]||Word(x.receiver,12)!=settings_back_bindings[1])return false;
  const auto* flag=full_auto::GuestAddress(x.receiver+348,2);
  if(!flag||flag[0]!=1||Word(x.receiver,360)!=1)return false;
  const auto h=Word(x.receiver,328), e=ResolveElement(h);
  if(!h||!e||!RegistryObject(h)||h==x.root)return false;
  if(dirty_settings_scope.settings==x.root&&dirty_settings_scope.modal==h&&dirty_settings_scope.root==e&&
     dirty_settings_scope.tid==x.tid&&dirty_settings_scope.generation==x.epoch&&dirty_settings_scope.viewport==x.viewport)
    return true;
  InvalidateDirtySettings();
  if(dirty_settings_sequence==UINT64_MAX)return false;
  dirty_settings_scope={x.root,h,e,x.tid,x.epoch,x.viewport,++dirty_settings_sequence};
  return true;
}
void ObserveDirtyModalChoice(unsigned leaf,unsigned camera,unsigned adjust,double alpha) {
 if(!std::isfinite(alpha)||alpha<.5||alpha>1||
    std::string_view(CarStockId(leaf).data())!="imgButtonBG")return;
 std::lock_guard lock(mouse_mutex);
 if(!ReadDirtyModalIdentity())return;
 const auto scope=dirty_settings_scope;
 const auto parent=[](unsigned v)->std::optional<unsigned>{return Word(v,40);};
 for(unsigned i=0;i<2;++i) {
   const auto h=Word(settings_back_owner.receiver,332+4*i);
   const auto choice=ResolveElement(h);
   if(!h||!choice||!RegistryObject(h)||std::string_view(CarStockId(choice).data())!=(i?"btnCancel":"btnConfirm")||
      !full_auto::menu::InSelectedPauseRow(parent,leaf,choice,scope.root))continue;
   const auto area=PauseBounds(leaf,camera,adjust);
   if(!area)continue;
   const float dx=area->right-area->left,dy=area->bottom-area->top;
   full_auto::menu::PauseRect rect{
     area->left+dx*8/234,area->top+dy*8/50,area->left+dx*42/234,area->top+dy*42/50};
   if(!(rect.left>(i?.273f:.173f)&&rect.right<(i?.298f:.198f)&&rect.top>.405f&&rect.bottom<.449f))continue;
   if(full_auto::menu::PauseDraw::Valid(rect))
     last_exact_in_race_menu_paint.store(ResumeMs(),std::memory_order_relaxed);
   auto& v=dirty_choice_paints[i];v.child=h;v.leaf=leaf;
   v.draw.Record({settings_back_owner.receiver,scope.modal,h,leaf,scope.sequence},ResumeMs(),static_cast<float>(alpha),rect);
 }
}
std::uint16_t DirtyModalInput(unsigned flags,unsigned output,unsigned result) {
 if(!ReadDirtyModalIdentity()){InvalidateDirtySettings();return 0;}
 const auto s=dirty_settings_scope;
 dirty_choice_hit={};
 const bool native_free=flags==0x400000FF&&output&&(result==4306u||result==0x800710d2u);
 if(!native_free||dirty_modal_dispatched||!full_auto::GuestOutput(output,sizeof(rex::xam::X_INPUT_KEYSTROKE))){
    dirty_choice_hit={};dirty_pointer_output_pending=false;
    for(auto& g:dirty_choice_gesture)g.Cancel();
    return 0;
 }
 std::array<std::optional<SelectedResume>,2> hit{};
 for(unsigned i=0;i<2;++i){
   const auto now=ResumeMs();const auto& v=dirty_choice_paints[i];
   if(!v.leaf||!v.child||Word(settings_back_owner.receiver,332+4*i)!=v.child)return 0;
   const auto obj=ResolveElement(v.child);
   const auto parent=[](unsigned a)->std::optional<unsigned>{return Word(a,40);};
   if(!obj||!full_auto::menu::InSelectedPauseRow(parent,v.leaf,obj,s.root))return 0;
   const full_auto::menu::PauseDrawKey key{settings_back_owner.receiver,s.modal,v.child,v.leaf,s.sequence};
   const auto box=v.draw.Lookup(key,now);
   if(!box)return 0;
   hit[i]=SelectedResume{key,*box,now};
 }
 if(hit[0]->bounds.right>=hit[1]->bounds.left||hit[0]->key.child==hit[1]->key.child)return 0;
 dirty_choice_hit=hit;
 const auto consume=std::exchange(dirty_pointer_output_pending,false);
 if(!consume)return 0;
 const auto when=ResumeMs();
 const bool yes=dirty_choice_gesture[0].ConfirmOnPoll(hit[0],when);
 const bool no=dirty_choice_gesture[1].ConfirmOnPoll(hit[1],when);
 if(yes==no)return 0;
 dirty_modal_dispatched=true;dirty_choice_hit={};
 return yes?0x5800u:0x5801u;
}
struct NativeSettingsRowsRender {
 struct Cell {uint32_t bg{},label{}; full_auto::menu::PauseDraw background,label_art;};
 std::array<Cell,9> cells{};
};
struct NativeSettingsRowsPick {
 full_auto::menu::SettingsRowProof proof;
 std::array<SelectedResume,9> labels;
};
NativeSettingsRowsRender settings_rows_render{};
std::optional<NativeSettingsRowsPick> settings_rows_live;
std::optional<unsigned> settings_rows_press;
full_auto::menu::ResumeGesture settings_rows_gesture;
full_auto::menu::SettingsRowNavigator settings_rows_navigation;
struct SettingsValueArrow {
  unsigned leaf{};
  full_auto::menu::PauseDraw paint;
};
// Each row must independently retain its own native stock artwork and owner.
inline constexpr std::array<unsigned,7> kSettingsValueArrowRows{2,3,4,5,6,7,8}; // Stock camera and controller selectors; volume rows are separate sliders.
std::array<std::array<SettingsValueArrow,2>,kSettingsValueArrowRows.size()> settings_value_arrow_art{};
std::array<std::optional<SelectedResume>,2> settings_value_arrow_live{};
std::optional<unsigned> settings_value_arrow_press;
full_auto::menu::ResumeGesture settings_value_arrow_gesture;
void ClearSettingsRowsInput(){
   settings_rows_render={};settings_rows_live.reset();
   settings_rows_gesture.Cancel();settings_rows_navigation.Cancel();
   settings_rows_press.reset();settings_value_arrow_art={};settings_value_arrow_live={};
   settings_value_arrow_press.reset();settings_value_arrow_gesture.Cancel();
}
// Only an original, enabled arrow on a supported focused Settings row
// can request the matching stock adjustment. No coordinate presets.
std::optional<unsigned> SettingsValueArrowSide(unsigned leaf,unsigned row,unsigned root) {
  if(!leaf||!row||!root||std::string_view(CarStockId(leaf).data())!="arrow")return {};
  const auto wrapper=Word(leaf,40);
  if(!wrapper)return {};
  const auto owner=Word(wrapper,40);
  if(!owner||(Word(owner,236)&4u)||(Word(row,236)&4u))return {};
  const auto wrapper_id=CarStockId(wrapper);
  const auto type=std::string_view(wrapper_id.data());
  const auto id=CarStockId(owner);
  const auto control=std::string_view(id.data());
  const bool left=type=="XuiScrollEndLeft"&&control=="control_LeftArrow";
  const bool right=type=="XuiScrollEndRight"&&control=="control_RightArrow";
  const auto parent=[](unsigned v)->std::optional<unsigned>{return Word(v,40);};
  if(left==right||!full_auto::menu::InSelectedPauseRow(parent,owner,row,root))return {};
  return left?0u:1u;
}
void ObserveSettingsValueArrow(unsigned leaf,unsigned camera,unsigned adjust,double alpha){
  if(!std::isfinite(alpha)||alpha<.5||alpha>1||
     std::string_view(CarStockId(leaf).data())!="arrow")return;
  auto box=PauseBounds(leaf,camera,adjust);
  if(!box)return;
  std::lock_guard lock(mouse_mutex);
  const auto p=settings_back_owner;
  if(!p.epoch||p.viewport!=steam_native_epoch||p.tid!=GetCurrentThreadId()||
     !enabled||!permitted||full_auto::IsFullAutoFrontEnd()||
     p.receiver>UINT32_MAX-348||Word(p.receiver,4)!=p.root)return;
  const auto* busy=full_auto::GuestAddress(p.receiver+348,1);
  if(!busy||*busy||!RegistryObject(p.root))return;
  const auto root=ResolveElement(p.root);
  if(!root)return;
  for(unsigned index=0;index<kSettingsValueArrowRows.size();++index) {
    const auto slot=kSettingsValueArrowRows[index]+2;
    const auto bound=settings_back_bindings[slot];
    if(!bound||Word(p.receiver,full_auto::qa::kPauseSettingsSlots[slot].field)!=bound||
       !RegistryObject(bound))continue;
    const auto side=SettingsValueArrowSide(leaf,ResolveElement(bound),root);
    if(!side)continue;
    // Only the positively identified mirrored right-arrow art may reverse X.
    auto ordered=*box;
    if(*side==1&&ordered.left>ordered.right)std::swap(ordered.left,ordered.right);
    if(!full_auto::menu::PauseDraw::Valid(ordered))return;
    auto& a=settings_value_arrow_art[index][*side];
    a.leaf=leaf;a.paint.Record({p.receiver,p.root,bound,leaf,p.epoch},ResumeMs(),float(alpha),ordered);
    return;
  }
}
std::array<std::optional<SelectedResume>,2> ReadSettingsValueArrows(const NativeSettingsRowsPick& live,uint64_t now) {
  std::array<std::optional<SelectedResume>,2> out{};
  if(!live.proof.Current(now))return out;
  const auto selected=live.proof.selected;
  const auto found=std::find(kSettingsValueArrowRows.begin(),kSettingsValueArrowRows.end(),selected);
  if(found==kSettingsValueArrowRows.end())return out;
  const auto index=static_cast<unsigned>(found-kSettingsValueArrowRows.begin());
  const auto& o=live.proof.owner;const auto bound=o.bound[selected];
  const auto row=ResolveElement(bound),root=ResolveElement(o.root);
  for(unsigned i=0;i<out.size();++i){
    const auto& a=settings_value_arrow_art[index][i];const auto side=SettingsValueArrowSide(a.leaf,row,root);
    if(!side||*side!=i)continue;
    const full_auto::menu::PauseDrawKey key{o.receiver,o.root,bound,a.leaf,o.generation};
    const auto art=a.paint.Lookup(key,now);
    if(!art)continue;
    if(art->bottom<live.labels[selected].bounds.top||art->top>live.labels[selected].bounds.bottom)continue;
    out[i]=SelectedResume{key,*art,now};
  }
  if(out[0]&&out[1]&&out[0]->bounds.right>=out[1]->bounds.left)return {};
  return out;
}

void ObserveAllSettingsRowArt(unsigned leaf,unsigned camera,unsigned adjust,double alpha){
 if(!std::isfinite(alpha)||alpha<.5||alpha>1)return;
 const auto name=CarStockId(leaf);
 const std::string_view n(name.data());
 const auto layer=n=="imgBG"?0:n=="txtDescription"?1:-1;
 if(layer<0)return;
 const auto area=PauseBounds(leaf,camera,adjust);
 if(!area||!full_auto::menu::PauseDraw::Valid(*area))return;
 std::lock_guard lock(mouse_mutex);
 const auto p=settings_back_owner;
 if(!p.epoch||p.viewport!=steam_native_epoch||p.tid!=GetCurrentThreadId()||!permitted||full_auto::IsFullAutoFrontEnd()||
    p.receiver>UINT32_MAX-348||Word(p.receiver,4)!=p.root)return;
 const auto* busy=full_auto::GuestAddress(p.receiver+348,1);
 if(!busy||*busy||!RegistryObject(p.root))return;
 const auto root=ResolveElement(p.root);
 if(!root)return;
 const auto parent=[](unsigned v)->std::optional<unsigned>{return Word(v,40);};
 for(unsigned i=2;i<settings_back_bindings.size();++i){
  const auto handle=settings_back_bindings[i];
  if(!handle||Word(p.receiver,full_auto::qa::kPauseSettingsSlots[i].field)!=handle||!RegistryObject(handle))continue;
  const auto row=ResolveElement(handle);
  if(!row||!full_auto::menu::InSelectedPauseRow(parent,leaf,row,root))continue;
  auto& cell=settings_rows_render.cells[i-2];
  if(layer==0){cell.bg=leaf;cell.background.Record({p.receiver,p.root,handle,leaf,p.epoch},ResumeMs(),float(alpha),area);}
  else {cell.label=leaf;cell.label_art.Record({p.receiver,p.root,handle,leaf,p.epoch},ResumeMs(),float(alpha),area);}
  return;
 }
}

std::optional<full_auto::menu::SettingsRowScope> ReadSettingsRowAnimationLease(){
 const auto p=settings_back_owner;
 if(!enabled||!permitted||p.viewport!=steam_native_epoch||!p.epoch||p.tid!=GetCurrentThreadId()||
    full_auto::IsFullAutoFrontEnd()||p.receiver>UINT32_MAX-348||Word(p.receiver,4)!=p.root||!RegistryObject(p.root))return {};
 const auto* busy=full_auto::GuestAddress(p.receiver+348,1);
 if(!busy||*busy)return {};
 full_auto::menu::SettingsRowScope proof{p.receiver,p.root,p.tid,p.viewport,p.epoch,{}};
 for(unsigned i=0;i<9;++i){
  const auto h=settings_back_bindings[i+2];
  if(!h||Word(p.receiver,full_auto::qa::kPauseSettingsSlots[i+2].field)!=h||!RegistryObject(h))return {};
  proof.bound[i]=h;
 }
 return proof.Valid()?std::optional(proof):std::nullopt;
}
std::optional<NativeSettingsRowsPick> ReadSettingsRowPointer(unsigned flags,unsigned output,unsigned stock){
 const auto p=settings_back_owner;
 if(flags!=0x400000FF||!output||(stock!=4306u&&stock!=0x800710d2u)||
    !enabled||!permitted||p.viewport!=steam_native_epoch||!p.epoch||p.tid!=GetCurrentThreadId()||
    full_auto::IsFullAutoFrontEnd()||p.receiver>UINT32_MAX-348||Word(p.receiver,4)!=p.root)return {};
 const auto* busy=full_auto::GuestAddress(p.receiver+348,1);
 if(!busy||*busy||!RegistryObject(p.root))return {};
 const auto word=[](unsigned at)->std::optional<unsigned>{return full_auto::GuestAddress(at,4)?std::optional(Word(at)):std::nullopt;};
 const auto resolve=[](unsigned h)->std::optional<unsigned>{const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;};
 const auto parent=[](unsigned at)->std::optional<unsigned>{return Word(at,40);};
 const auto root=ResolveElement(p.root);
 const auto focus=full_auto::menu::StockReceiverForSeat(true,0,word,resolve);
 if(!root||!focus)return {};
 const auto now=ResumeMs();
 NativeSettingsRowsPick value{};auto& f=value.proof;
 f.owner={p.receiver,p.root,p.tid,p.viewport,p.epoch,{}};
 f.painted=now;f.interactive=true;
 float last=0;
 for(unsigned i=0;i<9;++i){
   const auto h=settings_back_bindings[i+2];const auto& c=settings_rows_render.cells[i];
   if(!h||Word(p.receiver,full_auto::qa::kPauseSettingsSlots[i+2].field)!=h||!RegistryObject(h))return {};
   const auto row=ResolveElement(h);
   if(!row||!c.bg||!c.label||
      !full_auto::menu::InSelectedPauseRow(parent,c.bg,row,root)||
      !full_auto::menu::InSelectedPauseRow(parent,c.label,row,root))return {};
   const full_auto::menu::PauseDrawKey bg{p.receiver,p.root,h,c.bg,p.epoch}, label{p.receiver,p.root,h,c.label,p.epoch};
   const auto b=c.background.Lookup(bg,now), l=c.label_art.Lookup(label,now);
   if(!b||!l||b->top<=last)return {};
   last=b->bottom;
   full_auto::menu::PauseRect pick{
     std::max(b->left+.002f,l->left),std::max(b->top,l->top),std::min({b->right,l->right,.27f}),std::min(b->bottom,l->bottom)};
   if(!full_auto::menu::PauseDraw::Valid(pick))return {};
   f.owner.bound[i]=h;
   value.labels[i]={label,pick,now};
   if(full_auto::menu::InSelectedPauseRow(parent,focus->element,row,root)){
     if(f.selected!=9)return {};
     f.selected=i;
   }
 }
 if(!f.Current(now))return {};
 return value;
}

void ObserveSettingsSelectArt(unsigned leaf,unsigned camera,unsigned adjust,double alpha){
  if(!std::isfinite(alpha)||alpha<.50||alpha>1)return;
  const auto name=CarStockId(leaf);
  const std::string_view n(name.data());
  const auto i=n=="imgButtonBG"?0:n=="text_ButtonText"?1:-1;
  if(i<0)return;
  const auto host=Word(leaf,40);
  if(!host)return;
  const auto host_name=CarStockId(host);
  std::lock_guard lock(mouse_mutex);
  const auto p=settings_back_owner;
  const auto h=settings_back_bindings[0];
  if(!permitted||!p.epoch||p.viewport!=steam_native_epoch||p.tid!=GetCurrentThreadId()||
     !h||Word(p.receiver,4)!=p.root||Word(p.receiver,8)!=h)return;
  const auto row=ResolveElement(h),root=ResolveElement(p.root);
  const auto parent=[](unsigned unsigned_node)->std::optional<unsigned>{return Word(unsigned_node,40);};
  if(!root||!row||!full_auto::menu::InSelectedPauseRow(parent,leaf,row,root))return;
  const auto b=PauseBounds(leaf,camera,adjust);
  if(!b||!full_auto::menu::PauseDraw::Valid(*b))return;
  const auto type=std::string_view(host_name.data());
  if(type!="A_Button"&&type!="A_Button1")return;
  settings_select_visuals[i].leaf=leaf;
  settings_select_visuals[i].draw.Record({p.receiver,p.root,h,leaf,p.epoch},ResumeMs(),float(alpha),b);
}
void ObserveSettingsBackArt(uint32_t leaf,uint32_t camera,uint32_t adjust,double alpha) {
 if(!SettingsBackEnabled()||!std::isfinite(alpha)||alpha<.50||alpha>1)return;
 const auto name=CarStockId(leaf);
 const std::string_view n(name.data());
 const auto i=n=="imgButtonBG"?0:n=="text_ButtonText"?1:-1;
 if(i<0)return;
 const auto host=Word(leaf,40);
 if(!host||std::string_view(CarStockId(host).data())!="B_Button")return;
 std::lock_guard lock(mouse_mutex);
  if(settings_back_owner.viewport!=steam_native_epoch) {
    const auto saved=settings_back_owner;
    if(!saved.epoch||!enabled||!permitted||saved.tid!=GetCurrentThreadId()||
       steam_native_epoch>=UINT32_MAX||steam_native_epoch<=saved.viewport||
       full_auto::IsFullAutoFrontEnd()||Word(saved.receiver,4)!=saved.root)return;
    const auto word=[](unsigned at)->std::optional<unsigned>{
      return full_auto::GuestAddress(at,4)?std::optional(Word(at)):std::nullopt;
    };
    const auto* busy=saved.receiver<=UINT32_MAX-348?full_auto::GuestAddress(saved.receiver+348,1):nullptr;
    const auto resolve=[](unsigned h)->std::optional<unsigned>{const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;};
    const auto parent=[](unsigned v)->std::optional<unsigned>{return Word(v,40);};
    const auto root=ResolveElement(saved.root);
    const auto back=settings_back_bindings[1];
    const auto row=ResolveElement(back);
    const auto focus=full_auto::menu::StockReceiverForSeat(true,0,word,resolve);
    // Stock retires the inactive parent container when the child takes ownership.
    // Reacquire only on the still-live child, freshly drawn native Back art and
    // exactly one original Settings row holding seat zero's current focus.
    if(!busy||*busy||!root||!RegistryObject(saved.root)||!back||!row||!RegistryObject(back)||
       !focus||Word(saved.receiver,12)!=back||
       !full_auto::menu::InSelectedPauseRow(parent,leaf,row,root))return;
    unsigned selected=0;
    for(unsigned j=0;j<settings_back_bindings.size();++j){
      const auto h=settings_back_bindings[j];
      if(!h||Word(saved.receiver,full_auto::qa::kPauseSettingsSlots[j].field)!=h||!RegistryObject(h)){
        InvalidateSettingsBack();return;
      }
      const auto elem=ResolveElement(h);
      if(j>=2&&elem&&full_auto::menu::InSelectedPauseRow(parent,focus->element,elem,root)){
        if(selected)return;
        selected=h;
      }
    }
    if(!selected)return;
    settings_back_owner.viewport=static_cast<uint32_t>(steam_native_epoch);
  }
 const auto proof=settings_back_owner;
 const auto bound=settings_back_bindings[1];
 if(!enabled||!permitted||!proof.epoch||!bound||proof.tid!=GetCurrentThreadId()||
    proof.viewport!=steam_native_epoch||Word(proof.receiver,4)!=proof.root||Word(proof.receiver,12)!=bound)return;
 const auto root=ResolveElement(proof.root),row=ResolveElement(bound);
 const auto parent=[](unsigned v)->std::optional<unsigned>{return Word(v,40);};
 if(!root||!row||!full_auto::menu::InSelectedPauseRow(parent,leaf,row,root))return;
 const auto q=PauseBounds(leaf,camera,adjust);
 settings_back_visuals[i].leaf=leaf;
 if(q&&full_auto::menu::PauseDraw::Valid(*q))
   last_exact_in_race_menu_paint.store(ResumeMs(),std::memory_order_relaxed);
 settings_back_visuals[i].draw.Record({proof.receiver,proof.root,bound,leaf,proof.epoch},
            ResumeMs(),static_cast<float>(alpha),q);
}
std::optional<SelectedResume> ReadSettingsBackAtPoll(unsigned flags,unsigned output,unsigned stock) {
 const auto p=settings_back_owner;
 const auto back=settings_back_bindings[1];
 if(!SettingsBackEnabled()||flags!=0x400000FF||!output||(stock!=4306u&&stock!=0x800710d2u)||
    !enabled||!permitted||full_auto::IsFullAutoFrontEnd()||!p.epoch||!back||
    p.tid!=GetCurrentThreadId()||p.viewport!=steam_native_epoch||
    Word(p.receiver,4)!=p.root||Word(p.receiver,12)!=back)return {};
 const auto* busy=p.receiver<=UINT32_MAX-348?full_auto::GuestAddress(p.receiver+348,1):nullptr;
 if(!busy||*busy)return {};
 const auto word=[](unsigned at)->std::optional<unsigned>{
  return full_auto::GuestAddress(at,4)?std::optional(Word(at)):std::nullopt;
 };
 const auto resolve=[](unsigned h)->std::optional<unsigned>{const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;};
 const auto parent=[](unsigned at)->std::optional<unsigned>{return Word(at,40);};
 const auto root=ResolveElement(p.root),row=ResolveElement(back);
 const auto focus=full_auto::menu::StockReceiverForSeat(true,0,word,resolve);
 if(!root||!row||!focus)return {};
 unsigned selected=0;
 for(unsigned i=2;i<settings_back_bindings.size();++i){
  const auto key=settings_back_bindings[i];
  const auto node=ResolveElement(key);
  const auto field=full_auto::qa::kPauseSettingsSlots[i].field;
  if(!key||!node||Word(p.receiver,field)!=key||
     !full_auto::menu::InSelectedPauseRow(parent,focus->element,node,root))continue;
  if(selected)return {};
  selected=key;
 }
 if(!selected)return {};
 const auto now=ResumeMs();
 std::array<full_auto::menu::PauseRect,2> rects{};
 for(unsigned i=0;i<2;++i){
  const auto& state=settings_back_visuals[i];
  if(!state.leaf||!full_auto::menu::InSelectedPauseRow(parent,state.leaf,row,root))return {};
  const auto box=state.draw.Lookup({p.receiver,p.root,back,state.leaf,p.epoch},now);
  if(!box)return {};
  rects[i]=*box;
 }
 const full_auto::menu::PauseRect region{
  std::min(rects[0].left,rects[1].left),std::min(rects[0].top,rects[1].top),
  std::max(rects[0].right,rects[1].right),std::max(rects[0].bottom,rects[1].bottom)};
 if(!full_auto::menu::PauseDraw::Valid(region))return {};
 return SelectedResume{{p.receiver,p.root,selected,settings_back_visuals[0].leaf,p.epoch},region,now};
}

std::optional<SelectedResume> ReadSettingsSelectAtPoll(unsigned flags,unsigned output,unsigned stock) {
 const auto p=settings_back_owner;
 const auto back=settings_back_bindings[0];
 if(!SettingsBackEnabled()||flags!=0x400000FF||!output||(stock!=4306u&&stock!=0x800710d2u)||
    !enabled||!permitted||full_auto::IsFullAutoFrontEnd()||!p.epoch||!back||
    p.tid!=GetCurrentThreadId()||p.viewport!=steam_native_epoch||
    Word(p.receiver,4)!=p.root||Word(p.receiver,8)!=back)return {};
 const auto* busy=p.receiver<=UINT32_MAX-348?full_auto::GuestAddress(p.receiver+348,1):nullptr;
 if(!busy||*busy)return {};
 const auto word=[](unsigned at)->std::optional<unsigned>{
  return full_auto::GuestAddress(at,4)?std::optional(Word(at)):std::nullopt;
 };
 const auto resolve=[](unsigned h)->std::optional<unsigned>{const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;};
 const auto parent=[](unsigned at)->std::optional<unsigned>{return Word(at,40);};
 const auto root=ResolveElement(p.root),row=ResolveElement(back);
 const auto focus=full_auto::menu::StockReceiverForSeat(true,0,word,resolve);
 if(!root||!row||!focus)return {};
 unsigned selected=0;
 for(unsigned i=2;i<settings_back_bindings.size();++i){
  const auto key=settings_back_bindings[i];
  const auto node=ResolveElement(key);
  const auto field=full_auto::qa::kPauseSettingsSlots[i].field;
  if(!key||!node||Word(p.receiver,field)!=key||
     !full_auto::menu::InSelectedPauseRow(parent,focus->element,node,root))continue;
  if(selected)return {};
  selected=key;
 }
 if(!selected)return {};
 const auto now=ResumeMs();
 std::array<full_auto::menu::PauseRect,2> rects{};
 for(unsigned i=0;i<2;++i){
  const auto& state=settings_select_visuals[i];
  if(!state.leaf||!full_auto::menu::InSelectedPauseRow(parent,state.leaf,row,root))return {};
  const auto box=state.draw.Lookup({p.receiver,p.root,back,state.leaf,p.epoch},now);
  if(!box)return {};
  rects[i]=*box;
 }
 const full_auto::menu::PauseRect region{
  std::min(rects[0].left,rects[1].left),std::min(rects[0].top,rects[1].top),
  std::max(rects[0].right,rects[1].right),std::max(rects[0].bottom,rects[1].bottom)};
 if(!full_auto::menu::PauseDraw::Valid(region))return {};
 return SelectedResume{{p.receiver,p.root,selected,settings_select_visuals[0].leaf,p.epoch},region,now};
}

void ObservePauseAudioArt(uint32_t leaf,uint32_t camera,uint32_t adjust,double alpha){
 if(!PauseAudioEnabled()||!std::isfinite(alpha)||alpha<=.30||alpha>1||
    std::string_view(CarStockId(leaf).data())!="graphic_box")return;
 std::lock_guard lock(mouse_mutex);
 if(pause_audio_owner.viewport!=steam_native_epoch) {
   const auto saved=pause_audio_owner;
   if(!saved.valid()||saved.tid!=GetCurrentThreadId()||!enabled||!permitted||
      steam_native_epoch>=UINT32_MAX||steam_native_epoch<=saved.viewport||full_auto::IsFullAutoFrontEnd())return;
   const auto word=[](unsigned at)->std::optional<unsigned>{
     return full_auto::GuestAddress(at,4)?std::optional(Word(at)):std::nullopt;
   };
   const auto* busy=saved.receiver<=UINT32_MAX-348?full_auto::GuestAddress(saved.receiver+348,1):nullptr;
   if(!busy||*busy||Word(saved.receiver,4)!=saved.root||!RegistryObject(saved.root))return;
   auto next=saved;next.viewport=static_cast<uint32_t>(steam_native_epoch);
   const auto root=ResolveElement(next.root);
   const auto focus=full_auto::menu::StockReceiverForSeat(true,0,word,[](unsigned at)->std::optional<unsigned>{
     const auto value=ResolveElement(at);return value?std::optional(value):std::nullopt;
   });
   const auto parent=[](unsigned at)->std::optional<unsigned>{return Word(at,40);};
   if(!root||!focus)return;
   bool owned=false;
   for(unsigned j=0;j<2;++j){
     const auto bound=pause_audio_visuals[j].bound;
     const auto row=ResolveElement(bound);
     if(bound&&row&&Word(next.receiver,292+4*j)==bound&&
        full_auto::menu::InSelectedPauseRow(parent,focus->element,row,root)) owned=true;
   }
   if(!owned)return;
   const auto ms=ResumeMs();
   if(!pause_audio_rows.RevalidateViewport(saved,next,ms,true,true,word,ResolveElement,RegistryObject))return;
   pause_audio_owner=next;
 } 
 if(!pause_audio_owner.valid()||pause_audio_owner.tid!=GetCurrentThreadId()||
    !enabled||!permitted||pause_audio_owner.viewport!=steam_native_epoch||
    Word(pause_audio_owner.receiver,4)!=pause_audio_owner.root)return;
 const auto root=ResolveElement(pause_audio_owner.root);
 const auto parent=[](unsigned t)->std::optional<unsigned>{return Word(t,40);};
 const auto box=PauseBounds(leaf,camera,adjust);
 if(!root||!box||!std::isfinite(box->top)||!std::isfinite(box->bottom)||
   !std::isfinite(box->left)||!std::isfinite(box->right)||box->bottom-box->top<.003f||
   box->bottom-box->top>.025f)return;
 for(unsigned i=0;i<2;++i){
   auto& a=pause_audio_visuals[i];
   if(!a.bound||Word(pause_audio_owner.receiver,292+4*i)!=a.bound)continue;
   const auto o=ResolveElement(a.bound);
   if(!o||!full_auto::menu::InSelectedPauseRow(parent,leaf,o,root))continue;
   const auto lo=i==0?.19f:.24f, hi=i==0?.245f:.30f;
   if(box->top<=lo||box->bottom>=hi||box->left<.27f||box->right>.42f||
      box->right-box->left<.08f)continue;
   a.leaf=leaf;a.at=ResumeMs();a.rect={box->left,box->top-.008f,box->right,box->bottom+.008f};
 }
}
std::optional<AudioFrame> ObservePauseAudioPoll(unsigned flags,unsigned output,unsigned stock){
 if(!PauseAudioEnabled()||flags!=0x400000FF||!output||
    (stock!=4306u&&stock!=0x800710d2u)||!pause_audio_owner.valid()||
    pause_audio_owner.tid!=GetCurrentThreadId()||pause_audio_owner.viewport!=steam_native_epoch||
    !permitted||full_auto::IsFullAutoFrontEnd())return {};
 const auto o=pause_audio_owner;
 const auto word=[](unsigned at)->std::optional<unsigned>{
  return full_auto::GuestAddress(at,4)?std::optional(Word(at)):std::nullopt;
 };
 const auto resolved=[](unsigned h)->std::optional<unsigned>{const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;};
 const auto parent=[](unsigned at)->std::optional<unsigned>{return Word(at,40);};
 const auto root=ResolveElement(o.root);
 const auto active=full_auto::menu::StockReceiverForSeat(true,0,word,resolved);
 const auto* busy=o.receiver<=UINT32_MAX-348?full_auto::GuestAddress(o.receiver+348,1):nullptr;
 if(!root||!active||!busy||*busy)return {};
 std::optional<AudioFrame> f;
 for(unsigned i=0;i<2;++i) {
  const auto& v=pause_audio_visuals[i];
  const auto node=ResolveElement(v.bound);
  if(!node||!full_auto::menu::InSelectedPauseRow(parent,active->element,node,root)||
    !full_auto::menu::InSelectedPauseRow(parent,v.leaf,node,root))continue;
  if(f)return {};
  const auto selected=i==0?AudioSetting::music:AudioSetting::sfx;
  f=pause_audio_rows.Sample(o,selected,v.leaf,ResumeMs(),v.at,v.rect,true,true,true,false,word,ResolveElement,RegistryObject);
  if(!f)continue;
 }
 return f;
}
std::optional<full_auto::menu::AdjacentAudioPick> ReadAdjacentAudioPoll(unsigned flags,unsigned output,unsigned stock){
 if(flags!=0x400000FF||!output||
    (stock!=4306u&&stock!=0x800710d2u)||!pause_audio_owner.valid()||
    pause_audio_owner.tid!=GetCurrentThreadId()||pause_audio_owner.viewport!=steam_native_epoch||
    !enabled||!permitted||full_auto::IsFullAutoFrontEnd())return {};
 const auto o=pause_audio_owner;
 const auto* busy=o.receiver<=UINT32_MAX-348?full_auto::GuestAddress(o.receiver+348,1):nullptr;
 if(!busy||*busy||Word(o.receiver,4)!=o.root||!RegistryObject(o.root))return {};
 const auto root=ResolveElement(o.root);
 const auto word=[](unsigned e)->std::optional<unsigned>{return full_auto::GuestAddress(e,4)?std::optional(Word(e)):std::nullopt;};
 const auto resolve=[](unsigned h)->std::optional<unsigned>{const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;};
 const auto focus=full_auto::menu::StockReceiverForSeat(true,0,word,resolve);
 const auto parent=[](unsigned at)->std::optional<unsigned>{return Word(at,40);};
 if(!focus||!root)return {};
 const auto tick=ResumeMs();
 full_auto::menu::AdjacentAudioPick f{};f.owner=o;f.stamped=tick;
 for(unsigned i=0;i<2;++i){
   const auto v=pause_audio_visuals[i];
   if(!v.bound||!v.leaf||!v.at||tick<v.at||tick-v.at>75||
      Word(o.receiver,292+4*i)!=v.bound||!RegistryObject(v.bound))return {};
   const auto row=ResolveElement(v.bound);
   if(!row||!full_auto::menu::InSelectedPauseRow(parent,v.leaf,row,root))return {};
   f.rows[i]=v.bound;f.boxes[i]={v.rect[0],v.rect[1],v.rect[2],v.rect[3]};f.stamped=std::min(v.at,f.stamped);
   if(full_auto::menu::InSelectedPauseRow(parent,focus->element,row,root)){
     if(f.focused!=2)return {};
     f.focused=i;
   }
 }
 if(!f.usable(tick))return {};
 return f;
}
void ObserveResumeDraw(uint32_t leaf,uint32_t camera,uint32_t adjustment,double opacity) {
  if(!IsPauseResumeBackground(leaf) || Float(leaf,12)!=512.f || Float(leaf,16)!=60.f)return;
  std::lock_guard lock(mouse_mutex);
  if(!enabled || !permitted || !stock_pause_receiver || full_auto::IsFullAutoFrontEnd())return;
  const auto word=[](unsigned at)->std::optional<unsigned>{
    if(at>UINT32_MAX-3||!full_auto::GuestAddress(at,4))return {};
    return Word(at);
  };
  const auto resolve=[](unsigned at)->std::optional<unsigned>{
    const auto x=ResolveElement(at);
    return x?std::optional<unsigned>{x}:std::nullopt;
  };
  for(auto& visual:stock_pause_pointer_visuals) {
    const auto row=stock_pause_rows.Lookup(word,visual.action,stock_pause_receiver,GetCurrentThreadId());
    if(!row)continue;
    const auto& o=row->proof;
    const auto root=resolve(o.root),item=resolve(o.child);
    const auto parent=[&](unsigned e)->std::optional<unsigned>{
      return e<=UINT32_MAX-40?word(e+40):std::nullopt;
    };
    // Lookup above already validates this exact native vector slot and generation.
    // The legacy Resume-only helper hardcodes the first slot and rejects Settings.
    if(!root||!item||!full_auto::menu::InSelectedPauseRow(parent,leaf,*item,*root))continue;
    const auto now=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
    visual.leaf=leaf;
    const auto bounds=PauseBounds(leaf,camera,adjustment);
    if(bounds&&full_auto::menu::PauseDraw::Valid(*bounds)&&std::isfinite(opacity)&&opacity>=.5&&opacity<=1)
      last_exact_in_race_menu_paint.store(ResumeMs(),std::memory_order_relaxed);
    visual.draw.Record({o.receiver,o.root,o.child,leaf,o.generation},now,
                       static_cast<float>(opacity),bounds);
    break;
  }
}
#endif

void CancelPointer(bool keep_native_settings_bindings=false) {
#ifdef _WIN32
  ClearSettingsRowsInput();
#endif
  adjacent_audio_snapshot.reset();adjacent_audio_click.Cancel();
  SetupSliderInvalidate();
  setup_footer_pick.PublishScope({});
  setup_footer_gesture.Invalidate();
  setup_arrow_pick.PublishScope({});setup_arrow_pulse.PublishScope({});
  setup_arrow_gesture.Invalidate();
  InvalidatePausePointerVisuals();
  selected_resume.reset();
  resume_gesture.Cancel();
  InvalidateDirtySettings();
  if(keep_native_settings_bindings){
    settings_back_visuals={};settings_back_hit.reset();settings_back_gesture.Cancel();
  settings_select_visuals={};settings_select_hit.reset();settings_select_gesture.Cancel();
    for(auto& v:pause_audio_visuals){const auto h=v.bound;v={};v.bound=h;}
    pause_audio_snapshot.reset();pause_audio_drag.Cancel();
  } else {
    InvalidateSettingsBack();InvalidatePauseAudio();
  }
  CancelDistantSettings();
  loadout_pick.PublishScope({});
  loadout_gesture.Invalidate();
  car_pick.PublishScope({});
  car_gesture.Invalidate();
  CancelTrackGesture();

  arcade_click.Cancel();
  arcade_press.reset();
  arcade_release.reset();
  steam_arcade_click={};
  steam_arcade_press.reset();
  steam_arcade_release.reset();
  press.reset();
  steam_press.reset();
  steam_scene=0;
  pending.reset();
}

// Called under mouse_mutex from either UI or raw input lifecycle callbacks.
// No acquisition of the Arcade constructor lock in the opposite order.
void InvalidatePointerSurface(bool keep_native_settings_bindings=true) {
  FullAutoAchievementPointerInvalidate();
  CancelPointer(keep_native_settings_bindings);
  ready=false;
  for(auto& card:cards)card.stable=0;
  if(steam_native_epoch!=UINT64_MAX)++steam_native_epoch;
  require_release|=swallowed;
  swallowed=false;
  arcade_menu.owned_stamp={};
  arcade_menu.back_stamp={};
  arcade_menu.point_stamp={};
  arcade_menu.focused_arcade_accept={};
  arcade_menu.focused_other_arcade_card={};
  arcade_menu.root_ready={};
  arcade_menu.stable=arcade_menu.point_stable=0;
  arcade_menu.frame=arcade_menu.gate_frame=0;
  if(arcade_menu.owner.scene&&arcade_menu.cards_root&&arcade_generation!=UINT64_MAX){
    arcade_menu.owner.generation=++arcade_generation;
    arcade_menu.extras.emplace(arcade_menu.owner.scene,arcade_menu.cards_root,arcade_menu.owner.generation);
  }else{
    arcade_menu.owner={};
    arcade_menu.extras.reset();
  }
}

bool HasUsableCards(Clock::time_point now) {
  return std::ranges::all_of(cards, [now](const Card& card) {
    return card.stable >= 2 && now - card.stamp <= 100ms;
  });
}

std::optional<Hit> Pick(Point point, Clock::time_point now) {
  if (!HasUsableCards(now)) return {};
  std::optional<Hit> hit;
  for (unsigned i = 0; i < cards.size(); ++i) {
    const Card& card = cards[i];
    // Reject an ambiguous point even when another card only covers its edge.
    if (!Inside(card.quad, point, 0)) continue;
    if (hit) return {};
    hit = Hit{i, point, card.handle, now};
  }
  if (hit && (!Inside(cards[hit->slot].quad, point, 0.010f) ||
              !Inside(cards[hit->slot].parent_quad, point, 0.004f))) return {};
  return hit;
}

class MenuPointer final : public rex::ui::IUIEventListener {
 public:
  void OnUIEvent(const rex::ui::UIEvent& event) override {
    using Type = rex::ui::UIEvent::Type;
    switch (event.GetType()) {
      case Type::kMinimized: case Type::kClosing: case Type::kFocus:
      case Type::kResize: case Type::kDPIChanged: case Type::kMonitorUpdate: {
        std::lock_guard lock(mouse_mutex);
        InvalidatePointerSurface(event.GetType()!=Type::kClosing);
        full_auto::FullAutoIntroContext(event.GetType()!=Type::kClosing&&event.GetType()!=Type::kMinimized&&ui&&ui->IsFocused()&&!ui->IsExclusiveInputActive());
        break;
      }
      default:
        break;
    }
  }

  void OnInputEvent(rex::InputEvent& event) override {
    using Type = rex::InputEvent::Type;
    const bool focused=ui&&ui->IsFocused()&&!ui->IsExclusiveInputActive()&&event.type!=Type::kFocusLost;
    full_auto::FullAutoIntroContext(focused);
    using Key=full_auto::intro::DeviceKey;
    auto intro_key=Key::other;
    const bool keyboard=event.type==Type::kKeyDown||event.type==Type::kKeyUp;
    const bool mouse=event.type==Type::kButtonDown||event.type==Type::kButtonUp;
    if(keyboard&&event.key==rex::VirtualKey::kReturn)intro_key=Key::enter;
    else if(keyboard&&event.key==rex::VirtualKey::kSpace)intro_key=Key::space;
    else if(mouse&&event.button==rex::MouseButton::kLeft)intro_key=Key::primary_mouse;
    if(intro_key!=Key::other&&full_auto::FullAutoIntroInput(static_cast<unsigned>(intro_key),
          event.type==Type::kKeyDown||event.type==Type::kButtonDown,event.repeat,event.handled||!focused)){
      if(keyboard)event.key=rex::VirtualKey::kNone;else event.button=rex::MouseButton::kNone;
      event.handled=true;return;
    }
    if (event.type == Type::kResize || event.type == Type::kFocusLost ||
        event.type == Type::kFocusGained) {
      std::lock_guard lock(mouse_mutex);
      InvalidatePointerSurface();
      return;
    }
    if (event.type == Type::kMotion) {
      if (!enabled.load(std::memory_order_relaxed)) return;
      std::lock_guard lock(mouse_mutex);
      const auto point = ClientPoint(event);
      SetupSliderMotion(event.handled||!permitted,point);
      if(point&&!event.handled)car_gesture.Move(static_cast<int>(event.x),static_cast<int>(event.y));
      else car_gesture.Invalidate();
      if(point&&!event.handled)loadout_gesture.Move(static_cast<int>(event.x),static_cast<int>(event.y));
      else loadout_gesture.Invalidate();
      if(point&&!event.handled)setup_footer_gesture.Move(static_cast<int>(event.x),static_cast<int>(event.y));
      else setup_footer_gesture.Invalidate();
      if(point&&!event.handled)setup_arrow_gesture.Move(static_cast<int>(event.x),static_cast<int>(event.y));
      else setup_arrow_gesture.Invalidate();
      for(auto& g:dirty_choice_gesture)if(g.Captured())
        g.Move(point&&!event.handled?std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt);
#ifdef _WIN32
      if(settings_value_arrow_gesture.Captured())
        settings_value_arrow_gesture.Move(point&&!event.handled&&permitted?
           std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt);
      if(settings_rows_gesture.Captured())
        settings_rows_gesture.Move(point&&!event.handled&&permitted?
           std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt);
#endif
      if(adjacent_audio_click.Captured())
        adjacent_audio_click.Move(point&&!event.handled&&permitted?adjacent_audio_snapshot:std::nullopt,
          ResumeMs(),point?(*point)[0]:-1.f,point?(*point)[1]:-1.f);
      if(settings_select_gesture.Captured())
        settings_select_gesture.Move(point&&!event.handled?std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt);
      if(settings_back_gesture.Captured())
        settings_back_gesture.Move(point&&!event.handled?std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt);
      if(pause_audio_captured){
        if(point&&!event.handled&&pause_audio_snapshot)pause_audio_drag.Move(*pause_audio_snapshot,(*point)[0]);
        else pause_audio_drag.Cancel();
      }
      if(settings_click_capture.Captured()){
        settings_click_capture.Move(point&&!event.handled?std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt);
      }
      if(resume_gesture.Captured()){
        resume_gesture.Move(point&&!event.handled?std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt);
      }
      if (track_press && (!point || event.handled ||
          !full_auto::mouse::StillClick((*track_press)[0],(*track_press)[1],(*point)[0],(*point)[1])))
        track_parent.Drag();
      if (arcade_press && (!point || event.handled ||
          !full_auto::mouse::StillClick((*arcade_press)[0],(*arcade_press)[1],(*point)[0],(*point)[1]))) {
        arcade_click.Cancel();
        arcade_press.reset();
        arcade_release.reset();
      }
      if (!press) return;
      if (press && (!point || event.handled ||
                    !full_auto::mouse::StillClick(press->point[0], press->point[1],
                                                (*point)[0], (*point)[1])))
        press.reset();
      // Never swallow motion: racing and Guide pointer motion remain intact.
      return;
    }
    if (event.button != rex::MouseButton::kLeft ||
        (event.type != Type::kButtonDown && event.type != Type::kButtonUp)) return;
    const auto point = ClientPoint(event);
    std::lock_guard lock(mouse_mutex);
    const bool button_down=event.type==Type::kButtonDown;
    const bool pointer_block=event.handled||!point||!ui||!ui->IsFocused()||ui->IsExclusiveInputActive()||
        (button_down&&(swallowed||require_release||track_press||arcade_press||steam_press||steam_arcade_press));
    if(!button_down&&SetupSliderOwnsRelease()&&
       SetupSliderEdge(false,pointer_block||!enabled||!permitted,point)){
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(FullAutoAchievementPointerEdge(button_down,point?(*point)[0]:-1.f,point?(*point)[1]:-1.f,pointer_block)) {
      if(button_down) {
        track_parent.Invalidate();
        steam_arcade_click={};
        steam_arcade_press.reset();
        steam_arcade_release.reset();
      }
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }

    if(!button_down&&dirty_pointer_owner!=-1){
      if(dirty_pointer_owner>=0){
        const auto i=static_cast<unsigned>(dirty_pointer_owner);
        const auto pp=!pointer_block&&point?std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt;
        dirty_choice_gesture[i].Up(dirty_choice_hit[i],ResumeMs(),pp);
        dirty_pointer_output_pending=true;
      }
      dirty_pointer_owner=-1;event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(button_down&&!pointer_block&&point&&permitted&&dirty_choice_hit[0]&&dirty_choice_hit[1]){
      const auto now=ResumeMs();
      const auto p=ResumePoint{(*point)[0],(*point)[1]};
      if(!dirty_choice_hit[0]->sampled||now<dirty_choice_hit[0]->sampled||now-dirty_choice_hit[0]->sampled>75||
         !dirty_choice_hit[1]->sampled||now<dirty_choice_hit[1]->sampled||now-dirty_choice_hit[1]->sampled>75)
         return;
      int picked=-2;
      for(unsigned i=0;i<2;++i){
        const auto& b=dirty_choice_hit[i]->bounds;
        if(p.x>b.left+.003f&&p.x<b.right-.003f&&p.y>b.top+.003f&&p.y<b.bottom-.003f)
          picked=static_cast<int>(i);
      }
      if(dirty_pointer_owner==-1){
        dirty_pointer_owner=picked;
        if(picked>=0)dirty_choice_gesture[picked].Down(dirty_choice_hit[picked],now,p);
      }
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
#ifdef _WIN32
    {
      const auto now=ResumeMs();
      const auto p=point&&!pointer_block?std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt;
      const auto select=enabled&&permitted&&!pointer_block?settings_select_hit:std::nullopt;
      if(!button_down&&settings_select_gesture.Captured()){
        settings_select_gesture.Up(select,now,p);
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
      if(button_down&&p&&select&&!pause_audio_captured&&!adjacent_audio_click.Captured()&&
         !settings_value_arrow_gesture.Captured()&&!settings_rows_gesture.Captured()&&
         !settings_back_gesture.Captured()&&!settings_click_capture.Captured()&&!resume_gesture.Captured()&&
         now>=select->sampled&&now-select->sampled<=75){
        const auto& b=select->bounds;
        if(p->x>b.left+.003f&&p->x<b.right-.003f&&p->y>b.top+.003f&&p->y<b.bottom-.003f){
          settings_rows_navigation.Cancel();pause_audio_drag.Cancel();
          settings_select_gesture.Down(select,now,p);native_mouse_activity.store(true,std::memory_order_relaxed);
          event.button=rex::MouseButton::kNone;event.handled=true;return;
        }
      }
    }
    if(button_down&&settings_value_arrow_gesture.Captured()){
      // Retain the original owned press. A duplicate down cannot retarget it or click a row.
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(!button_down&&settings_value_arrow_gesture.Captured()){
      const bool valid=settings_value_arrow_press&&!pointer_block&&point&&permitted;
      settings_value_arrow_gesture.Up(valid?settings_value_arrow_live[*settings_value_arrow_press]:std::nullopt,
        ResumeMs(),valid?std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt);
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(button_down&&!pointer_block&&enabled&&permitted&&point&&!settings_rows_gesture.Captured()&&
       !adjacent_audio_click.Captured()&&!pause_audio_captured&&!settings_back_gesture.Captured()&&
       !settings_click_capture.Captured()&&!resume_gesture.Captured()){
      const auto now=ResumeMs();
      for(unsigned i=0;i<settings_value_arrow_live.size();++i){
        const auto& x=settings_value_arrow_live[i];
        if(!x||now<x->sampled||now-x->sampled>75)continue;
        const auto& b=x->bounds;
        if((*point)[0]<=b.left+.002f||(*point)[0]>=b.right-.002f||
           (*point)[1]<=b.top+.002f||(*point)[1]>=b.bottom-.002f)continue;
        settings_rows_navigation.Cancel();adjacent_audio_click.Cancel();pause_audio_drag.Cancel();
        settings_value_arrow_press=i;
        settings_value_arrow_gesture.Down(x,now,ResumePoint{(*point)[0],(*point)[1]});
        native_mouse_activity.store(true,std::memory_order_relaxed);
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
    }
    if(!button_down&&settings_rows_gesture.Captured()){
      const auto valid=settings_rows_live&&settings_rows_press&&!pointer_block;
      settings_rows_gesture.Up(valid?std::optional(settings_rows_live->labels[*settings_rows_press]):std::nullopt,
        ResumeMs(),valid&&point?std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt);
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(button_down&&!pointer_block&&enabled&&permitted&&point&&settings_rows_live&&
       !adjacent_audio_click.Captured()&&!pause_audio_captured&&!settings_back_gesture.Captured()&&!settings_click_capture.Captured()&&!resume_gesture.Captured()){
      const auto now=ResumeMs();
      const auto& live=*settings_rows_live;
      if(live.proof.Current(now)){
        for(unsigned i=0;i<live.labels.size();++i){
          const auto& x=live.labels[i];const auto& b=x.bounds;
          if((*point)[0]>b.left+.003f&&(*point)[0]<b.right-.003f&&
             (*point)[1]>b.top+.003f&&(*point)[1]<b.bottom-.003f){
            adjacent_audio_click.Cancel();pause_audio_drag.Cancel();
            settings_rows_navigation.Cancel();
            settings_rows_press=i;
            settings_rows_gesture.Down(x,now,ResumePoint{(*point)[0],(*point)[1]});
            native_mouse_activity.store(true,std::memory_order_relaxed);
            event.button=rex::MouseButton::kNone;event.handled=true;return;
          }
        }
      }
    }
#endif
    if(!button_down&&adjacent_audio_click.Captured()&&
       adjacent_audio_click.Up(!pointer_block?adjacent_audio_snapshot:std::nullopt,ResumeMs(),
                               point?(*point)[0]:-1.f,point?(*point)[1]:-1.f)){
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(button_down&&!pointer_block&&enabled&&permitted&&point&&adjacent_audio_snapshot&&
       !pause_audio_captured&&!settings_back_gesture.Captured()&&!settings_click_capture.Captured()&&!resume_gesture.Captured()&&
       adjacent_audio_click.Down(*adjacent_audio_snapshot,ResumeMs(),(*point)[0],(*point)[1])){
#ifdef _WIN32
      settings_rows_navigation.Cancel();
#endif
      native_mouse_activity.store(true,std::memory_order_relaxed);
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(!button_down&&pause_audio_captured){
      pause_audio_captured=false;
      if(!pointer_block&&point&&pause_audio_snapshot)pause_audio_drag.Up(*pause_audio_snapshot,(*point)[0]);
      else pause_audio_drag.Cancel();
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(button_down&&!pointer_block&&point&&pause_audio_snapshot&&!settings_back_gesture.Captured()&&!settings_click_capture.Captured()&&!resume_gesture.Captured()&&
       pause_audio_drag.Down(*pause_audio_snapshot,(*point)[0],(*point)[1])){
#ifdef _WIN32
      settings_rows_navigation.Cancel();
#endif
      pause_audio_captured=true;
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    {
      const auto now=ResumeMs();
      const auto p=point&&!pointer_block?std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt;
      const auto safe=enabled&&permitted&&!pointer_block?settings_back_hit:std::nullopt;
      bool hit=false;
      if(p&&safe&&now>=safe->sampled&&now-safe->sampled<=75){
        const auto& b=safe->bounds;
        hit=p->x>b.left+.003f&&p->x<b.right-.003f&&p->y>b.top+.003f&&p->y<b.bottom-.003f;
      }
      if((button_down&&(settings_back_gesture.Captured()||(hit&&!pause_audio_captured&&!settings_click_capture.Captured()&&!resume_gesture.Captured())))||(!button_down&&settings_back_gesture.Captured())){
        if(button_down){
#ifdef _WIN32
          settings_rows_navigation.Cancel();
#endif
          settings_back_gesture.Down(safe,now,p);
        }
        else settings_back_gesture.Up(safe,now,p);
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
    }
    // Native Settings interprets leftover mouse events as stock menu input.
    // Only consume an otherwise-unused click when a fresh, positively owned
    // Settings drawing and original focus prove the current exclusive surface.
    const auto now_settings=ResumeMs();
    const auto fresh_settings=[&](uint64_t at) {
      return at&&now_settings>=at&&now_settings-at<=75;
    };
    if(!button_down&&pause_settings_blank_captured){
      pause_settings_blank_captured=false;
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    const bool settings_surface=(settings_back_hit&&fresh_settings(settings_back_hit->sampled))||
      (pause_audio_snapshot&&fresh_settings(pause_audio_snapshot->now));
    if(button_down&&(pause_settings_blank_captured||
        (!pointer_block&&enabled&&permitted&&settings_surface&&
         !settings_click_capture.Captured()&&!resume_gesture.Captured()))){
      pause_settings_blank_captured=true;
#ifdef _WIN32
      settings_rows_navigation.Cancel();
#endif
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    {
      const auto now=ResumeMs();
      const auto p=point&&!pointer_block?std::optional<ResumePoint>{{(*point)[0],(*point)[1]}}:std::nullopt;
      const auto scope=enabled&&permitted&&!pointer_block&&!full_auto::IsFullAutoFrontEnd()?selected_resume:std::nullopt;
      const auto context=enabled&&permitted&&!pointer_block&&!full_auto::IsFullAutoFrontEnd()?reachable_settings:std::nullopt;
      const std::optional<SelectedResume> target=context?std::optional(context->target):std::nullopt;
      const auto inside=[&] {
        if(!p||!context||context->focus==PauseFocusRow::settings||
           now<context->target.sampled||now-context->target.sampled>75)return false;
        const auto& b=context->target.bounds;
        return p->x>b.left+.003f&&p->x<b.right-.003f&&p->y>b.top+.003f&&p->y<b.bottom-.003f;
      };
      if((button_down&&(settings_click_capture.Captured()||(!resume_gesture.Captured()&&inside())))||
         (!button_down&&settings_click_capture.Captured())) {
        if(button_down)settings_click_capture.Down(target,now,p);
        else settings_click_capture.Up(target,now,p);
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
      const bool owned=button_down?resume_gesture.Down(scope,now,p):resume_gesture.Up(scope,now,p);
      if(owned){
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
    }


    if(button_down&&SetupSliderEdge(true,pointer_block||!enabled||!permitted,point)){
      native_mouse_activity.store(true,std::memory_order_relaxed);
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    {
      const auto now=TrackMs();
      auto hit=point?setup_arrow_pick.PickTarget(setup_footer_scope,now,(*point)[0],(*point)[1]):std::nullopt;
      if(button_down&&point&&!hit)hit=setup_arrow_pulse.PressHint(setup_footer_scope,now,(*point)[0],(*point)[1]);
      const bool eligible=enabled&&permitted&&!pointer_block;
      const auto px=point?static_cast<int>(event.x):0,py=point?static_cast<int>(event.y):0;
      if(button_down?setup_arrow_gesture.Press(hit,px,py,eligible):setup_arrow_gesture.Release(hit,px,py,now,eligible)){
        native_mouse_activity.store(true,std::memory_order_relaxed);
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
    }
    {
      const auto now=TrackMs();
      const auto hit=point?setup_footer_pick.PickTarget(setup_footer_scope,now,(*point)[0],(*point)[1]):std::nullopt;
      const bool eligible=enabled&&permitted&&!pointer_block;
      const auto px=point?static_cast<int>(event.x):0,py=point?static_cast<int>(event.y):0;
      const bool visible=std::ranges::any_of(kSetupChildFooter,[&](const auto& slot){
        return setup_footer_pick.Current(slot.intent,setup_footer_scope,now).has_value();
      });
      if(setup_footer_pointer.Edge(setup_footer_gesture,button_down,hit,px,py,now,eligible,visible)){
        native_mouse_activity.store(true,std::memory_order_relaxed);
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
    }
    {
      const auto now=TrackMs();
      const auto hit=point?loadout_pick.PickTarget(loadout_scope,now,(*point)[0],(*point)[1]):std::nullopt;
      const bool eligible=enabled&&permitted&&!pointer_block;
      const auto px=point?static_cast<int>(event.x):0,py=point?static_cast<int>(event.y):0;
      const bool visible=std::ranges::any_of(kLoadoutFooters,[&](const auto& slot){
        return loadout_pick.Current(slot.intent,loadout_scope,now).has_value();
      });
      const bool consumed=loadout_pointer.Edge(loadout_gesture,button_down,hit,px,py,now,eligible,visible);
      if(consumed){
        native_mouse_activity.store(true,std::memory_order_relaxed);
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
    }
    {
      const auto now=TrackMs();
      const auto hit=point?car_pick.PickTarget(car_scope,now,(*point)[0],(*point)[1]):std::nullopt;
      const bool eligible=enabled&&permitted&&!pointer_block;
      bool consumed=false;
      if(button_down&&!car_blank_release){
        consumed=car_gesture.Press(hit,static_cast<int>(event.x),static_cast<int>(event.y),eligible);
        const bool visible=std::ranges::any_of(kSoloCarFooters,[&](const auto& f){return car_pick.Current(f.intent,car_scope,now).has_value();});
        if(!consumed&&eligible&&!hit&&visible){
          car_blank_release=true;consumed=true;
        }
      }else if(!button_down){
        consumed=car_gesture.Release(hit,point?static_cast<int>(event.x):0,point?static_cast<int>(event.y):0,now,eligible);
        consumed|=std::exchange(car_blank_release,false);
      }
      if(consumed){
        native_mouse_activity.store(true,std::memory_order_relaxed);
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
    }
    if (event.type == Type::kButtonDown) {
      steam_arcade_click={};
      steam_arcade_press.reset();
      steam_arcade_release.reset();
      if (enabled && !event.handled && !swallowed && !require_release && point &&
          ui && ui->IsFocused() && !ui->IsExclusiveInputActive() &&
          !arcade_press && !arcade_release &&
          track_parent.Press(TrackMs(),(*point)[0],(*point)[1],true)) {
        track_press=point;
        native_mouse_activity.store(true,std::memory_order_relaxed);
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
      auto arc_sample=ArcadeSample(point,Clock::now(),ui && ui->IsFocused() && !ui->IsExclusiveInputActive());
      if (enabled.load(std::memory_order_relaxed) && !event.handled && !swallowed && !require_release && arcade_click.Down(arc_sample)) {
        arcade_press=point;
        arcade_release.reset();
        native_mouse_activity.store(true,std::memory_order_relaxed);
        event.button=rex::MouseButton::kNone; event.handled=true; return;
      }
      if (swallowed || require_release) {
        event.button = rex::MouseButton::kNone;
        event.handled = true;
        return;
      }
      const auto now = Clock::now();
      if (!enabled || !ready || event.handled || !point ||
          !full_auto::IsFullAutoFrontEnd() || !HasUsableCards(now)) return;
      // Consume empty space while the pointer owns the menu so it cannot
      // activate the keyboard-focused card through the PadA binding.
      press = Pick(*point, now);
      native_mouse_activity.store(true, std::memory_order_relaxed);
      swallowed = true;
    } else {
      const bool track_still=track_press&&point&&!event.handled&&ui&&ui->IsFocused()&&
        !ui->IsExclusiveInputActive()&&full_auto::mouse::StillClick((*track_press)[0],(*track_press)[1],
                                                                  (*point)[0],(*point)[1]);
      if (!track_still)track_parent.Drag();
      if(track_parent.Release(TrackMs(),track_still?(*point)[0]:-1.f,track_still?(*point)[1]:-1.f)){
        track_press.reset();
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
      const bool still=arcade_press && point && !event.handled &&
        full_auto::mouse::StillClick((*arcade_press)[0],(*arcade_press)[1],(*point)[0],(*point)[1]);
      if (arcade_click.Up(ArcadeSample(point,Clock::now(),ui && ui->IsFocused() && !ui->IsExclusiveInputActive()),still)) {
        arcade_press.reset();
        arcade_release=still ? point : std::nullopt;
        event.button=rex::MouseButton::kNone; event.handled=true; return;
      }
      if (!swallowed && !require_release) return;
      require_release = false;
      if (swallowed && press && point && ready) {
        const auto hit = Pick(*point, Clock::now());
        if (hit && hit->slot == press->slot && hit->handle == press->handle) pending = hit;
      }
      swallowed = false;
      press.reset();
    }
    event.button = rex::MouseButton::kNone;
    event.handled = true;
  }

  void TrackpadEdge(unsigned edge,float x,float y) {
    rex::InputEvent ev{};
    ev.x=x;ev.y=y;
    const auto p=ClientPoint(ev);
    std::lock_guard lock(mouse_mutex);
    const auto now=Clock::now();
    if(edge==3||!enabled||!permitted||!p||swallowed||require_release||arcade_press||arcade_release){
      steam_arcade_click={};steam_arcade_press.reset();steam_arcade_release.reset();
      steam_press.reset();steam_scene=0;return;
    }
    if(!full_auto::IsFullAutoFrontEnd()){
      const auto state=ArcadeSample(p,now,ui&&ui->IsFocused()&&!ui->IsExclusiveInputActive());
      steam_press.reset();steam_scene=0;
      if(edge==1){
        if(steam_arcade_press||steam_arcade_release){steam_arcade_click={};steam_arcade_press.reset();steam_arcade_release.reset();return;}
        if(steam_arcade_click.Down(state))steam_arcade_press=p;
      }else if(edge==2){
        const bool still=steam_arcade_press&&full_auto::mouse::StillClick((*steam_arcade_press)[0],
            (*steam_arcade_press)[1],(*p)[0],(*p)[1]);
        if(steam_arcade_click.Up(state,still)&&still)steam_arcade_release=p;
        steam_arcade_press.reset();
      }else if(steam_arcade_press&&!full_auto::mouse::StillClick((*steam_arcade_press)[0],
          (*steam_arcade_press)[1],(*p)[0],(*p)[1])){
        steam_arcade_click={};steam_arcade_press.reset();steam_arcade_release.reset();
      }
      return;
    }
    steam_arcade_click={};steam_arcade_press.reset();steam_arcade_release.reset();
    if (!ready || !HasUsableCards(now)) {
      steam_press.reset();steam_scene=0;return;
    }
    if (edge==1) {
      steam_press=Pick(*p,now);
      steam_scene=owner;
    } else if (edge==2) {
      if (steam_press && steam_scene==owner && !pending) {
        const auto hit=Pick(*p,now);
        if (hit && hit->slot==steam_press->slot && hit->handle==steam_press->handle)
          pending=hit;
      }
      steam_press.reset();steam_scene=0;
    }
  }
  rex::ui::IUISystem* ui = nullptr;

 private:
  std::optional<Point> ClientPoint(const rex::InputEvent& event) const {
#ifdef _WIN32
    if (!ui || !ui->IsFocused() || ui->IsExclusiveInputActive() ||
        ui->GetSettings().aspect_ratio.Get() != "stretch") return {};
    const auto window = ui->GetNativeWindow();
    if (!window || window->type != rex::NativeWindow::Type::kWin32 || !window->window) return {};
    RECT rect{};
    if (!GetClientRect(static_cast<HWND>(window->window), &rect)) return {};
    const float w = static_cast<float>(rect.right - rect.left);
    const float h = static_cast<float>(rect.bottom - rect.top);
    // The SDK may letterbox output with a different aspect ratio.
    if (w <= 0 || h <= 0 || std::abs(w / h - 1280.f / 720.f) > 0.005f) return {};
    if (!(event.x >= 0 && event.x < w && event.y >= 0 && event.y < h)) return {};
    return Point{event.x / w, event.y / h};
#else
    return {};
#endif
  }
};

Clock::time_point home_hud_tick;
full_auto::menu::HomeFooterObserver home_footer_observer;
std::uint64_t home_footer_epoch=1;
void InvalidateHomeFooter() {
  home_footer_observer.Invalidate();
  if(home_footer_epoch!=UINT64_MAX)++home_footer_epoch;
}
std::uint64_t HomeFooterMs(Clock::time_point t) {
  return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
      t.time_since_epoch()).count());
}
void ObserveHomeFooterDraw(uint32_t leaf,uint32_t camera,uint32_t adjustment,float alpha) {
  if(!(alpha>=.125f&&alpha<=1.f)||!full_auto::IsFullAutoFrontEnd())return;
  std::lock_guard lock(mouse_mutex);
  const auto now=Clock::now();
  if(!enabled||!permitted||!owner||steam_native_epoch>UINT32_MAX||home_footer_epoch==UINT64_MAX||
     home_hud_tick==Clock::time_point{}||now<home_hud_tick||now-home_hud_tick>100ms)return;
  const auto name=CarStockId(leaf);
  const auto leaf_name=std::string_view(name.data());
  if(leaf_name!="imgButtonBG"&&leaf_name!="text_ButtonText")return;
  std::array<uint32_t,4> ids{};
  auto id=leaf;
  for(auto& node:ids) {
    if(!id||!full_auto::GuestAddress(id,44))return;
    node=id;id=Word(node,40);
  }
  const auto parent=CarStockId(ids[1]),control=CarStockId(ids[2]),root=CarStockId(ids[3]);
  if(std::string_view(root.data())!="mainmenu"||
     !((std::string_view(parent.data())=="A_Button1"&&std::string_view(control.data())=="btnAccept")||
       (std::string_view(parent.data())=="RB_Button"&&std::string_view(control.data())=="btnRB")))return;
  const auto geometry=ProjectCard(leaf,camera,adjustment);
  if(!geometry)return;
  const std::array<full_auto::menu::HomeFooterNode,4> graph{{
      {ids[0],leaf_name},{ids[1],parent.data()},{ids[2],control.data()},{ids[3],root.data()}}};
  home_footer_observer.Observe({owner,ids[3],static_cast<uint32_t>(steam_native_epoch),home_footer_epoch},
      graph,HomeFooterMs(now),true);
}

MenuPointer pointer;
rex::ScopeGuard listener;

void CaptureField(unsigned slot, uint32_t scene, uint32_t field) {
  std::lock_guard lock(mouse_mutex);
  if (owner != scene || slot == 2) {
    owner = scene;
    if (steam_native_epoch!=UINT64_MAX) ++steam_native_epoch;
    home_hud_tick={};
    InvalidateHomeFooter();
    cards = {};
    ready = false;
    CancelPointer();
  }
  cards[slot] = {};
  cards[slot].field = field;
}

}  // namespace

namespace full_auto {
std::optional<menu::NativePromptScope> SampleHomeNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch) {
#ifdef _WIN32
  if(!enabled||!title_epoch||!binding_epoch||!ui.IsFocused()||ui.IsExclusiveInputActive()||
     !IsFullAutoFrontEnd())return {};
  const auto win=ui.GetNativeWindow();
  if(!win||win->type!=rex::NativeWindow::Type::kWin32||!win->window)return {};
  const auto hwnd=static_cast<HWND>(win->window);RECT client{};
  if(!GetClientRect(hwnd,&client)||client.right<=client.left||client.bottom<=client.top)return {};
  std::lock_guard lock(mouse_mutex);
  if(!enabled||!permitted||!owner||!steam_native_epoch||steam_native_epoch>UINT32_MAX)return {};
  const auto scene=menu::EncodeHomeFooterScene(home_footer_epoch);
  if(!scene||!home_footer_observer.Current(owner,static_cast<std::uint32_t>(steam_native_epoch),
      home_footer_epoch,HomeFooterMs(home_hud_tick),HomeFooterMs(Clock::now()),true))return {};
  return menu::NativePromptScope{title_epoch,*scene,reinterpret_cast<std::uintptr_t>(hwnd),
      steam_native_epoch,binding_epoch,steam_native_epoch};
#else
  (void)ui;(void)title_epoch;(void)binding_epoch;return {};
#endif
}
std::optional<menu::NativePromptScope> SampleCarNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch) {
#ifdef _WIN32
  if(!enabled||!title_epoch||!binding_epoch||!ui.IsFocused()||ui.IsExclusiveInputActive())return {};
  const auto native=ui.GetNativeWindow();
  if(!native||native->type!=rex::NativeWindow::Type::kWin32||!native->window)return {};
  const auto hwnd=static_cast<HWND>(native->window);RECT client{};
  if(!GetClientRect(hwnd,&client)||client.right<=client.left||client.bottom<=client.top)return {};
  std::lock_guard lock(mouse_mutex);
  if(!enabled||!permitted||!car_scope.receiver||!car_scope.root||!car_scope.generation||car_scope.generation>menu::kHomeFooterPayload||!steam_native_epoch)return {};
  const auto at=TrackMs();
  // Reuse the stock-owned, current draw lease; never read guest state from the
  // host UI poll and never turn a menu name alone into a rendering permission.
  for(const auto& role:kSoloCarFooters) {
    if(!car_pick.Current(role.intent,car_scope,at))return {};
  }
  return menu::NativePromptScope{title_epoch,car_scope.generation,
    reinterpret_cast<std::uintptr_t>(hwnd),steam_native_epoch,binding_epoch,steam_native_epoch};
#else
  (void)ui;(void)title_epoch;(void)binding_epoch;return {};
#endif
}


std::optional<menu::NativePromptScope> SampleTrackNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch) {
#ifdef _WIN32
  if(!enabled||!title_epoch||!binding_epoch||!ui.IsFocused()||ui.IsExclusiveInputActive())return {};
  const auto native=ui.GetNativeWindow();
  if(!native||native->type!=rex::NativeWindow::Type::kWin32||!native->window)return {};
  const auto hwnd=static_cast<HWND>(native->window);RECT client{};
  if(!GetClientRect(hwnd,&client)||client.right<=client.left||client.bottom<=client.top)return {};
  std::lock_guard lock(mouse_mutex);
  const auto g=setup_footer_scope.generation;
  if(!enabled||!permitted||!setup_footer_scope.receiver||!setup_footer_scope.root||
      setup_footer_scope.root!=track_child_root||!g||
      g>=(menu::kTrackFooterSceneDiscriminant>>2)||!steam_native_epoch)return {};
  const auto at=TrackMs();
  for(const auto& role:kSetupChildFooter) {
    if(!setup_footer_pick.Current(role.intent,setup_footer_scope,at))return {};
  }
  const auto scene=menu::kTrackFooterSceneDiscriminant|(g<<2)|2u;
  return menu::NativePromptScope{title_epoch,scene,reinterpret_cast<std::uintptr_t>(hwnd),
     steam_native_epoch,binding_epoch,steam_native_epoch};
#else
  (void)ui;(void)title_epoch;(void)binding_epoch;return {};
#endif
}
std::optional<menu::NativePromptScope> SampleLoadoutNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch) {
#ifdef _WIN32
  if(!enabled||!title_epoch||!binding_epoch||!ui.IsFocused()||ui.IsExclusiveInputActive())return {};
  const auto native=ui.GetNativeWindow();
  if(!native||native->type!=rex::NativeWindow::Type::kWin32||!native->window)return {};
  const auto hwnd=static_cast<HWND>(native->window);RECT client{};
  if(!GetClientRect(hwnd,&client)||client.right<=client.left||client.bottom<=client.top)return {};
  std::lock_guard lock(mouse_mutex);
  const auto g=loadout_scope.generation;
  if(!enabled||!permitted||!loadout_scope.receiver||!loadout_scope.root||
      !g||
      g>=(menu::kTrackFooterSceneDiscriminant>>2)||!steam_native_epoch)return {};
  const auto at=TrackMs();
  // The observed mode had all three native Loadout footer actions. In a
  // mode without an owned Settings footer, leave the entire page stock
  // pending separate visible two-role evidence. Do not inspect guest state
  // on the host poll or infer Settings by stock texture identity alone.
  for(const auto& role:kLoadoutFooters) {
    if(!loadout_pick.Current(role.intent,loadout_scope,at))return {};
  }
  const auto scene=menu::kTrackFooterSceneDiscriminant|(g<<2)|3u;
  return menu::NativePromptScope{title_epoch,scene,reinterpret_cast<std::uintptr_t>(hwnd),
     steam_native_epoch,binding_epoch,steam_native_epoch};
#else
  (void)ui;(void)title_epoch;(void)binding_epoch;return {};
#endif
}

std::optional<menu::NativePromptScope> SamplePauseSettingsNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch) {
#ifdef _WIN32
  if(!enabled||!title_epoch||!binding_epoch||!ui.IsFocused()||ui.IsExclusiveInputActive()||
     IsFullAutoFrontEnd())return {};
  const auto native=ui.GetNativeWindow();
  if(!native||native->type!=rex::NativeWindow::Type::kWin32||!native->window)return {};
  const auto hwnd=static_cast<HWND>(native->window);RECT client{};
  if(!GetClientRect(hwnd,&client)||client.right<=client.left||client.bottom<=client.top)return {};
  std::lock_guard lock(mouse_mutex);
  const auto& p=settings_back_owner;
  constexpr auto page_discriminant=std::uint64_t{1}<<62;
  if(!enabled||!permitted||!p.receiver||!p.root||!p.tid||!p.epoch||
      p.epoch>menu::kHomeFooterPayload||!steam_native_epoch||p.viewport!=steam_native_epoch)return {};
  const auto now=ResumeMs();
  const auto select=settings_back_bindings[0],back=settings_back_bindings[1];
  const auto& a=settings_select_visuals[0];const auto& b=settings_back_visuals[0];
  // These snapshots were recorded by two different typed stock render
  // branches on the same Settings owner. Do not inspect title memory during
  // the host poll or borrow a lease from the parent Pause screen.
  if(!select||!back||select==back||!a.leaf||!b.leaf||a.leaf==b.leaf||
     !a.draw.Lookup({p.receiver,p.root,select,a.leaf,p.epoch},now)||
     !b.draw.Lookup({p.receiver,p.root,back,b.leaf,p.epoch},now))return {};
  return menu::NativePromptScope{title_epoch,page_discriminant|p.epoch,
      reinterpret_cast<std::uintptr_t>(hwnd),steam_native_epoch,binding_epoch,steam_native_epoch};
#else
  (void)ui;(void)title_epoch;(void)binding_epoch;return {};
#endif
}

std::optional<menu::NativePromptScope> SamplePauseMainSelectNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch) {
#ifdef _WIN32
  if(!enabled||!title_epoch||!binding_epoch||!ui.IsFocused()||ui.IsExclusiveInputActive()||
      IsFullAutoFrontEnd())return {};
  const auto win=ui.GetNativeWindow();
  if(!win||win->type!=rex::NativeWindow::Type::kWin32||!win->window)return {};
  const auto hwnd=static_cast<HWND>(win->window);RECT client{};
  if(!GetClientRect(hwnd,&client)||client.right<=client.left||client.bottom<=client.top)return {};
  std::lock_guard lock(mouse_mutex);
  if(!enabled||!permitted||!selected_resume||!steam_native_epoch)return {};
  const auto selected=*selected_resume;
  const auto& k=selected.key;
  const auto now=ResumeMs();
  if(!k.receiver||k.receiver!=stock_pause_receiver||!k.root||!k.child||!k.leaf||
     !k.generation||k.generation>=(std::uint64_t{1}<<60)||now<selected.sampled||
     now-selected.sampled>100)return {};
  bool current=false;
  for(const auto& v:stock_pause_pointer_visuals)
    if(v.leaf==k.leaf&&v.draw.Lookup(k,now)){current=true;break;}
  if(!current)return {};
  // The original Pause menu witnessed Select only. Never borrow Settings Back.
  const auto scene=(std::uint64_t{3}<<62)|(k.generation<<2);
  return menu::NativePromptScope{title_epoch,scene,reinterpret_cast<std::uintptr_t>(hwnd),
      steam_native_epoch,binding_epoch,steam_native_epoch};
#else
  (void)ui;(void)title_epoch;(void)binding_epoch;return {};
#endif
}

std::optional<menu::NativePromptScope> SampleArcadeBackNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch) {
#ifdef _WIN32
  if(!enabled||!title_epoch||!binding_epoch||!ui.IsFocused()||ui.IsExclusiveInputActive())return {};
  const auto native=ui.GetNativeWindow();
  if(!native||native->type!=rex::NativeWindow::Type::kWin32||!native->window)return {};
  const auto hwnd=static_cast<HWND>(native->window);RECT client{};
  if(!GetClientRect(hwnd,&client)||client.right<=client.left||client.bottom<=client.top)return {};
  std::lock_guard lock(mouse_mutex);
  const auto& menu=arcade_menu;
  const auto now=Clock::now();
  const auto fresh=[now](Clock::time_point stamp){
    return stamp!=Clock::time_point{} && now>=stamp && now-stamp<=100ms;
  };
  const auto g=menu.owner.generation;
  const bool fresh_named_other=fresh(menu.focused_other_arcade_card);
  constexpr auto page_discriminant=std::uint64_t{1}<<63;
  if(!enabled||!permitted||!menu.owner.scene||!menu.owner.root||!menu.owner.resolved_root||
     !menu.owner.sender||!menu.owner.resolved_sender||!menu.frame||menu.stable<2||!steam_native_epoch||
     !g||g>=(page_discriminant>>2)||!fresh(menu.root_ready)||!fresh(menu.back_stamp)||
     !fresh(menu.owned_stamp)||(!fresh(menu.point_stamp)&&!fresh_named_other))return {};
  // After focus moves away from Point-to-Point its old art can disappear.
  // Only another positively proven card's own recent draw can replace that
  // unrelated sibling condition. The root and Back gate remain mandatory.
  const auto accept=(fresh_named_other||(menu.point_stable>=2&&fresh(menu.point_stamp)&&
      fresh(menu.focused_arcade_accept)))&&g<(std::uint64_t{1}<<60);
  const auto scene=page_discriminant|(g<<2)|(accept?0u:1u);
  // Back remains available for the earlier exact stock root, while Accept
  // additionally requires the currently proven stock card focus. Dim RB, card
  // art and inset highlights never participate in the replacement mask.
  return menu::NativePromptScope{title_epoch,scene,reinterpret_cast<std::uintptr_t>(hwnd),
      steam_native_epoch,binding_epoch,steam_native_epoch};
#else
  (void)ui;(void)title_epoch;(void)binding_epoch;return {};
#endif
}

void InstallNativeMouse(rex::ui::IUISystem& ui) {
  pointer.ui = &ui;
  listener = ui.AddEventListener(pointer);
  enabled.store(true, std::memory_order_relaxed);
}

void RemoveNativeMouse() {
  enabled.store(false, std::memory_order_relaxed);
  listener = {};
  pointer.ui = nullptr;
  ResetNativeMouse();
}

void ResetNativeMouse() {
  last_exact_in_race_menu_paint.store(0,std::memory_order_relaxed);
  std::lock_guard lock(mouse_mutex);
  owner = 0;
  if (steam_native_epoch!=UINT64_MAX) ++steam_native_epoch;
  home_hud_tick={};
  InvalidateHomeFooter();
  ready = false;
  native_mouse_activity.store(false, std::memory_order_relaxed);
  cards = {};
  arcade_menu={};
  CancelPointer();
}

bool IsNativeHomeHudReady() {
  std::lock_guard lock(mouse_mutex);
  const auto now=Clock::now();
  return owner && home_hud_tick!=Clock::time_point{} && now>=home_hud_tick &&
    now-home_hud_tick<=100ms && IsFullAutoFrontEnd();
}

unsigned long long SteamNativeHomeScope() {
  std::lock_guard lock(mouse_mutex);
  const auto now=Clock::now();
  if(!permitted)return 0;
  if(IsFullAutoFrontEnd()){
    return owner&&steam_native_epoch<UINT64_MAX/2&&home_hud_tick!=Clock::time_point{}&&
      now>=home_hud_tick&&now-home_hud_tick<=100ms?steam_native_epoch*2:0;
  }
  return arcade_menu.owner.scene&&arcade_menu.owner.generation<UINT64_MAX/2&&arcade_menu.root_ready!=Clock::time_point{}&&
      now>=arcade_menu.root_ready&&now-arcade_menu.root_ready<=100ms&&
      now>=arcade_menu.owned_stamp&&now-arcade_menu.owned_stamp<=100ms?
      arcade_menu.owner.generation*2+1:0;
}

void ApplySteamNativePointer(unsigned edge,float x,float y) {
  pointer.TrackpadEdge(edge,x,y);
}

bool HasNativeInRaceMenuShownRecently() {
  const auto at=last_exact_in_race_menu_paint.load(std::memory_order_relaxed);
  const auto now=ResumeMs();
  return at&&now>=at&&now-at<=160;
}
bool TakeNativeMouseActivity() {
  return native_mouse_activity.exchange(false, std::memory_order_relaxed);
}

void UpdateNativeMouseFocus(bool allowed) {
  std::lock_guard lock(mouse_mutex);
  if(!allowed&&permitted)InvalidatePointerSurface();
  permitted=allowed;
}
}  // namespace full_auto

void FullAutoBindCard2(PPCRegister& scene, PPCRegister& field) { CaptureField(2, scene.u32, field.u32); }
void FullAutoBindCard3(PPCRegister& scene, PPCRegister& field) { CaptureField(3, scene.u32, field.u32); }
void FullAutoBindCard0(PPCRegister& scene, PPCRegister& field) { CaptureField(0, scene.u32, field.u32); }
void FullAutoBindCard1(PPCRegister& scene, PPCRegister& field) { CaptureField(1, scene.u32, field.u32); }
void FullAutoBindCard4(PPCRegister& scene, PPCRegister& field) { CaptureField(4, scene.u32, field.u32); }

void FullAutoNoteMenuElement(PPCRegister& element, PPCRegister& camera) {
  if (!enabled.load(std::memory_order_relaxed)) return;
  drawn_element = element.u32;
  drawn_camera = camera.u32;
}

void FullAutoCheckMenuWorld(PPCRegister& camera, PPCRegister& matrix) {
  if (camera.u32 == drawn_camera && matrix.u32 >= 160 &&
      matrix.u32 - 160 == drawn_element) return;
  drawn_element = 0;
  drawn_camera = 0;
}

namespace {
full_auto::submenu::ArcadeBinding rendered_arcade{};
std::array<uint32_t,full_auto::arcade::rules.size()> arcade_named_cards{};
uint32_t arcade_lookup_root{};
std::optional<unsigned> ExactArcadeSlot(uint32_t table,uint32_t bytes,uint32_t handle) {
  if(!handle||!table||bytes<12||bytes>16*12||bytes%12||!full_auto::GuestAddress(table,8+bytes))return {};
  std::optional<unsigned> slot;
  for(unsigned i=0;i<bytes/12;++i){
    const auto one=Word(table,8+i*12);
    if(one!=handle)continue;
    if(slot)return {};
    slot=i;
  }
  return slot;
}
full_auto::arcade::CardQuad ToArcadeCard(const Quad& q) {
  full_auto::arcade::CardQuad result{};
  for(unsigned i=0;i<q.size();++i)result[i]={q[i][0],q[i][1]};
  return result;
}
Clock::time_point arcade_bound_at{};
std::mutex arcade_binding_mutex;
void ObserveArcadeProjection(uint32_t drawn, uint32_t camera, uint32_t adjust) {
  std::lock_guard lock(arcade_binding_mutex);
  const auto now=Clock::now();
  // This is one owned render sample, not a native input-ready/foreground assertion.
  if (!rendered_arcade.receiver || !rendered_arcade.point_handle ||
      arcade_bound_at==Clock::time_point{} || now-arcade_bound_at<1500ms) return;
  const auto& binding=rendered_arcade;
  const auto table=Word(binding.receiver,16);
  const auto bytes=Word(table,4);
  if (!table || bytes<12 || bytes>16*12 || bytes%12 ||
      !full_auto::GuestAddress(table,8+bytes)) return;
  bool has_point=false;
  for (uint32_t offset=8; offset<8+bytes; offset+=12)
    if (Word(table,offset)==binding.point_handle) {
      if (has_point) return;
      has_point=true;
    }
  if (!has_point) return;
  auto current=binding;
  current.root_handle=Word(binding.receiver,4);
  current.back_handle=Word(binding.receiver,12);
  const full_auto::submenu::ArcadeElements elements{
    ResolveElement(binding.root_handle),ResolveElement(binding.cards_root_handle),
    ResolveElement(binding.back_handle),ResolveElement(binding.point_handle)};
  std::array<uint32_t,24> parents{};
  unsigned count=0;
  for (auto element=drawn;element && count<parents.size();element=Word(element,40))
    parents[count++]=element;
  const auto identity=full_auto::submenu::MatchArcadeVisual(binding,current,elements,
                                                           std::span{parents.data(),count});
  if (!identity) {
    using namespace full_auto::arcade;
    using full_auto::submenu::HasAncestor;
    const std::span path{parents.data(),count};
    if(current.root_handle!=binding.root_handle||current.back_handle!=binding.back_handle||
       !HasAncestor(path,elements.root)||!HasAncestor(path,elements.cards_root)||
       HasAncestor(path,elements.back)||Float(drawn,12)!=117.f||Float(drawn,16)!=117.f)return;
    unsigned winner=UINT32_MAX;
    uint32_t handle{},leaf{};
    for(unsigned i=0;i<arcade_named_cards.size();++i){
      if(rules[i].card==full_auto::arcade::Card::PointToPoint)continue; // Preserve the proven separate route.
      const auto named=arcade_named_cards[i];
      if(!ExactArcadeSlot(table,bytes,named))continue;
      const auto node=ResolveElement(named);
      if(node==elements.root||node==elements.cards_root||node==elements.back||node==elements.point||
         !HasAncestor(path,node))continue;
      const auto limit=parents.begin()+std::min(8u,count);
      const auto leaf_at=std::find(parents.begin(),limit,node);
      const auto root_at=std::find(leaf_at,parents.begin()+count,elements.cards_root);
      if(leaf_at==limit||root_at==parents.begin()+count||root_at==leaf_at)continue;
      if(std::find(root_at,parents.begin()+count,elements.root)==parents.begin()+count||winner!=UINT32_MAX)return;
      winner=i;handle=named;leaf=node;
    }
    if(winner==UINT32_MAX)return;
    const auto visual=ProjectCard(drawn,camera,adjust);
    const auto control=ProjectCard(leaf,camera,adjust);
    if(!visual||!control)return;
    std::lock_guard mouse_lock(mouse_mutex);
    if(!arcade_menu.extras||arcade_menu.owner.scene!=binding.receiver||arcade_menu.owner.root!=binding.root_handle||
       arcade_menu.owner.resolved_root!=elements.root||arcade_menu.owner.resolved_sender!=elements.back)return;
    const auto ms=static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count());
    (void)arcade_menu.extras->Observe({{rules[winner].card,binding.receiver,binding.cards_root_handle,handle,
      leaf,arcade_menu.owner.generation},ToArcadeCard(*control),ToArcadeCard(*visual),ms},ms);
    return;
  }
  const uint32_t expected=*identity==full_auto::submenu::ArcadeVisual::kBack ? elements.back : elements.point;
  if (std::find(parents.begin(),parents.begin()+std::min(8u,count),expected)==parents.begin()+std::min(8u,count)) return;
  const auto quad=ProjectCard(drawn,camera,adjust);
  const auto owner=ProjectCard(expected,camera,adjust);
  if (!quad || !owner) return;
  {
        std::lock_guard mouse_lock(mouse_mutex);
        if (arcade_menu.owner.scene==binding.receiver && arcade_menu.owner.root==binding.root_handle &&
            arcade_menu.owner.sender==binding.back_handle) {
          if (arcade_menu.owner.resolved_root!=elements.root || arcade_menu.owner.resolved_sender!=elements.back) {
            arcade_menu.owner.resolved_root=elements.root;
            arcade_menu.owner.resolved_sender=elements.back;
            arcade_menu.owner.generation=++arcade_generation;
            arcade_menu.focused_arcade_accept={};
            arcade_menu.focused_other_arcade_card={};
            arcade_menu.extras.emplace(binding.receiver,binding.cards_root_handle,arcade_menu.owner.generation);
            arcade_click.Cancel();
            arcade_press.reset();
            arcade_release.reset();
            arcade_menu.stable=0;
            arcade_menu.root_ready={};
          }
          if (*identity==full_auto::submenu::ArcadeVisual::kBack) {
            if (Float(drawn,12)!=234.f || Float(drawn,16)!=50.f) return;
            arcade_menu.owned_stamp=now;
            // This stock title focus is read only in the render callback,
            // after the registered Arcade root and exact Back draw match.
            // Accept follows the one currently focused stock card only. Its
            // metadata, owner and visual draw must all still be current.
            const auto focus=full_auto::menu::StockReceiverForSeat(true,0,[](uint32_t n)->std::optional<uint32_t>{
              return full_auto::GuestAddress(n,4)?std::optional(Word(n)):std::nullopt;
            },[](uint32_t h)->std::optional<uint32_t>{
              const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;
            });
            const auto parent=[](uint32_t n){return Word(n,40);};
            std::optional<full_auto::arcade::OwnedCard> current_card;
            bool ambiguous=false;
            if(focus&&elements.root&&elements.cards_root&&elements.back&&
               WithinCarScene(elements.cards_root,elements.root,parent)&&
               !WithinCarScene(focus->element,elements.back,parent)){
              for(unsigned i=0;i<arcade_named_cards.size();++i){
                const auto sender=arcade_named_cards[i];
                if(!sender||!ExactArcadeSlot(table,bytes,sender))continue;
                const auto node=ResolveElement(sender);
                if(!node||node==elements.root||node==elements.cards_root||node==elements.back||
                   !WithinCarScene(node,elements.cards_root,parent)||
                   !WithinCarScene(focus->element,node,parent))continue;
                if(current_card){ambiguous=true;break;}
                current_card=full_auto::arcade::OwnedCard{full_auto::arcade::rules[i].card,
                  binding.receiver,binding.cards_root_handle,sender,node,arcade_menu.owner.generation};
              }
            }
            const auto ms=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count());
            const bool eligible=!ambiguous&&current_card&&(
              (current_card->card==full_auto::arcade::Card::PointToPoint&&
               current_card->sender==binding.point_handle&&current_card->element==elements.point)||
              (arcade_menu.extras&&arcade_menu.extras->CurrentFooterCard(*current_card,ms)));
            arcade_menu.focused_arcade_accept=eligible?now:Clock::time_point{};
            arcade_menu.focused_other_arcade_card=eligible&&current_card->card!=full_auto::arcade::Card::PointToPoint
                ?now:Clock::time_point{};
            bool same=now-arcade_menu.back_stamp<=100ms;
            for (unsigned i=0;i<4 && same;++i) {
              for(unsigned j=0;j<2;++j)
                same &= std::abs((*quad)[i][j]-arcade_menu.visual[i][j])<.002f &&
                        std::abs((*owner)[i][j]-arcade_menu.control[i][j])<.002f;
            }
            if (!same) arcade_menu.stable=0;
            else if(now-arcade_menu.back_stamp>=5ms) arcade_menu.stable=std::min(2u,arcade_menu.stable+1);
            if (!same || now-arcade_menu.back_stamp>=5ms) {
              arcade_menu.back_stamp=now;
              arcade_menu.visual=*quad;
              arcade_menu.control=*owner;
              ++arcade_menu.frame;
            }
          } else if (Float(drawn,12)==117.f && Float(drawn,16)==117.f) {
            // Two stock leaves have equal declared dimensions. Only the outer
            // card matches the exact control footprint. The animated inset
            // highlight is observed but must not displace the stable hitbox.
            const auto area=[](const Quad& q) {
              return std::abs(Cross(q[0],q[1],q[2]))+std::abs(Cross(q[0],q[2],q[3]));
            };
            const float parent_area=area(*owner), leaf_area=area(*quad);
            if (parent_area<=.0001f || leaf_area<parent_area*.90f || leaf_area>parent_area*1.20f) return;
            bool same=arcade_menu.point_sender==binding.point_handle &&
              arcade_menu.point_element==elements.point && now-arcade_menu.point_stamp<=100ms;
            for (unsigned i=0;i<4 && same;++i)
              for (unsigned j=0;j<2;++j)
                same &= std::abs((*quad)[i][j]-arcade_menu.point_visual[i][j])<.002f &&
                  std::abs((*owner)[i][j]-arcade_menu.point[i][j])<.002f;
            if (!same) arcade_menu.point_stable=0;
            else if (now-arcade_menu.point_stamp>=5ms) arcade_menu.point_stable=std::min(2u,arcade_menu.point_stable+1);
            if (!same || now-arcade_menu.point_stamp>=5ms) {
              arcade_menu.point_sender=binding.point_handle;
              arcade_menu.point_element=elements.point;
              arcade_menu.point=*owner;
              arcade_menu.point_visual=*quad;
              arcade_menu.point_stamp=now;
            }
          }
        }
      }
}
}

void FullAutoSampleMenuCamera(PPCContext& context) {
  if (!enabled.load(std::memory_order_relaxed)) return;
  const auto drawn = std::exchange(drawn_element, 0u);
  const auto opacity_leaf=std::exchange(stock_opacity_element,0u);
  if (!drawn || drawn_camera != context.r31.u32) return;
  // The camera uploader has the adjustment matrix at caller SP + 80.
  const uint32_t adjustment = context.r1.u32 + rex::ppc::kRedZone + 80;
  const uint32_t camera = context.r31.u32;
  ObserveArcadeProjection(drawn,camera,adjustment);
  if(opacity_leaf==drawn)ObserveHomeFooterDraw(drawn,camera,adjustment,stock_opacity);
#ifdef _WIN32
  if(opacity_leaf==drawn){
    ObserveResumeDraw(drawn,camera,adjustment,stock_opacity);
    ObserveSettingsBackArt(drawn,camera,adjustment,stock_opacity);
    ObserveSettingsSelectArt(drawn,camera,adjustment,stock_opacity);
    ObserveAllSettingsRowArt(drawn,camera,adjustment,stock_opacity);
    ObserveSettingsValueArrow(drawn,camera,adjustment,stock_opacity);
    ObserveDirtyModalChoice(drawn,camera,adjustment,stock_opacity);
    ObservePauseAudioArt(drawn,camera,adjustment,stock_opacity);
  }
#endif
  {

    const auto alpha_element=std::exchange(track_alpha_element,0u);
    if(alpha_element==drawn)SetupSliderObserve(drawn,camera,adjustment,track_alpha);
    // This exact stock arrow pulses below the footer text threshold.
    // Only a fresh rendered nonzero 8-bit alpha step counts; other menus keep their threshold.
    if(alpha_element==drawn&&track_alpha>=1.f/255.f&&track_alpha<=1.f&&
       std::string_view(CarStockId(drawn).data())=="arrow"){
      std::lock_guard lock(mouse_mutex);
      for(const auto side:{CarFooterIntent::accept,CarFooterIntent::back}) {
        uint32_t row{};
        const auto control=TrackSetupOpponentArrow(drawn,side,&row);
        if(!control)continue;
        if(track_arrow_focus_row!=row) {
          setup_arrow_pick.PublishScope({});setup_arrow_pulse.PublishScope({});
          setup_arrow_gesture.Invalidate();
          track_arrow_focus_row=row;
        }
        const auto q=ProjectCard(control,camera,adjustment);
        if(q&&std::abs((*q)[0][1]-(*q)[1][1])<.0005f&&std::abs((*q)[2][1]-(*q)[3][1])<.0005f&&
              std::abs((*q)[0][0]-(*q)[3][0])<.0005f&&std::abs((*q)[1][0]-(*q)[2][0])<.0005f){
          setup_arrow_pick.PublishScope(setup_footer_scope);
          setup_arrow_pulse.PublishScope(setup_footer_scope);
          const CarFooterShape shape{setup_footer_scope,control,drawn,TrackMs(),
             {(*q)[0][0],(*q)[0][1],(*q)[2][0],(*q)[2][1]},true,true,false};
          if(setup_arrow_pick.Observe(side,shape))setup_arrow_pulse.Observe(side,shape,track_alpha);
        }
      }
    }

    if(alpha_element==drawn&&track_alpha>=.125f&&track_alpha<=1.f&&
       Float(drawn,12)==234.f&&Float(drawn,16)==50.f&&
       std::string_view(CarStockId(drawn).data())=="imgButtonBG") {
      std::lock_guard lock(mouse_mutex);
      for(const auto& slot:kSetupChildFooter) {
        const auto sender=TrackSetupChildFooterSender(slot,drawn);
        if(!sender)continue;
        const auto q=ProjectCard(drawn,camera,adjustment);
        if(q&&std::abs((*q)[0][1]-(*q)[1][1])<.0005f&&std::abs((*q)[2][1]-(*q)[3][1])<.0005f&&
              std::abs((*q)[0][0]-(*q)[3][0])<.0005f&&std::abs((*q)[1][0]-(*q)[2][0])<.0005f){
          setup_footer_pick.PublishScope(setup_footer_scope);
          setup_footer_pick.Observe(slot.intent,{setup_footer_scope,sender,drawn,TrackMs(),
             {(*q)[0][0],(*q)[0][1],(*q)[2][0],(*q)[2][1]},true,true,false});
        }
      }
    }

    if(alpha_element==drawn&&track_alpha>=.125f&&track_alpha<=1.f&&
       std::string_view(CarStockId(drawn).data())=="imgButtonBG") {
      std::lock_guard lock(mouse_mutex);
      for(const auto& slot:kLoadoutFooters) {
        const auto sender=LoadoutFooterSender(slot,drawn);
        if(!sender)continue;
        const auto q=ProjectCard(drawn,camera,adjustment);
        if(q&&std::abs((*q)[0][1]-(*q)[1][1])<.0005f&&std::abs((*q)[2][1]-(*q)[3][1])<.0005f&&
              std::abs((*q)[0][0]-(*q)[3][0])<.0005f&&std::abs((*q)[1][0]-(*q)[2][0])<.0005f) {
          loadout_pick.PublishScope(loadout_scope);
          loadout_pick.Observe(slot.intent,{loadout_scope,sender,drawn,TrackMs(),
            {(*q)[0][0],(*q)[0][1],(*q)[2][0],(*q)[2][1]},true,true,false});
        }
      }
    }
    if(alpha_element==drawn&&track_alpha>=.125f&&track_alpha<=1.f&&
       Float(drawn,12)==234.f&&Float(drawn,16)==50.f){
      std::lock_guard lock(mouse_mutex);
      if(car_scope.receiver&&car_scope.ui_thread==GetCurrentThreadId()&&
         std::string_view(CarStockId(drawn).data())=="imgButtonBG"){
        constexpr std::array<std::string_view,4> glyphs={"A_Button1","B_Button1","X_Button1","RB_Button"};
        const auto glyph=CarStockId(Word(drawn,40));
        const auto it=std::ranges::find(glyphs,std::string_view(glyph.data()));
        if(it!=glyphs.end()){
          const auto j=static_cast<unsigned>(it-glyphs.begin());
          const auto& f=kSoloCarFooters[j];
          if(CarFooterOwned(f.intent,drawn)){
            const auto q=ProjectCard(drawn,camera,adjustment);
            if(q&&std::abs((*q)[0][1]-(*q)[1][1])<.0005f&&std::abs((*q)[2][1]-(*q)[3][1])<.0005f&&
                  std::abs((*q)[0][0]-(*q)[3][0])<.0005f&&std::abs((*q)[1][0]-(*q)[2][0])<.0005f){
              car_pick.PublishScope(car_scope);
              car_pick.Observe(f.intent,{car_scope,car_senders[j],drawn,TrackMs(),
                    {(*q)[0][0],(*q)[0][1],(*q)[2][0],(*q)[2][1]},true,true,false});
            }
          }
        }
      }
    }
    if(alpha_element==drawn&&Float(drawn,12)==234.f&&Float(drawn,16)==50.f) {
      std::lock_guard lock(mouse_mutex);
      if(track_opener&&track_thread==GetCurrentThreadId()) {
        const auto owner=*track_opener;
        const auto root=ResolveElement(owner.root);
        const auto sender=ResolveElement(owner.sender);
        const auto q=ProjectCard(drawn,camera,adjustment);
        const auto c=ProjectCard(sender,camera,adjustment);
        bool has_sender=false,owned=false;
        auto w=drawn;
        for(unsigned i=0;w&&i<16;++i,w=Word(w,40)) {
          has_sender|=w==sender;
          if(w==root){owned=has_sender;break;}
        }
        if(owned&&q&&c&&std::ranges::all_of(*q,[&](const auto& pt){return Inside(*c,pt,-.001f);})&&
           std::abs((*q)[0][1]-(*q)[1][1])<.0005f&&std::abs((*q)[2][1]-(*q)[3][1])<.0005f&&
           std::abs((*q)[0][0]-(*q)[3][0])<.0005f&&std::abs((*q)[1][0]-(*q)[2][0])<.0005f)
          track_art.Observe({owner,sender,drawn,track_epoch,TrackMs(),true,234,50,track_alpha,
            {(*q)[0][0],(*q)[0][1],(*q)[2][0],(*q)[2][1]}});
      }
    }
  }
  // The verified card artwork is the 117x117 grandchild of the button.
  // Other descendants include highlights and labels with different geometry.
  if (Float(drawn, 12) != 117.0f || Float(drawn, 16) != 117.0f) return;
  const uint32_t parent = Word(Word(drawn, 40), 40);
  if (!parent) return;
  std::lock_guard lock(mouse_mutex);
  if (!enabled || !ready) return;
  const auto now = Clock::now();
  const auto it = std::ranges::find(cards, parent, &Card::element);
  if (it == cards.end()) return;
  auto& card = *it;
  const auto quad = ProjectCard(drawn, camera, adjustment);
  const auto parent_quad = ProjectCard(parent, camera, adjustment);
  if (!quad || !parent_quad) return;
  bool settled = now - card.stamp < 100ms;
  for (unsigned i = 0; i < 4 && settled; ++i) {
    settled &= std::hypot((*quad)[i][0] - card.quad[i][0], (*quad)[i][1] - card.quad[i][1]) < 0.002f;
    settled &= std::hypot((*parent_quad)[i][0] - card.parent_quad[i][0],
                          (*parent_quad)[i][1] - card.parent_quad[i][1]) < 0.002f;
  }
  if (!settled) card.stable = 0;
  else if (now - card.stamp >= 8ms) card.stable = std::min(2u, card.stable + 1);
  else return;
  card.quad = *quad;
  card.parent_quad = *parent_quad;
  card.stamp = now;
}

namespace {
void DrainArcadeBack(const PPCContext& context) {
  static thread_local bool inside_owned_dispatch=false;
  if (inside_owned_dispatch || full_auto::IsFullAutoFrontEnd()) return;
  full_auto::submenu::BackOwner current{};
  {
    std::lock_guard lock(mouse_mutex);
    const auto now=Clock::now();
    if (!permitted || !arcade_menu.owner.scene || arcade_menu.thread!=GetCurrentThreadId() ||
        context.r3.u32!=arcade_menu.owner.scene || now-arcade_menu.owned_stamp>100ms ||
        (!arcade_release&&!steam_arcade_release&&arcade_menu.gate_frame==arcade_menu.frame)) return;
    arcade_menu.gate_frame=arcade_menu.frame;
    current=arcade_menu.owner;
  }
  const auto root_live=[&] {
    return Word(current.scene,4)==current.root && Word(current.scene,12)==current.sender &&
      ResolveElement(current.root)==current.resolved_root &&
      ResolveElement(current.sender)==current.resolved_sender;
  };
  auto* runtime=rex::kernel::GetProcessRuntime();
  if (!runtime || !runtime->IsRunning()) return;
  if (!root_live()) return;
  auto* base=runtime->GetMembase().GetBase();
  auto gate=context;
  gate.r3.u64=current.root;
  sub_82386320(gate,base);
  std::optional<full_auto::submenu::BackOwner> work;
  {
    std::lock_guard lock(mouse_mutex);
    if (!(arcade_menu.owner==current) || !permitted) return;
    arcade_menu.root_ready=!gate.r3.u32 ? Clock::now() : Clock::time_point{};
    const auto stamp=Clock::now();
    if(arcade_release&&steam_arcade_release){
      arcade_click.Cancel();steam_arcade_click={};
    }else if(arcade_release){
      work=arcade_click.Drain(ArcadeSample(arcade_release,stamp,permitted),true,!gate.r3.u32);
    }else if(steam_arcade_release){
      work=steam_arcade_click.Drain(ArcadeSample(steam_arcade_release,stamp,permitted),true,!gate.r3.u32);
    }
    arcade_release.reset();
    steam_arcade_release.reset();
  }
  if (!work || !root_live()) return;
  if (work->sender!=current.sender) {
    uint32_t point_handle=0;
    {
      std::lock_guard lock(arcade_binding_mutex);
      if(rendered_arcade.receiver!=current.scene||rendered_arcade.root_handle!=current.root||
         !rendered_arcade.cards_root_handle||arcade_lookup_root!=rendered_arcade.cards_root_handle)return;
      if(std::count(arcade_named_cards.begin(),arcade_named_cards.end(),work->sender)!=1)return;
      point_handle=work->sender;
    }
    if (!point_handle||ResolveElement(point_handle)!=work->resolved_sender) return;
    const auto table=Word(current.scene,16), length=Word(table,4);
    if (!table || !length || length%12 || length>16*12 || !full_auto::GuestAddress(table,8+length)) return;
    uint32_t candidate=UINT32_MAX;
    for (uint32_t slot=0;slot<length/12;++slot) {
      if (Word(table,8+slot*12)!=point_handle) continue;
      if (candidate!=UINT32_MAX) return;
      candidate=slot;
    }
    if (candidate==UINT32_MAX) return;
    auto check=context;
    check.r3.u64=current.scene+16;
    check.r4.u64=point_handle;
    sub_820EB1A8(check,base);
    if (check.r3.u32!=candidate) return;
  }
  auto call=context;
  if (call.r1.u32<32) return;
  const auto result=call.r1.u32-16;
  auto* output=full_auto::GuestOutput(result,4);
  if (!output) return;
  std::memset(output,0,4);
  call.r1.u32-=32;
  call.r3.u64=work->scene;
  call.r4.u64=work->sender;
  call.r5.u64=result;
  // Dispatch only a stable named and currently verified native control.
  struct DispatchScope {
    bool& flag;
    explicit DispatchScope(bool& v):flag(v) { flag=true; }
    ~DispatchScope(){ flag=false; }
  } guard(inside_owned_dispatch);
  sub_820FDE28(call,base);
}
}

void FullAutoNativeMenuTick(PPCContext& context) {
  if (!enabled.load(std::memory_order_relaxed)) return;
  const uint32_t scene = context.r31.u32;
  uint32_t handle = 0;
  unsigned slot = 0;
  {
    std::lock_guard lock(mouse_mutex);
    // The native Home witness is read-only and independent from pointer focus.
    // The caller separately checks overlays and true UI focus for the ticker.
    const bool home=enabled && !context.r3.u32 && scene && scene==owner &&
                    full_auto::IsFullAutoFrontEnd() &&
                    std::ranges::all_of(cards,[](const Card& card){return card.field!=0;});
    if(!home&&home_hud_tick!=Clock::time_point{})InvalidateHomeFooter();
    home_hud_tick=home?Clock::now():Clock::time_point{};
    if (!enabled || !permitted || context.r3.u32 || !scene || scene != owner || !full_auto::IsFullAutoFrontEnd()) {
      ready = false;
      for (auto& card : cards) card.stable = 0;
      CancelPointer();
      return;
    }
    ready = true;
    for (auto& card : cards) {
      const uint32_t current = Word(card.field);
      const uint32_t element = ResolveElement(current);
      if (card.handle != current || card.element != element) {
        card.handle = current;
        card.element = element;
        card.stable = 0;
      }
    }
    const auto clicked = std::exchange(pending, {});
    if (!clicked || Clock::now() - clicked->stamp > 100ms) return;
    const auto current = Pick(clicked->point, Clock::now());
    if (!current || current->slot != clicked->slot || current->handle != clicked->handle) return;
    handle = current->handle;
    slot = current->slot;
    ready = false;
  }
  auto* runtime = rex::kernel::GetProcessRuntime();
  if (!runtime || !runtime->IsRunning() || !handle || scene > UINT32_MAX - 20) return;
  auto* base = runtime->GetMembase().GetBase();
  auto check = context;
  check.r3.u64 = scene + 20;
  check.r4.u64 = handle;
  sub_820EB1A8(check, base);
  if (check.r3.u32 != slot) return;

  auto call = context;
  // Use guest stack scratch above an additional red zone for the native
  // subtype-1 handler's required result pointer.
  if (call.r1.u32 < 32) return;
  const uint32_t result = call.r1.u32 - 16;
  if (!full_auto::GuestOutput(result, 4)) return;
  call.r1.u32 -= 32;
  call.r3.u64 = scene;
  call.r4.u64 = handle;
  call.r5.u64 = result;
  sub_820F8F78(call, base);
}


namespace {
void BindArcadeNamedControl(uint32_t site,uint32_t owner,uint32_t lookup_root,
                        uint32_t result,uint32_t output) {
  if (result || !owner || owner>UINT32_MAX-16 || !lookup_root || !output ||
      !full_auto::GuestAddress(owner,20)) return;
  const auto child=Word(output);
  if (!child) return;
  std::lock_guard guard(arcade_binding_mutex);
  if (site==0x820fd970u && output==owner+12 && lookup_root==Word(owner,4)) {
    rendered_arcade={owner,lookup_root,0,child,0};
    arcade_named_cards={};
    arcade_lookup_root=0;
    return;
  }
  if(rendered_arcade.receiver!=owner||rendered_arcade.root_handle!=Word(owner,4)||
     rendered_arcade.back_handle!=Word(owner,12))return;
  const auto& catalog=full_auto::arcade::rules;
  const auto rule=std::ranges::find_if(catalog,[&](const auto& item){return item.lookup_return==site;});
  if(rule==catalog.end()||(arcade_lookup_root&&lookup_root!=arcade_lookup_root)||
     std::ranges::find(arcade_named_cards,child)!=arcade_named_cards.end()||
     child==rendered_arcade.root_handle||child==rendered_arcade.back_handle||child==lookup_root)return;
  const auto index=static_cast<unsigned>(std::distance(catalog.begin(),rule));
  if(arcade_named_cards[index])return;
  arcade_lookup_root=lookup_root;
  arcade_named_cards[index]=child;
  if(rule->card!=full_auto::arcade::Card::PointToPoint)return;
  rendered_arcade.cards_root_handle=lookup_root;
  rendered_arcade.point_handle=child;
  arcade_bound_at=Clock::now();
  {
    std::lock_guard mouse_lock(mouse_mutex);
    arcade_menu={};
    arcade_click.Cancel();
    arcade_press.reset();
    arcade_release.reset();
    arcade_menu.owner={owner,rendered_arcade.root_handle,rendered_arcade.back_handle,
        ResolveElement(rendered_arcade.root_handle),ResolveElement(rendered_arcade.back_handle),++arcade_generation};
    arcade_menu.thread=GetCurrentThreadId();
    arcade_menu.cards_root=lookup_root;
    arcade_menu.extras.emplace(owner,lookup_root,arcade_menu.owner.generation);
  }
}

struct PendingArcadeLookup {
  uint32_t site{}, owner{}, root{}, output{};
};
thread_local PendingArcadeLookup pending_arcade_lookup;
void CaptureArcadeLookup(uint32_t site,PPCContext& c) {
  pending_arcade_lookup={site,c.r31.u32,c.r3.u32,c.r5.u32};
}
void FinishArcadeLookup(uint32_t site,PPCContext& c) {
  const auto p=std::exchange(pending_arcade_lookup,{});
  if (p.site==site && c.r31.u32==p.owner)
    BindArcadeNamedControl(site,p.owner,p.root,c.r3.u32,p.output);
}
}
void FullAutoArcadeBackLookupPre(PPCContext& c) { CaptureArcadeLookup(0x820FD970u,c); }
void FullAutoArcadeBackLookupPost(PPCContext& c) { FinishArcadeLookup(0x820FD970u,c); }
void FullAutoArcadePointLookupPre(PPCContext& c) { CaptureArcadeLookup(0x820FDA6Cu,c); }
void FullAutoArcadePointLookupPost(PPCContext& c) { FinishArcadeLookup(0x820FDA6Cu,c); }
void FullAutoArcadeOwnedUpdate(PPCContext& c) {
  if (c.lr != 0x8237F6D8u || !full_auto::GuestAddress(c.r4.u32,20) ||
      Word(c.r4.u32,4)!=15) return;
  DrainArcadeBack(c);
}

void FullAutoArcadeCircuitLookupPre(PPCContext& c) { CaptureArcadeLookup(0x820FDA08u,c); }

void FullAutoArcadeCircuitLookupPost(PPCContext& c) { FinishArcadeLookup(0x820FDA08u,c); }

void FullAutoArcadeDownAndBackLookupPre(PPCContext& c) { CaptureArcadeLookup(0x820FDAD0u,c); }

void FullAutoArcadeDownAndBackLookupPost(PPCContext& c) { FinishArcadeLookup(0x820FDAD0u,c); }

void FullAutoArcadeLapKnockoutLookupPre(PPCContext& c) { CaptureArcadeLookup(0x820FDB3Cu,c); }

void FullAutoArcadeLapKnockoutLookupPost(PPCContext& c) { FinishArcadeLookup(0x820FDB3Cu,c); }

void FullAutoArcadeRampageLookupPre(PPCContext& c) { CaptureArcadeLookup(0x820FDBE4u,c); }

void FullAutoArcadeRampageLookupPost(PPCContext& c) { FinishArcadeLookup(0x820FDBE4u,c); }

void FullAutoTrackEffectiveAlpha(uint32_t element,double value) {
  track_alpha_element=element;
  track_alpha=static_cast<float>(value);
}

void FullAutoTrackSetupLookup(PPCContext& c,bool child) {
  if(c.r3.u32) return; // Stock lookup did not find a live control.
  std::lock_guard lock(mouse_mutex);
  if(child) {
    const auto out=c.r16.u32;

    SetupSliderInvalidate();
    setup_arrow_gesture.Invalidate();
    setup_arrow_pick.PublishScope({});setup_arrow_pulse.PublishScope({});
    setup_opponent_disabled=0;
    setup_opponent_receiver=out>52&&!c.r3.u32?out-52:0;
    setup_opponent_row=setup_opponent_receiver?Word(out):0;
    track_child_root=setup_opponent_row?Word(setup_opponent_receiver,4):0;
    CancelTrackGesture();
    return;
  }
  const auto receiver=c.r31.u32;
  const auto output=c.r30.u32;
  const auto* mode=full_auto::GuestAddress(kTrackSetupOpenModeByte,1);
  auto owner=receiver&&receiver<=UINT32_MAX-kTrackSetupOpenField&&output==receiver+kTrackSetupOpenField?
    TrackSetupOpenerAt(kTrackSetupOpenLookupReturn,output,Word(receiver,4),Word(output),
             Word(receiver,4),Word(receiver,16),"btnX",mode?std::optional<uint8_t>(*mode):std::nullopt):
    std::optional<TrackSetupOpener>{};
  if(track_epoch==UINT64_MAX)owner.reset();
  else ++track_epoch;
  track_opener=owner;
  track_thread=GetCurrentThreadId();
  CancelTrackGesture();
}

void FullAutoTrackSetupPoll(PPCContext& c,uint32_t flags,uint32_t out) {
  if(flags!=0x400000FF||c.lr!=0x82350CF4)return;
  const auto thread=GetCurrentThreadId();
  const bool empty=c.r3.u32==4306u||c.r3.u32==0x800710d2u;
  auto* raw=full_auto::GuestOutput(out,sizeof(rex::xam::X_INPUT_KEYSTROKE));
  std::lock_guard lock(mouse_mutex);


  if(setup_footer_scope.receiver&&setup_footer_scope.ui_thread==thread) {
    if(SetupSliderDrain(c,raw,empty))return;
    if(const auto wanted=setup_arrow_gesture.PendingTarget()){
      const auto now=TrackMs();
      const auto target=setup_arrow_pick.Current(wanted->intent,setup_footer_scope,now);
      if(!target||TrackSetupOpponentArrow(target->element,wanted->intent)!=target->sender){
        setup_arrow_pick.PublishScope({});setup_arrow_pulse.PublishScope({});setup_arrow_gesture.Invalidate();
      }else if(const auto picked=setup_arrow_gesture.Drain(target,now,empty&&raw)){
        rex::xam::X_INPUT_KEYSTROKE key{};
        key.virtual_key=*picked==CarFooterIntent::accept?0x5812:0x5813;
        key.flags=1;
        std::memcpy(raw,&key,sizeof(key));
        c.r3.u64=0;
        return;
      }
    }

    const auto now=TrackMs();
    if(const auto wanted=setup_footer_gesture.PendingTarget()) {
      const auto target=setup_footer_pick.Current(wanted->intent,setup_footer_scope,now);
      const auto slot=std::ranges::find_if(kSetupChildFooter,[&](const auto& x){return x.intent==wanted->intent;});
      if(slot==kSetupChildFooter.end()||!target||TrackSetupChildFooterSender(*slot,target->element)!=target->sender) {
        setup_footer_pick.PublishScope({});setup_footer_gesture.Invalidate();
      }else if(const auto chosen=setup_footer_gesture.Drain(target,now,empty&&raw)){
        rex::xam::X_INPUT_KEYSTROKE key{};
        key.virtual_key=*chosen==CarFooterIntent::accept?0x5800:*chosen==CarFooterIntent::back?0x5801:0x5802;
        key.flags=1;
        std::memcpy(raw,&key,sizeof(key));
        c.r3.u64=0;
        return;
      }
    }
  }
  if(loadout_scope.receiver&&loadout_scope.ui_thread==thread) {
    const auto now=TrackMs();
    if(const auto wanted=loadout_gesture.PendingTarget()) {
      const auto target=loadout_pick.Current(wanted->intent,loadout_scope,now);
      const auto slot=std::ranges::find_if(kLoadoutFooters,[&](const auto& x){return x.intent==wanted->intent;});
      if(slot==kLoadoutFooters.end()||!target||LoadoutFooterSender(*slot,target->element)!=target->sender) {
        loadout_pick.PublishScope({});loadout_gesture.Invalidate();
      }else if(const auto chosen=loadout_gesture.Drain(target,now,empty&&raw)){
        rex::xam::X_INPUT_KEYSTROKE key{};
        key.virtual_key=*chosen==CarFooterIntent::accept?0x5800:*chosen==CarFooterIntent::back?0x5801:0x5804;
        key.flags=1;
        std::memcpy(raw,&key,sizeof(key));
        c.r3.u64=0;
        return;
      }
    }
  }
  if(car_scope.receiver&&car_scope.ui_thread==thread){
    const auto now=TrackMs();
    const auto wanted=car_gesture.PendingTarget();
    if(wanted){
      auto target=car_pick.Current(wanted->intent,car_scope,now);
      if(!target||!CarFooterOwned(wanted->intent,target->element)){
        car_pick.PublishScope({});car_gesture.Invalidate();
      }else if(const auto chosen=car_gesture.Drain(target,now,empty&&raw)){
        constexpr std::array<uint16_t,4> keys={0x5800,0x5801,0x5802,0x5804};
        rex::xam::X_INPUT_KEYSTROKE key{};
        key.virtual_key=keys[static_cast<unsigned>(*chosen)];
        key.flags=1;
        std::memcpy(raw,&key,sizeof(key));
        c.r3.u64=0;
        return;
      }
    }
  }
  if(!track_opener||track_thread!=thread)return;
  if(!enabled||!permitted) {track_parent.Invalidate();return;}
  const auto owner=*track_opener;
  const auto root=ResolveElement(owner.root), sender=ResolveElement(owner.sender);
  const auto child=ResolveElement(track_child_root);
  const auto* mode=full_auto::GuestAddress(kTrackSetupOpenModeByte,1);
  const auto focus=StockReceiverForSeat(true,0,[](uint32_t addr)->std::optional<uint32_t>{
      if(!full_auto::GuestAddress(addr,4)) return {};
      return Word(addr);
    },[](uint32_t handle)->std::optional<uint32_t>{
      const uint32_t e=ResolveElement(handle);return e?std::optional(e):std::nullopt;
    });
  bool owns=false;
  auto e=focus?focus->element:0;
  for(unsigned i=0;e&&i<24;++i,e=Word(e,40)) {
    if(e==child)break;
    if(e==root){owns=true;break;}
  }
  if(!root||!sender||!owns||!mode||*mode==1||Word(owner.receiver,4)!=owner.root||
     Word(owner.receiver,16)!=owner.sender) {track_parent.Invalidate();return;}
  const auto now=TrackMs();
  TrackScopeFrame live{{TrackSurface::parent,owner.receiver,owner.root,thread,track_epoch},now,true,true,true,false};
  track_parent.PublishFromNative(live,track_art.Resolve(owner,sender,track_epoch,now));
  const auto key=track_parent.DrainFromNative(live,now,static_cast<uint32_t>(c.lr),flags,thread,
         raw!=nullptr,!empty,{TrackAction::open_setup,owner.sender,sender});
  if(!key||!raw||!empty)return;
  // Stock keystroke is BE, key-down only, with unused fields zeroed.
  rex::xam::X_INPUT_KEYSTROKE record{};
  record.virtual_key=key;
  record.flags=1;
  std::memcpy(raw,&record,sizeof(record));
  c.r3.u64=0;
}

void FullAutoCarFooterLookup(PPCContext& c,unsigned index) {
  if(index>=kSoloCarFooters.size())return;
  const auto receiver=c.r31.u32;
  if(!receiver||receiver>UINT32_MAX-844)return;
  const auto root=Word(receiver,4); const auto thread=static_cast<uint32_t>(GetCurrentThreadId());
  if(!root)return;
  std::lock_guard lock(mouse_mutex);
  if(car_scope.receiver!=receiver||car_scope.root!=root||car_scope.ui_thread!=thread||index==3){
    if(car_epoch==UINT64_MAX)return;
    car_scope={receiver,root,thread,++car_epoch};
    car_senders={};
    car_pick.PublishScope({});
    car_gesture.Invalidate();
  }
  car_senders[index]=index==3&&c.r3.u32?0:Word(receiver,kSoloCarFooters[index].offset);
}

void FullAutoLoadoutFooterLookup(PPCContext& c,unsigned index,uint32_t out) {
  if(index>=2)return;
  const auto& slot=kLoadoutFooters[index];
  const auto receiver=c.r31.u32;
  if(!receiver||receiver>UINT32_MAX-712||out!=receiver+slot.offset)return;
  const auto root=Word(receiver,4);
  const auto thread=static_cast<uint32_t>(GetCurrentThreadId());
  if(!root)return;
  std::lock_guard lock(mouse_mutex);
  if(index==1||loadout_scope.receiver!=receiver||loadout_scope.root!=root||loadout_scope.ui_thread!=thread) {
    if(loadout_epoch==UINT64_MAX)return;
    loadout_scope={receiver,root,thread,++loadout_epoch};
    loadout_senders={};
    loadout_pick.PublishScope({});
    loadout_gesture.Invalidate();
    car_pick.PublishScope({});
    car_gesture.Invalidate();
  }
  loadout_senders[static_cast<unsigned>(slot.intent)]=c.r3.u32?0:Word(out);
}

void FullAutoNoteStockOpacity(unsigned element,double opacity) {
  stock_opacity_element=element;
  stock_opacity=opacity;
}


void FullAutoBindStockPauseRow(unsigned site, unsigned scene, unsigned root, unsigned slot, unsigned code) {
#ifdef _WIN32
  if (!enabled.load(std::memory_order_relaxed)) return;
  std::lock_guard lock(mouse_mutex);
  const auto read = [](unsigned at) -> std::optional<unsigned> {
    if (at > UINT32_MAX - 3 || !full_auto::GuestAddress(at, 4)) return {};
    return Word(at);
  };
  const bool bound=stock_pause_rows.Bind(read,site,scene,root,slot,code,GetCurrentThreadId());
  if(site==0x8211DF58) {
    stock_pause_receiver=bound?scene:0;
    selected_resume.reset();
    resume_gesture.Cancel();
    InvalidateDirtySettings();
    InvalidateSettingsBack();
    InvalidatePauseAudio();
    CancelDistantSettings();
    InvalidatePausePointerVisuals();
  }
#endif
}

// Observe the authoritative stock poll. Do not supersede real keyboard or pad input.
static std::optional<SelectedResume> ReadResumeAtPoll(unsigned flags,unsigned output,unsigned stock_result) {
  reachable_settings.reset();
#ifdef _WIN32
  if (flags!=0x400000FF || !enabled.load(std::memory_order_relaxed)) return {};
  if((stock_result!=4306u&&stock_result!=0x800710d2u) ||
     !output || output>UINT32_MAX-7 || !full_auto::GuestAddress(output,8) ||
     !enabled || !permitted || !stock_pause_receiver ||
     full_auto::IsFullAutoFrontEnd()) return {};
  const auto word=[](unsigned at)->std::optional<unsigned>{
    if(at>UINT32_MAX-3||!full_auto::GuestAddress(at,4))return {};
    return Word(at);
  };
  const auto resolve=[](unsigned at)->std::optional<unsigned>{
    const auto x=ResolveElement(at);
    return x?std::optional<unsigned>{x}:std::nullopt;
  };
  const auto focused=full_auto::menu::StockReceiverForSeat(true,0,word,resolve);
  if(!focused)return {};
  const auto parent=[&](unsigned e)->std::optional<unsigned>{
    return e<=UINT32_MAX-40?word(e+40):std::nullopt;
  };
  const auto now=ResumeMs();
  std::optional<PauseFocusRow> active;
  constexpr std::array focus_actions{PausePointerAction::resume,PausePointerAction::restart,PausePointerAction::settings};
  constexpr std::array focus_labels{PauseFocusRow::resume,PauseFocusRow::restart,PauseFocusRow::settings};
  for(size_t i=0;i<focus_actions.size();++i){
    const auto row=stock_pause_rows.Lookup(word,focus_actions[i],stock_pause_receiver,GetCurrentThreadId());
    if(!row)continue;
    const auto root=resolve(row->proof.root),item=resolve(row->proof.child);
    if(!root||!item||!full_auto::menu::InSelectedPauseRow(parent,focused->element,*item,*root))continue;
    if(active)return {};
    active=focus_labels[i];
  }
  std::optional<SelectedResume> selected;
  for(const auto& visual:stock_pause_pointer_visuals) {
    if(!visual.leaf)continue;
    const auto row=stock_pause_rows.Lookup(word,visual.action,stock_pause_receiver,GetCurrentThreadId());
    if(!row)continue;
    const auto& o=row->proof;
    if(o.receiver>UINT32_MAX-348)continue;
    const auto* blocked=full_auto::GuestAddress(o.receiver+348,1);
    if(!blocked||*blocked)continue;
    const auto root=resolve(o.root),item=resolve(o.child);
    if(!root||!item||!full_auto::menu::InSelectedPauseRow(parent,visual.leaf,*item,*root))continue;
    const bool has_focus=full_auto::menu::InSelectedPauseRow(parent,focused->element,*item,*root);
    const full_auto::menu::PauseDrawKey key{o.receiver,o.root,o.child,visual.leaf,o.generation};
    if(const auto bounds=visual.draw.Lookup(key,now)){
      if(visual.action==PausePointerAction::settings&&active&&steam_native_epoch<UINT64_MAX) {
        reachable_settings=DistantSettings{{key,*bounds,now},
          {o.receiver,o.root,o.child,visual.leaf,GetCurrentThreadId(),o.generation,steam_native_epoch},*active};
      }
      if(!has_focus)continue;
      if(selected)return {};
      selected=SelectedResume{key,*bounds,now};
    }
  }
  return selected;
#endif
  return {};
}

bool FullAutoCompletePausePoll(unsigned flags,unsigned output,unsigned stock_result) {
  if (flags!=0x400000FF || !enabled.load(std::memory_order_relaxed)) return false;
  std::lock_guard lock(mouse_mutex);
#ifdef _WIN32
  if(const auto modal=DirtyModalInput(flags,output,stock_result)){
    auto* to=full_auto::GuestOutput(output,sizeof(rex::xam::X_INPUT_KEYSTROKE));
    if(!to)return false;
    rex::xam::X_INPUT_KEYSTROKE key{};
    key.virtual_key=modal;key.flags=1u;std::memcpy(to,&key,sizeof(key));
    return true;
  }
  settings_rows_live=ReadSettingsRowPointer(flags,output,stock_result);
  if(!settings_rows_live){
    settings_rows_gesture.Cancel();
    settings_value_arrow_live={};
    if(!settings_value_arrow_gesture.Captured()){
      settings_value_arrow_gesture.Cancel();settings_value_arrow_press.reset();
    } else settings_value_arrow_gesture.Move(std::nullopt);
    if(settings_rows_navigation.Busy()){
      const bool real=stock_result!=4306u&&stock_result!=0x800710d2u;
      settings_rows_navigation.WaitForDraw(ReadSettingsRowAnimationLease(),ResumeMs(),real);
    }
  } else {
    const auto now=ResumeMs();
    const auto& live=*settings_rows_live;
    settings_value_arrow_live=ReadSettingsValueArrows(live,now);
    if(settings_value_arrow_press){
      const auto i=*settings_value_arrow_press;
      if(settings_value_arrow_gesture.ConfirmOnPoll(settings_value_arrow_live[i],now)){
        settings_value_arrow_press.reset();settings_value_arrow_live={};
        auto* to=full_auto::GuestOutput(output,sizeof(rex::xam::X_INPUT_KEYSTROKE));
        if(!to)return false;
        rex::xam::X_INPUT_KEYSTROKE key{};
        key.virtual_key=i?0x5813u:0x5812u;key.flags=1u;
        std::memcpy(to,&key,sizeof(key));return true;
      }
    }
    if(settings_rows_press&&settings_rows_gesture.ConfirmOnPoll(live.labels[*settings_rows_press],now)){
      settings_rows_navigation.Begin(live.proof,*settings_rows_press,now);
      settings_rows_press.reset();
    }
    if(const auto direction=settings_rows_navigation.Poll(live.proof,now,false)){
      using Pulse=full_auto::menu::SettingsRowNavigator::Pulse;
      if(*direction!=Pulse::focused){
        auto* to=full_auto::GuestOutput(output,sizeof(rex::xam::X_INPUT_KEYSTROKE));
        if(!to){settings_rows_navigation.Cancel();return false;}
        rex::xam::X_INPUT_KEYSTROKE key{};
        key.virtual_key=*direction==Pulse::up?0x5810u:0x5811u;
        key.flags=1u;std::memcpy(to,&key,sizeof(key));
        return true;
      }
    }
  }
  settings_select_hit=ReadSettingsSelectAtPoll(flags,output,stock_result);
  if(settings_select_gesture.ConfirmOnPoll(settings_select_hit,ResumeMs())){
    auto* to=full_auto::GuestOutput(output,sizeof(rex::xam::X_INPUT_KEYSTROKE));
    if(!to)return false;
    rex::xam::X_INPUT_KEYSTROKE key{};
    key.virtual_key=0x5800u;key.flags=1u;std::memcpy(to,&key,sizeof(key));
    settings_select_hit.reset();settings_select_gesture.Cancel();settings_back_hit.reset();
    pause_audio_snapshot.reset();pause_audio_drag.Cancel();
    return true;
  }
  settings_back_hit=ReadSettingsBackAtPoll(flags,output,stock_result);
  if(settings_back_gesture.ConfirmOnPoll(settings_back_hit,ResumeMs())){
    auto* to=full_auto::GuestOutput(output,sizeof(rex::xam::X_INPUT_KEYSTROKE));
    if(!to)return false;
    rex::xam::X_INPUT_KEYSTROKE key{};
    key.virtual_key=0x5801u;key.flags=1u;std::memcpy(to,&key,sizeof(key));
    settings_back_hit.reset();settings_back_gesture.Cancel();
    pause_audio_snapshot.reset();pause_audio_drag.Cancel();
    return true;
  }
#endif
#ifdef _WIN32
  pause_audio_snapshot=ObservePauseAudioPoll(flags,output,stock_result);
  if(!pause_audio_snapshot)pause_audio_drag.Cancel();
  adjacent_audio_snapshot=ReadAdjacentAudioPoll(flags,output,stock_result);
  using AdjacentKind=full_auto::menu::AdjacentAudioClick::Kind;
  const auto adjacent=adjacent_audio_click.Poll(adjacent_audio_snapshot,ResumeMs(),
        stock_result!=4306u&&stock_result!=0x800710d2u,pause_audio_snapshot.has_value());
  if(adjacent&&adjacent->kind==AdjacentKind::apply&&pause_audio_snapshot&&
     pause_audio_snapshot->owner.slot==(adjacent->target?AudioSetting::sfx:AudioSetting::music)){
    if(pause_audio_drag.Down(*pause_audio_snapshot,adjacent->x,adjacent->y))
      pause_audio_drag.Up(*pause_audio_snapshot,adjacent->x);
  } else if(adjacent&&adjacent->kind!=AdjacentKind::apply) {
    auto* to=full_auto::GuestOutput(output,sizeof(rex::xam::X_INPUT_KEYSTROKE));
    if(!to){adjacent_audio_click.Cancel();return false;}
    rex::xam::X_INPUT_KEYSTROKE key{};
    key.virtual_key=adjacent->kind==AdjacentKind::up?0x5810u:0x5811u;
    key.flags=1u;std::memcpy(to,&key,sizeof(key));
    return true;
  }
  if(pause_audio_snapshot) {
    const auto arrow=pause_audio_drag.Poll(*pause_audio_snapshot,true,false);
    if(arrow){
      auto* to=full_auto::GuestOutput(output,sizeof(rex::xam::X_INPUT_KEYSTROKE));
      if(!to){pause_audio_drag.Cancel();return false;}
      rex::xam::X_INPUT_KEYSTROKE key{};
      key.virtual_key=*arrow==full_auto::qa::NativeSliderDrag::Arrow::left?0x5812u:0x5813u;
      key.flags=1u;std::memcpy(to,&key,sizeof(key));
      return true;
    }
  }
#endif
  selected_resume=ReadResumeAtPoll(flags,output,stock_result);
  const bool free_poll=stock_result==4306u||stock_result==0x800710d2u;
  const auto now=ResumeMs();
  std::optional<PauseStockStep> distant;
  if(reachable_settings&&free_poll) {
    if(settings_click_capture.ConfirmOnPoll(reachable_settings->target,now)) {
      if(reachable_settings->focus!=PauseFocusRow::settings)
        settings_click_route.Start(reachable_settings->owner,reachable_settings->focus,now);
      else settings_click_route.Cancel();  // don't override a simultaneous focus change.
    }
    distant=settings_click_route.Poll(reachable_settings->owner,reachable_settings->focus,now,false,true,false);
  } else {
    CancelDistantSettings();
  }
  if(!distant&&!resume_gesture.ConfirmOnPoll(selected_resume,now))return false;
  auto* to=full_auto::GuestOutput(output,sizeof(rex::xam::X_INPUT_KEYSTROKE));
  if(!to)return false;
  rex::xam::X_INPUT_KEYSTROKE key{};
  key.virtual_key=distant==PauseStockStep::down?0x5811u:0x5800u;
  key.flags=1u;
  std::memcpy(to,&key,sizeof(key));
  if(distant==PauseStockStep::down){selected_resume.reset();return true;}
  selected_resume.reset();
  CancelDistantSettings();
  InvalidatePausePointerVisuals();
  return true;
}

void FullAutoTrackSetupChildFooterLookup(PPCContext& c,unsigned index,uint32_t root,uint32_t out) {
  if(index>=kSetupChildFooter.size())return;
  const auto& slot=kSetupChildFooter[index];
  const auto receiver=c.r31.u32;
  if(!receiver||receiver>UINT32_MAX-16||!root||out!=receiver+slot.offset||
     Word(receiver,4)!=root||static_cast<uint32_t>(c.lr)!=slot.pc)return;
  const auto thread=static_cast<uint32_t>(GetCurrentThreadId());
  std::lock_guard lock(mouse_mutex);
  if(index==0||setup_footer_scope.receiver!=receiver||setup_footer_scope.root!=root||
       setup_footer_scope.ui_thread!=thread) {
    if(setup_footer_epoch==UINT64_MAX)return;
    setup_footer_scope={receiver,root,thread,++setup_footer_epoch};
    setup_footer_senders={};
    setup_extra_selectors={};
    track_arrow_focus_row=0;
    setup_arrow_pick.PublishScope({});
    setup_arrow_pulse.PublishScope({});
    setup_arrow_gesture.Invalidate();
    setup_footer_pick.PublishScope({});
    setup_footer_gesture.Invalidate();
  }
  setup_footer_senders[index]=c.r3.u32?0:Word(out);
}


void FullAutoTrackSetupBindSelector(PPCContext& c,unsigned k,bool disabled,uint32_t root,uint32_t out) {
  if(k>=kTrackExtraSelectors.size()||c.r3.u32||!root||!out)return;
  auto const& d=kTrackExtraSelectors[k];
  const auto receiver=c.r31.u32, sp=c.r1.u32;
  const auto pc=static_cast<uint32_t>(c.lr);
  if(!receiver||receiver>UINT32_MAX-d.field||!sp||sp>UINT32_MAX-d.stack||
     pc!=(disabled?d.disabled_lookup:d.lookup)||out!=(disabled?sp+d.stack:receiver+d.field)||
     Word(receiver,4)!=root)return;
  std::lock_guard lock(mouse_mutex);
  if(setup_footer_scope.receiver!=receiver||setup_footer_scope.root!=root||
     setup_footer_scope.ui_thread!=GetCurrentThreadId())return;
  auto& binding=setup_extra_selectors[k];
  if(!disabled)binding={setup_footer_scope,Word(out),0};
  else if(binding.scope==setup_footer_scope&&binding.handle&&binding.handle!=Word(out))binding.disabled=Word(out);
}

void FullAutoTrackSetupOpponentDisabled(PPCContext& c,uint32_t root,uint32_t out) {
  std::lock_guard lock(mouse_mutex);
  if(!c.r3.u32&&c.r31.u32==setup_opponent_receiver&&root&&root==track_child_root&&
     setup_footer_scope.receiver==setup_opponent_receiver&&setup_footer_scope.root==root&&
     setup_footer_scope.ui_thread==GetCurrentThreadId()) {
    const auto h=Word(out);
    if(h&&h!=setup_opponent_row)setup_opponent_disabled=h;
  }
}
namespace {
using full_auto::menu::SliderArtwork;
using full_auto::menu::TrackSliderLive;
using full_auto::menu::TrackSliderMouseLane;
TrackSliderMouseLane setup_slider_lane;
std::optional<SliderArtwork> setup_slider_latest;

struct SetupSliderNumbers { uint32_t low{}, high{}, value{}, step{}; };
SetupSliderNumbers setup_slider_numbers;
struct SetupSliderProfile {
  uint32_t slot, adjacent_slot;
  std::string_view id, adjacent_id;
};
constexpr std::array setup_slider_profiles{
  SetupSliderProfile{28u,52u,"sldAis","lstCars"},
  SetupSliderProfile{32u,48u,"sldLaps","lstDirection"},
};
struct SetupSliderBinding { CarFooterScope scope{}; uint32_t widget{}, element{}, core{}, slot{}; };
std::array<SetupSliderBinding,setup_slider_profiles.size()> setup_slider_bindings{};

const SetupSliderProfile* SetupSliderSpec(uint32_t slot) {
  for(const auto& spec:setup_slider_profiles)if(spec.slot==slot)return &spec;
  return nullptr;
}
const SetupSliderBinding* FindSetupSliderBinding(unsigned widget) {
  for(const auto& binding:setup_slider_bindings)if(binding.widget&&binding.widget==widget)return &binding;
  return nullptr;
}

const auto setup_parent=[](uint32_t n){return Word(n,40);};
bool SetupSliderBindingCurrent(const SetupSliderBinding& w) {
  const auto* spec=SetupSliderSpec(w.slot);
  return spec&&w.core&&w.widget&&w.element&&w.scope.receiver&&w.scope.root&&w.scope==setup_footer_scope&&
    w.scope.root==track_child_root&&w.scope.ui_thread==GetCurrentThreadId()&&
    full_auto::GuestAddress(w.scope.receiver,56)&&Word(w.scope.receiver,4)==w.scope.root&&
    Word(w.scope.receiver,w.slot)==w.widget&&ResolveElement(w.widget)==w.element&&
    std::string_view(CarStockId(w.element).data())==spec->id&&!(Word(w.element,236)&4u)&&
    WithinCarScene(w.element,ResolveElement(w.scope.root),setup_parent)&&
    full_auto::GuestAddress(w.core,32);
}
std::optional<SetupSliderNumbers> ReadSetupSliderNumbers(unsigned owner,unsigned widget) {
  const auto* binding=FindSetupSliderBinding(widget);
  if(!binding||owner!=binding->scope.receiver||!SetupSliderBindingCurrent(*binding))return {};
  const auto& w=*binding;
  SetupSliderNumbers n{Word(w.core,16),Word(w.core,20),Word(w.core,24),Word(w.core,28)};
  if(n.low>=n.high||n.high>32||n.value<n.low||n.value>n.high||!n.step||n.step>n.high-n.low||
     (n.high-n.low)%n.step||(n.value-n.low)%n.step)return {};
  return n;
}

enum class SetupSliderFocus {none,cars,slider};
SetupSliderFocus setup_slider_draw_focus{};
struct SetupFocusPress {
  SliderArtwork art;
  Point press;
  Point last;
  uint64_t deadline{};
  bool sent{};
  bool released{};
};
std::optional<SetupFocusPress> setup_slider_focus_press;
bool setup_slider_focus_release{};
bool SetupSliderEnabled() {
  return enabled&&permitted;
}
void SetupSliderInvalidate() {
  setup_slider_latest.reset();
  setup_slider_draw_focus=SetupSliderFocus::none;
  setup_slider_focus_press.reset();
  setup_slider_lane.Invalidate();
}
void SetupSliderPointerPublish(unsigned owner,unsigned widget,unsigned slot,unsigned leaf,unsigned parent,const Quad& quad,
                            bool hot,bool cars) {
  if(!SetupSliderEnabled()||steam_native_epoch>UINT32_MAX||(!hot&&!cars))return;
  const auto n=ReadSetupSliderNumbers(owner,widget);
  if(!n)return;
  setup_slider_numbers=*n;
  setup_slider_draw_focus=hot?SetupSliderFocus::slider:SetupSliderFocus::cars;
  const full_auto::menu::TrackSliderKey id{setup_footer_scope.root,widget,slot,
    GetCurrentThreadId(),static_cast<uint32_t>(steam_native_epoch),track_epoch};
  setup_slider_latest=SliderArtwork{id,leaf,parent,widget,TrackMs(),quad,true,true};
}
SetupSliderFocus ReadSetupSliderFocus(const SliderArtwork& art) {
  const auto* spec=SetupSliderSpec(art.key.track);
  const auto* binding=FindSetupSliderBinding(art.receiver);
  if(!spec||!binding||binding->slot!=spec->slot||art.key.root!=setup_footer_scope.root||
     !ReadSetupSliderNumbers(setup_footer_scope.receiver,art.receiver))
    return SetupSliderFocus::none;
  const auto focus=StockReceiverForSeat(true,0,[](uint32_t n)->std::optional<uint32_t>{
    return full_auto::GuestAddress(n,4)?std::optional(Word(n)):std::nullopt;
  },[](uint32_t h)->std::optional<uint32_t>{const auto e=ResolveElement(h);if(e)return e;return {};});
  const auto elem=ResolveElement(art.receiver);
  const auto previous=ResolveElement(Word(setup_footer_scope.receiver,spec->adjacent_slot));
  const auto parent=[](uint32_t n){return Word(n,40);};
  if(focus&&elem&&WithinCarScene(focus->element,elem,parent))return SetupSliderFocus::slider;
  if(focus&&previous&&std::string_view(CarStockId(previous).data())==spec->adjacent_id&&
     WithinCarScene(focus->element,previous,parent))return SetupSliderFocus::cars;
  return SetupSliderFocus::none;
}
std::optional<TrackSliderLive> SetupSliderSnapshot(SetupSliderFocus focus,bool recheck_native) {
  if(!setup_slider_latest||!SetupSliderEnabled()||focus==SetupSliderFocus::none)return {};
  const auto& art=*setup_slider_latest;
  if(art.key.viewport!=steam_native_epoch||art.key.generation!=track_epoch)return {};
  auto n=setup_slider_numbers;
  if(recheck_native){
    if(art.key.root!=setup_footer_scope.root)return {};
    const auto live=ReadSetupSliderNumbers(setup_footer_scope.receiver,art.receiver);
    if(!live)return {};
    n=*live;
  }
  // For an adjacent original focus target, this snapshot is for hit testing
  // only; it is never given to the input lane until original focus is proved.
  const full_auto::menu::SliderNativeReadback state{art.key,art.receiver,TrackMs(),
    static_cast<int>(n.low),static_cast<int>(n.high),static_cast<int>(n.value),
    static_cast<int>(n.step),true,true,false};
  return full_auto::menu::MakeTrackSliderLive(art,state);
}
bool SetupSliderEdge(bool down,bool blocked,std::optional<Point> point) {
  if(down&&!SetupSliderEnabled())return false;
  if(setup_slider_focus_release){
    if(!down){
      if(!blocked&&point&&setup_slider_focus_press){
        setup_slider_focus_press->last=*point;
        setup_slider_focus_press->released=true;
      }else setup_slider_focus_press.reset();
      setup_slider_focus_release=false;
    }
    return true;
  }
  if(down&&!blocked&&point&&setup_slider_draw_focus==SetupSliderFocus::cars){
    const auto live=SetupSliderSnapshot(SetupSliderFocus::cars,false);
    if(live&&std::isfinite((*point)[0])&&std::isfinite((*point)[1])&&
       (*point)[0]>=live->x0&&(*point)[0]<=live->x1&&(*point)[1]>=live->y0&&(*point)[1]<=live->y1){
      setup_slider_focus_press=SetupFocusPress{*setup_slider_latest,*point,*point,TrackMs()+240,false,false};
      setup_slider_focus_release=true;

      return true;
    }
  }
  const auto live=blocked||setup_slider_draw_focus!=SetupSliderFocus::slider?std::nullopt:
    SetupSliderSnapshot(SetupSliderFocus::slider,false);
  const auto owned=down?setup_slider_lane.Down(live,point,blocked):setup_slider_lane.Up(live,point,blocked);
  return owned;
}
void SetupSliderMotion(bool blocked,std::optional<Point> point) {
  if(!SetupSliderEnabled())return;
  if(setup_slider_focus_press){
    if(blocked||!point)setup_slider_focus_press.reset();
    else setup_slider_focus_press->last=*point;
    return;
  }
  setup_slider_lane.Motion(blocked||setup_slider_draw_focus!=SetupSliderFocus::slider?std::nullopt:
                         SetupSliderSnapshot(SetupSliderFocus::slider,false),point,blocked);
}
bool SetupSliderDrain(PPCContext& c,void* output,bool empty) {
  if(!SetupSliderEnabled())return false;
  const auto focus=setup_slider_latest?ReadSetupSliderFocus(*setup_slider_latest):SetupSliderFocus::none;
  const auto live=SetupSliderSnapshot(focus,true);
  const bool conflict=setup_arrow_gesture.PendingTarget()||setup_footer_gesture.PendingTarget();
  if(setup_slider_focus_press){
    auto& pending=*setup_slider_focus_press;
    const bool same=live&&setup_slider_latest&&pending.art.key==setup_slider_latest->key&&
            pending.art.leaf==setup_slider_latest->leaf&&pending.art.parent==setup_slider_latest->parent&&
            pending.art.quad==setup_slider_latest->quad;
    if(!same||conflict||c.r3.u32==0||TrackMs()>pending.deadline)
      setup_slider_focus_press.reset();
    else if(focus==SetupSliderFocus::cars&&!pending.sent&&empty&&output){
      rex::xam::X_INPUT_KEYSTROKE key{};key.virtual_key=0x5811;key.flags=1;
      pending.sent=true;
      std::memcpy(output,&key,sizeof(key)); c.r3.u64=0;

      return true;
    }else if(focus==SetupSliderFocus::slider){
      const auto gesture=pending;
      setup_slider_focus_press.reset();
      if(setup_slider_lane.Down(live,gesture.press,false)){
        setup_slider_focus_release=false;

        if(gesture.released)setup_slider_lane.Up(live,gesture.last,false);
        else setup_slider_lane.Motion(live,gesture.last,false);
      }
    }
  }
  const auto move=setup_slider_lane.Poll(focus==SetupSliderFocus::slider?live:std::nullopt,
                                     empty&&output,c.r3.u32==0,conflict);
  if(!move||!output)return false;
  rex::xam::X_INPUT_KEYSTROKE key{};
  key.virtual_key=*move==full_auto::menu::TrackSliderTransaction::Direction::left?0x5812:0x5813;
  key.flags=1;
  std::memcpy(output,&key,sizeof(key));
  c.r3.u64=0;

  return true;
}
bool SetupSliderOwnsRelease() { return setup_slider_focus_release||setup_slider_lane.Captured(); }
void SetupSliderObserve(unsigned draw,unsigned camera,unsigned adjustment,float alpha) {
  if(!std::isfinite(alpha)||alpha<.15f||alpha>1.f)return;
  std::lock_guard lock(mouse_mutex);
  if(!SetupSliderEnabled())return;
  const auto parent=setup_parent(draw);
  const auto grand=setup_parent(parent);
  if(!grand)return;
  const SetupSliderBinding* binding=nullptr;
  for(const auto& candidate:setup_slider_bindings)
    if(candidate.element==grand&&SetupSliderBindingCurrent(candidate)){binding=&candidate;break;}
  if(!binding||std::string_view(CarStockId(parent).data())!="MultistateHorizontalButtonSlide"||
     std::string_view(CarStockId(draw).data())!="graphic_bg")return;
  const auto& w=*binding;
  const auto live=ProjectCard(draw,camera,adjustment);
  if(!live)return;
  const full_auto::menu::TrackSliderKey key{w.scope.root,w.widget,w.slot,GetCurrentThreadId(),
    static_cast<uint32_t>(steam_native_epoch),track_epoch};
  const SliderArtwork art{key,draw,parent,w.widget,TrackMs(),*live,true,true};
  const auto focus=ReadSetupSliderFocus(art);
  SetupSliderPointerPublish(w.scope.receiver,w.widget,w.slot,draw,parent,*live,
                            focus==SetupSliderFocus::slider,focus==SetupSliderFocus::cars);
}
}

void FullAutoBindSetupSliderCore(unsigned widget,unsigned core) {
  if(!widget||!core)return;
  std::lock_guard lock(mouse_mutex);
  const auto element=ResolveElement(widget);
  if(!element)return;
  for(size_t i=0;i<setup_slider_profiles.size();++i){
    const SetupSliderBinding w{setup_footer_scope,widget,element,core,setup_slider_profiles[i].slot};
    if(SetupSliderBindingCurrent(w)){setup_slider_bindings[i]=w;return;}
  }
}
void FullAutoPauseSettingsSlotBound(unsigned site,unsigned receiver,unsigned root,unsigned path,unsigned out,unsigned result){
#ifdef _WIN32
 if(result||!receiver||receiver>UINT32_MAX-324||!path||path>UINT32_MAX-62)return;
 std::array<char,32> id{};size_t n=0;
 for(;n+1<id.size();++n){
  const auto* q=full_auto::GuestAddress(path+2*static_cast<uint32_t>(n),2);
  if(!q||q[0]||(q[1]&&(q[1]<32||q[1]>126)))return;
  if(!q[1])break;
  id[n]=static_cast<char>(q[1]);
 }
 if(!n||n+1>=id.size())return;
 const auto h=Word(out);
 const auto tid=static_cast<uint32_t>(GetCurrentThreadId());
 const auto matched=full_auto::qa::ResolveSettingsSlot({site,receiver,root,Word(receiver,4),out,h,result,tid,{id.data(),n}});
 if(!matched)return;
 if(SettingsBackEnabled()){
   std::lock_guard lock(mouse_mutex);
   const auto word=[](unsigned at)->std::optional<unsigned>{
     return full_auto::GuestAddress(at,4)?std::optional(Word(at)):std::nullopt;
   };
   const auto pause=stock_pause_rows.Lookup(word,PausePointerAction::resume,stock_pause_receiver,tid);
   if(pause&&steam_native_epoch<UINT32_MAX){
     if(*matched==full_auto::qa::SettingsSlotID::select){
       InvalidateSettingsBack();
       settings_back_owner={receiver,root,tid,static_cast<uint32_t>(steam_native_epoch),pause->proof.generation};
     }
     if(settings_back_owner.receiver==receiver&&settings_back_owner.root==root&&settings_back_owner.tid==tid&&
        settings_back_owner.epoch==pause->proof.generation)
       settings_back_bindings[unsigned(*matched)]=h;
   }
 }
 if(PauseAudioEnabled()){
   std::lock_guard lock(mouse_mutex);
   const auto word=[](unsigned at)->std::optional<unsigned>{
     return full_auto::GuestAddress(at,4)?std::optional(Word(at)):std::nullopt;
   };
   const auto paused=stock_pause_rows.Lookup(word,PausePointerAction::resume,stock_pause_receiver,tid);
   if(paused&&steam_native_epoch<UINT32_MAX){
     const AudioMenuOwner owner{receiver,root,tid,static_cast<uint32_t>(steam_native_epoch),paused->proof.generation};
     if(*matched==AudioSetting::select){
       InvalidatePauseAudio();
       if(pause_audio_rows.Begin(owner))pause_audio_owner=owner;
     }
     if(*matched==AudioSetting::music||*matched==AudioSetting::sfx){
       const auto i=*matched==AudioSetting::music?0u:1u;
       if(pause_audio_rows.Bind(owner,*matched,h))pause_audio_visuals[i].bound=h;
     }
   }
 }
#endif
}

void FullAutoPauseAudioTypedReceipt(unsigned pc,unsigned h,unsigned typed,unsigned range){
#ifdef _WIN32
 if(!PauseAudioEnabled()||!h||!typed||typed>UINT32_MAX-24)return;
 std::optional<AudioSetting> setting;
 if(range&&(pc==0x8211EE54||pc==0x8211F454||pc==0x8211F9E4))setting=AudioSetting::music;
 if(range&&(pc==0x8211EEB8||pc==0x8211F4D4))setting=AudioSetting::sfx;
 if(!range&&(pc==0x8211F49C||pc==0x8211F9F0))setting=AudioSetting::music;
 if(!range&&pc==0x8211F51C)setting=AudioSetting::sfx;
 if(!setting)return;
 std::lock_guard lock(mouse_mutex);
 if(!pause_audio_owner.valid()||pause_audio_owner.tid!=GetCurrentThreadId())return;
 const auto el=ResolveElement(h),reg=RegistryObject(h);
 if(!el||!reg)return;
 pause_audio_rows.Typed(pause_audio_owner,*setting,h,reg,el,typed);
#endif
}

