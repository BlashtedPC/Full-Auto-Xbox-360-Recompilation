#include "full_auto_home_pretyped.h"
#include "prompt-pointer-intent.h"
#include "opening_skip_gate.h"
#include "port_inputs/FullAuto-MenuReadiness/track-slider-scope/track-slider-mouse-lane.h"
#include "track-arrow-pulse-press.h"
#include "car-footer-scope/loadout-footer-pointer-fence.h"
#include "generated/default/full_auto_pch.h"
#include "native_mouse.h"
#include "stock_record/stock_record_native.h"
#include "native_footer_scene_policy.h"
#include "settings_main_blank_fence.h"
#include "audio_rail_pilot.h"
#include "settings_main_category_click.h"
#include "home_footer_observer.h"
#include "home_native_blank_fence.h"
#include "home_settings_click.h"
#include "pause_stock_rows.h"
#include "pause_stock_draw.h"
#include "pause_stock_selection.h"
#include "pause_resume_gesture.h"
#include "pause_back_route.h"
#include "pause_settings_click_route.h"
#include "pause_settings_slots.h"
#include "pause_audio_registry.h"
#include "pause_settings_row_navigator.h"
#include "pause_audio_adjacent_click.h"
#include "car-footer-scope/car-footer-gesture.h"
#include "car-footer-scope/car-footer-ownership.h"
#include "track-setup-route-fence/track-setup-parent-route.h"
#include "setup_stock_focus_reader.h"
#include <unordered_map>
#include <rex/xam/input.h>
#include "mouse_gesture.h"
#include "arcade-back-gesture.h"
#include "arcade-render-ownership.h"
#include "arcade-projection-set.h"
#include "arcade-hover-route.h"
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

// Match the SDK's default no-overscan 16:9 output rectangle. Keep
// coordinates outside actual guest pixels ineligible for native actions.
std::optional<Point> NativeClientPoint(float x,float y,int w,int h,bool letterbox) {
  if(w<=0||h<=0||w>32768||h>32768||!(x>=0&&x<w&&y>=0&&y<h))return {};
  int left=0,top=0,width=w,height=h;
  if(letterbox){
    if(int64_t(w)*9>int64_t(h)*16){
      width=(h*16+4)/9;left=(w-width)/2;
    }else{
      height=(w*9+8)/16;top=(h-height)/2;
    }
  }
  if(width<=0||height<=0||!(x>=left&&x<left+width&&y>=top&&y<top+height))return {};
  return Point{(x-left)/width,(y-top)/height};
}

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
full_auto::menu::PauseBackRoute pause_back_route;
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
std::atomic<std::uint64_t> last_pause_list_paint{0};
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
full_auto::mouse::PromptPointerIntent prompt_pointer_intent;
bool permitted = false;
#ifdef _WIN32
full_auto::menu::HomeNativeBlankFence home_blank_fence;
full_auto::menu::HomeSettingsClick home_settings_click;
std::uint32_t home_settings_draw_focus=0;
struct HomeHover {
  Point point{};
  std::uint32_t root{};
  std::uint64_t view{}, expires{}, wait_until{};
  std::uint32_t previous_selection{};
  bool pending{};
  std::uint32_t dwell_target{};
  std::uint64_t dwell_since{};
  std::uint32_t goal{};
  void Reset() { *this={}; }
};
HomeHover home_hover;
full_auto::arcade::HoverRest home_hover_rest;
uint64_t last_home_hover_step=0;
full_auto::menu::HomeSettingsClick::Scene HomeSettingsScope(Point p,std::uint64_t now);

#endif
#ifdef _WIN32
full_auto::menu::SettingsMainBlankFence settings_main_blank;
using AudioPilot=full_auto::menu::FrontAudioRailPilot;
AudioPilot audio_pilot;
AudioPilot::Scene audio_pilot_scene;
std::array<std::uint32_t,4> audio_pilot_widgets{};
std::uint64_t audio_pilot_epoch{};
constexpr std::array<std::string_view,4> kAudioPilotNames{"sldMMusic","sldMSFX","sldGMusic","sldGSFX"};

full_auto::menu::SettingsMainCategoryClick settings_main_category;
#endif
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
// Network is the original stock fourth card, not a service-auth override.
// Native action type (record+8), not the independently named Home paint role.
constexpr unsigned kHomeNetworkSlot=1;
// Stock sub_82130B20 sorts the constructed vector via sub_821350C0.
// Use the physical ordinal of the CURRENT exact stock record after sorting.
unsigned HomeNativeOrdinal(const std::array<uint32_t,5>& fields,unsigned type) {
  if(type>=fields.size()||!fields[type])return UINT32_MAX;
  uint32_t first=UINT32_MAX;
  for(auto field:fields){if(!field)return UINT32_MAX;first=std::min(first,field);}
  const auto delta=fields[type]-first;
  return delta%12==0&&delta/12<fields.size()?delta/12:UINT32_MAX;
}
struct HomeNetworkRelease {
  uint32_t owner{};
  uint64_t view{};
  std::array<Card,5> cards{};
};
std::optional<HomeNetworkRelease> network_release;
bool network_release_mouse=false;
// Physical mouse Network press: owner/identity/geometry captured at real down.
std::optional<HomeNetworkRelease> network_mouse_down;

// Same release-time identity and original five-card geometry, including the
// off-pointer cards; stale geometry is never sufficient to dispatch a click.
bool SameHomeNetworkIdentity(const HomeNetworkRelease& before,uint32_t current_owner,
    uint64_t current_view,const std::array<Card,5>& after) {
  if(!current_owner||before.owner!=current_owner||!current_view||
     current_view==UINT64_MAX||before.view!=current_view)return false;
  for(unsigned i=0;i<after.size();++i){
    const auto& a=before.cards[i];const auto& b=after[i];
    if(!a.field||!a.handle||!a.element||a.field!=b.field||a.handle!=b.handle||a.element!=b.element)
      return false;
  }
  return true;
}
bool SameHomeNetworkRelease(const HomeNetworkRelease& before,uint32_t current_owner,
    uint64_t current_view,const std::array<Card,5>& after) {
  if(!SameHomeNetworkIdentity(before,current_owner,current_view,after))return false;
  for(unsigned i=0;i<after.size();++i){
    const auto& a=before.cards[i];const auto& b=after[i];
    for(unsigned j=0;j<4;++j){
      const auto close=[](const Point& x,const Point& y){
        const auto delta=std::hypot(x[0]-y[0],x[1]-y[1]);
        return std::isfinite(delta)&&delta<.002f;
      };
      if(!close(a.quad[j],b.quad[j])||!close(a.parent_quad[j],b.parent_quad[j]))return false;
    }
  }
  return true;
}
void CancelHomeNetworkRelease() {
  if(pending&&pending->slot==kHomeNetworkSlot)pending.reset();
  network_release.reset();network_release_mouse=false;
}

uint32_t Word(uint32_t address, uint32_t offset = 0) {
  if (address == 0 || address > UINT32_MAX - offset - 3) return 0;
  const auto* p = full_auto::GuestAddress(address + offset, 4);
  return p ? uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3] : 0;
}

// Stock constructor append (82130290) can relocate the vector; its transient
// last-record pointers (82130748) may never be dereferenced after construction.
// Rebind by the authoritative live scene+20 vector of exactly five unique
// native types. Stock may reorder it after constructor append. Each record
// is twelve bytes: handle, stock auxiliary, action type.
std::optional<std::array<uint32_t,5>> CurrentHomeFields(uint32_t scene) {
  if(!scene||scene>UINT32_MAX-23)return {};
  const auto table=Word(scene,20);
  constexpr uint32_t bytes=5*12;
  if(!table||table>UINT32_MAX-8-bytes||!full_auto::GuestAddress(table,8+bytes)||
     Word(table,4)!=bytes)return {};
  std::array<uint32_t,5> out{};
  for(unsigned ordinal=0;ordinal<out.size();++ordinal){
    const auto field=table+8+12*ordinal;
    const auto type=Word(field,8);
    if(type>=out.size()||out[type])return {};
    out[type]=field;
  }
  // Recheck all metadata after the first pass. A partially observed sort or
  // vector relocation must abstain, never mix old and new record identities.
  for(unsigned type=0;type<out.size();++type)if(!out[type]||Word(out[type],8)!=type)return {};
  // Recheck owning vector and extent last; later native tick can retry.
  if(Word(scene,20)!=table||Word(table,4)!=bytes)return {};
  return out;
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

// Allow ordinary stock tile animation without changing the original native
// identities or the selected tile's bounded displacement. Nonselected tiles
// may move freely within their valid native projected hulls. Full fresh Pick
// is still mandatory before dispatch; no synthetic or stale acceptance.
bool ValidAnimatedHomeQuad(const Quad& q) {
  float orientation=0;
  for(unsigned j=0;j<4;++j){
    const auto& a=q[j];const auto& b=q[(j+1)%4];const auto& c=q[(j+2)%4];
    if(!std::isfinite(a[0])||!std::isfinite(a[1])||std::hypot(b[0]-a[0],b[1]-a[1])<.001f)return false;
    const auto turn=Cross(a,b,c);
    if(!std::isfinite(turn)||std::abs(turn)<.000001f||(orientation&&orientation*turn<=0))return false;
    orientation=turn;
  }
  return true;
}
bool BoundedNetworkMotion(const HomeNetworkRelease& before,uint32_t current_owner,
                          uint64_t current_view,const std::array<Card,5>& after) {
  if(!SameHomeNetworkIdentity(before,current_owner,current_view,after))return false;
  for(unsigned i=0;i<after.size();++i){
    const auto& card=after[i];
    if(!ValidAnimatedHomeQuad(card.quad)||!ValidAnimatedHomeQuad(card.parent_quad))return false;
  }
  // Maximum selected tile motion relative to original down, never an accumulated
  // per-frame drift. Actual point ownership must be confirmed on release/drain.
  const auto& a=before.cards[kHomeNetworkSlot];const auto& b=after[kHomeNetworkSlot];
  for(unsigned j=0;j<4;++j){
    const auto limit=[](const Point& x,const Point& y){return std::hypot(x[0]-y[0],x[1]-y[1])<=.12f;};
    if(!limit(a.quad[j],b.quad[j])||!limit(a.parent_quad[j],b.parent_quad[j]))return false;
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

struct NativeFace {
  unsigned kind{}, receiver{}, root{}, tile{}, art{}, thread{};
  uint64_t epoch{}, view{}, seen{}, previous{};
  Quad quad{};
  bool Same(const NativeFace& y)const{
    return kind==y.kind&&receiver==y.receiver&&root==y.root&&tile==y.tile&&art==y.art&&
      thread==y.thread&&epoch==y.epoch&&view==y.view;
  }
  bool Live(uint64_t now,uint64_t current)const{
    return kind&&receiver&&root&&tile&&art&&thread&&view&&view==current&&previous&&
      seen>=previous&&seen-previous>=7&&seen<=now&&now-seen<=80;
  }
};
struct NativeFaceClick {
  std::array<NativeFace,2> face{};
  NativeFace down{}, queued{};
  Point origin{}, released{};
  uint64_t expires{};
  bool held{}, dragged{}, swallow_up{};
  void Reset(){
    if(held)swallow_up=true;
    face={};down={};queued={};held=false;dragged=false;expires=0;
  }
  const NativeFace* Pick(Point p,uint64_t now,uint64_t view)const{
    const NativeFace* match=nullptr;
    for(const auto& a:face)if(a.Live(now,view)&&Inside(a.quad,p,.003f)){
      if(match)return nullptr;
      match=&a;
    }
    return match;
  }
  bool Edge(bool is_down,bool enabled,Point p,uint64_t now,uint64_t view){
    if(is_down){
      if(held||swallow_up)return true;
      if(!enabled)return false;
      const auto* f=Pick(p,now,view);
      if(!f)return false;
      down=*f;origin=p;held=true;dragged=false;queued={};return true;
    }
    if(std::exchange(swallow_up,false))return true;
    if(!std::exchange(held,false))return false;
    const auto* f=enabled&&!dragged?Pick(p,now,view):nullptr;
    if(f&&down.Same(*f)&&full_auto::mouse::StillClick(origin[0],origin[1],p[0],p[1])){
      queued=*f;released=p;expires=now+135;
    }
    down={};return true;
  }
  void Move(bool valid,Point p){
    if(held&&(!valid||!full_auto::mouse::StillClick(origin[0],origin[1],p[0],p[1])))dragged=true;
  }
};
NativeFaceClick native_face_click;
struct NativeCardHover {
  std::array<NativeFace,32> paint{};
  Point pointer{};
  uint64_t expires{}, since{}, last_step{};
  unsigned target{}, prior{}, goal{};
  bool moving{};
  full_auto::arcade::HoverRest rest{};
  void Cancel(){moving=false;target=prior=goal=0;expires=since=0;}
  void Clear(){Cancel();paint={};}
  void Move(bool valid,Point p,uint64_t now){
    if(!valid){Cancel();return;}
    if(!moving&&rest.Holds(p,0,0))return;
    pointer=p;expires=now+560;moving=true;
  }
  void Observe(const NativeFace& f){
    auto match=std::ranges::find_if(paint,[&](const NativeFace& a){
      return a.kind==f.kind&&a.tile==f.tile&&a.receiver==f.receiver&&a.epoch==f.epoch;});
    if(match==paint.end())match=std::ranges::find_if(paint,[&](const NativeFace& a){
      return !a.seen||f.seen<a.seen||f.seen-a.seen>115;});
    if(match==paint.end())return;
    // Prefer a square's authored face over a simultaneous inset lock icon.
    if(f.previous==1&&match->previous==0&&match->seen&&f.seen>=match->seen&&f.seen-match->seen<=40)return;
    *match=f;
  }
};
NativeCardHover native_card_hover;
NativeCardHover locked_preview_art;
// Separate visual witnesses: never stored in the stock click or directional cache.
std::array<NativeFace,3> locked_calibrated_outer{};
NativeFace python_outer_calibration{};
bool locked_preview_mouse{};
Point locked_preview_pointer{};
uint64_t locked_preview_since{};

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
  Clock::time_point muted_rb_stamp{};
  uint64_t muted_rb_generation{},muted_rb_view{};
  uint32_t muted_rb_element{},muted_rb_control{};

  uint32_t hover_active_sender{},hover_active_element{};
  uint8_t hover_active_card=UINT8_MAX;
  uint32_t hover_table{},hover_table_bytes{};
  uintptr_t hover_title{};
  std::optional<full_auto::arcade::ArcadeProjectionSet> extras;
} arcade_menu;
std::optional<Point> arcade_press,arcade_release;
// A click on a mode card: the row is stepped to that card, then it gets Accept.
struct ArcadeAccept { Clock::time_point start{},step{}; uint32_t card{}; } arcade_accept;
full_auto::arcade::HoverRoute arcade_hover;
full_auto::arcade::HoverScope ArcadeHoverScope(){
  return {arcade_menu.owner.scene,arcade_menu.owner.root,arcade_menu.thread,
          arcade_menu.owner.generation,steam_native_epoch,arcade_menu.cards_root,
          arcade_menu.hover_table,arcade_menu.hover_table_bytes,arcade_menu.hover_title};
}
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
  // Each card here keeps its own draw time, so a hit on one does not wait for
  // another card to be drawn. PointToPoint is in both captures.
  const bool extra_is_point=extra.card&&extra.card->card==full_auto::arcade::Card::PointToPoint;
  const bool hit_extra=fresh&&extra.card&&!over_back&&(!over_point||extra_is_point);
  if(hit_extra){owner.sender=extra.card->sender;owner.resolved_sender=extra.card->element;}
  const bool conflict=(over_back&&over_point)||(over_extra&&(over_back||(over_point&&!extra_is_point)))||
                      extra.state==full_auto::arcade::ArcadePickState::ambiguous;
  return {owner,arcade_menu.frame,stamp,
      focused,fresh,false,permitted,hit_back||hit_point||hit_extra,conflict,
      full_auto::IsFullAutoFrontEnd(),now-arcade_menu.root_ready<=100ms};
}

using namespace full_auto::menu;
TrackSetupParentRoute track_parent;
TrackSetupOpenProjection track_art;
CarFooterPick track_parent_aux_pick;
CarFooterGesture track_parent_aux_gesture;
LoadoutFooterPointerFence track_parent_aux_fence;
CarFooterScope track_parent_aux_scope{};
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
// The mode card's place in the row when stepping right, or 5 if it is not one.
unsigned ArcadeCardPlace(uint32_t element){
  const auto id=CarStockId(element);
  for(const auto& rule:full_auto::arcade::rules)if(rule.name==id.data()){
    const auto& order=full_auto::arcade::HoverRoute::kRightOrder;
    return static_cast<unsigned>(std::ranges::find(order,static_cast<uint8_t>(rule.card))-order.begin());
  }
  return 5;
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

// Frozen TU1 Track Menu registration: exactly the same stock lookup
// assets as the existing child Accept (btnA), Loadout Back (btnB), and
// Loadout Settings (btnRB), but explicitly owned by this parent.
constexpr std::array kTrackParentAuxSlots{
  CarFooterSlot{CarFooterIntent::accept,0x820FFE90,8,"btnA",false},
  CarFooterSlot{CarFooterIntent::back,0x820FFEA4,12,"btnB",false},
  CarFooterSlot{CarFooterIntent::settings,0x820FFE58,280,"btnRB",true}
};
CarFooterScope CurrentTrackParentAuxScope() {
  if(!enabled||!permitted||!track_opener||!track_epoch||
     !track_thread||track_thread!=GetCurrentThreadId())return {};
  const auto& o=*track_opener;
  if(!o.receiver||o.receiver>UINT32_MAX-280||
      Word(o.receiver,4)!=o.root||Word(o.receiver,16)!=o.sender)return {};
  const auto* mode=full_auto::GuestAddress(kTrackSetupOpenModeByte,1);
  if(!mode||*mode==1)return {};
  return {o.receiver,o.root,track_thread,track_epoch};
}
std::uint32_t TrackParentAuxSender(CarFooterScope p,const CarFooterSlot& slot,std::uint32_t art) {
  if(!p.receiver||p!=CurrentTrackParentAuxScope()||!art)return 0;
  const auto root=ResolveElement(p.root);
  const auto sender=ResolveElement(Word(p.receiver,slot.offset));
  const auto authored=Word(art,40);
  const auto glyph=slot.intent==CarFooterIntent::accept?"A_Button1":
        slot.intent==CarFooterIntent::back?"B_Button1":"RB_Button";
  if(!root||!sender||!authored||Word(authored,40)!=sender||
      std::string_view(CarStockId(sender).data())!=slot.name||
      std::string_view(CarStockId(authored).data())!=glyph||
      std::string_view(CarStockId(art).data())!="imgButtonBG"||(Word(sender,236)&4u))return 0;
  const auto focus=StockReceiverForSeat(true,0,[](uint32_t addr)->std::optional<uint32_t>{
    return full_auto::GuestAddress(addr,4)?std::optional(Word(addr)):std::nullopt;
  },[](uint32_t handle)->std::optional<uint32_t>{
    const auto e=ResolveElement(handle);return e?std::optional(e):std::nullopt;
  });
  const auto child=ResolveElement(track_child_root);
  const auto parent=[](uint32_t x){return Word(x,40);};
  if(!focus||WithinCarScene(focus->element,child,parent))return 0;
  return CarFooterOwnsRender(root,sender,sender,art,focus->element,false,true,parent)?sender:0;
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
  track_parent_aux_scope={};
  track_parent_aux_pick.PublishScope({});
  track_parent_aux_gesture.Invalidate();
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
{
      last_exact_in_race_menu_paint.store(ResumeMs(),std::memory_order_relaxed);
      last_pause_list_paint.store(ResumeMs(),std::memory_order_relaxed);
    }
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
  pause_back_route.Cancel();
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
  press.reset();network_mouse_down.reset();
  steam_press.reset();
  steam_scene=0;
  pending.reset();
  network_release.reset();network_release_mouse=false;
}

// Called under mouse_mutex from either UI or raw input lifecycle callbacks.
// No acquisition of the Arcade constructor lock in the opposite order.
void InvalidatePointerSurface(bool keep_native_settings_bindings=true) {
  native_face_click.Reset();native_card_hover.Clear();locked_preview_art.Clear();locked_calibrated_outer={};python_outer_calibration={};locked_preview_mouse=false;arcade_hover.Reset();
  settings_main_category.Cancel();
  settings_main_blank.ClearScene();
  audio_pilot.Reset();audio_pilot_scene.focus=0;
  FullAutoAchievementPointerInvalidate();
  home_blank_fence.Clear();home_settings_click.Cancel();home_settings_draw_focus=0;home_hover.Reset();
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

// Pure geometry test on a named snapshot. This never grants dispatch authority;
// callers of Pick still require live freshness, while held Network release may
// use it only to prove a bounded up point still belongs to the original tile.
std::optional<Hit> PickGeometry(const std::array<Card,5>& geometry,Point point,Clock::time_point now) {
  std::optional<Hit> hit;
  for (unsigned i = 0; i < geometry.size(); ++i) {
    const Card& card = geometry[i];
    // Reject an ambiguous point even when another card only covers its edge.
    if (!Inside(card.quad, point, 0)) continue;
    if (hit) return {};
    hit = Hit{i, point, card.handle, now};
  }
  if (hit && (!Inside(geometry[hit->slot].quad, point, 0.010f) ||
              !Inside(geometry[hit->slot].parent_quad, point, 0.004f))) return {};
  return hit;
}
std::optional<Hit> Pick(Point point, Clock::time_point now) {
  if (!HasUsableCards(now)) return {};
  return PickGeometry(cards,point,now);
}

// Snapshot the actual verified mouse-down. Steam and other tiles keep their old
// routes. No action until the native tick repeats the FULL original Pick.
void BeginNetworkMousePress(const std::optional<Hit>& hit,bool permitted_click) {
  network_mouse_down.reset();
  if(!permitted_click||!hit||hit->slot!=kHomeNetworkSlot)return;
  HomeNetworkRelease proof{owner,steam_native_epoch,cards};
  if(!HasUsableCards(hit->stamp)||!SameHomeNetworkRelease(proof,owner,steam_native_epoch,cards)||
     cards[kHomeNetworkSlot].handle!=hit->handle)return;
  network_mouse_down=std::move(proof);
}
bool QueueNetworkMouseUp(const Hit& down,const HomeNetworkRelease& proof,Point up,
                         Clock::time_point now,bool permitted_click) {
  if(!permitted_click||down.slot!=kHomeNetworkSlot||now<down.stamp||now-down.stamp>350ms||
     !full_auto::mouse::StillClick(down.point[0],down.point[1],up[0],up[1]))return false;
  if(!BoundedNetworkMotion(proof,owner,steam_native_epoch,cards)||
     cards[kHomeNetworkSlot].handle!=down.handle)return false;
  // Even when up geometry is stale, the unchanged DOWN snapshot must prove
  // unique original quad ownership and inset. Never dispatch the stale snapshot.
  const auto original=PickGeometry(proof.cards,up,now);
  if(!original||original->slot!=down.slot||original->handle!=down.handle)return false;
  if(HasUsableCards(now)){
    
    const auto current=Pick(up,now);
    if(!current||current->slot!=down.slot||current->handle!=down.handle)return false;
  }
  // Physical hold and dispatch freshness are separate: original down is
  // bounded above, and the actual left-up starts the 100 ms dispatch lease.
  // All live geometry is checked again before stock dispatch.
  pending=Hit{down.slot,up,down.handle,now};network_release=proof;network_release_mouse=true;
#ifdef _WIN32
  home_hover.Reset();
#endif
  
  return true;
}

// Only called after the existing fresh, unambiguous down/up picks agreed.
void QueueHomeRelease(const Hit& hit) {
  network_release.reset();network_release_mouse=false;
  pending=hit;
  if(hit.slot!=kHomeNetworkSlot)return;
  HomeNetworkRelease proof{owner,steam_native_epoch,cards};
  if(!HasUsableCards(hit.stamp)||!SameHomeNetworkRelease(proof,owner,steam_native_epoch,cards)||
     cards[kHomeNetworkSlot].handle!=hit.handle){pending.reset();return;}
  network_release=std::move(proof);
#ifdef _WIN32
  // A pending synthetic hover must not compete with this explicit click.
  home_hover.Reset();
#endif
}

// The first key bound to Start.
rex::VirtualKey PauseKey() {
  const auto item=REX_SETTINGS().Find("hid.keybind_start");
  if(!item)return rex::VirtualKey::kNone;
  std::string_view value=(*item)->GetText();
  if(value.size()>=2&&value.front()=='"')value=value.substr(1,value.size()-2);
  value=value.substr(0,value.find(','));
  while(!value.empty()&&value.back()==' ')value.remove_suffix(1);
  return rex::ParseVirtualKey(value);
}

// The game's menus differ in what they read: card rows take menu key events, lists take the
// stick. So a step goes out both ways. The wheel sends a sideways key and an up or down
// flick; W and S are up and down both ways. A key event no screen takes within a quarter of
// a second is dropped, so it cannot move a later screen.
std::atomic<std::uint32_t> menu_key{0};
std::atomic<std::int64_t> menu_key_until{0};
std::int64_t MenuStepMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
void StepMenu(int way,bool wheel) {
  menu_key.store(wheel?(way>0?0x5813u:0x5812u):(way>0?0x5810u:0x5811u));
  menu_key_until.store(MenuStepMs()+250);
  full_auto::StepTitleStick(way);
}
struct SeenLegend { full_auto::LegendGlyph glyph{}; std::int64_t at{}; };
std::mutex legend_mutex;
std::array<SeenLegend,16> legends;
std::atomic<bool> shift_held{false};
std::atomic<std::int64_t> car_select_painted{0};
std::atomic<std::int64_t> lobby_list_painted{0};
std::atomic<std::int64_t> track_menu_painted{0};
std::atomic<unsigned> camera_arrows{0};
std::atomic<std::int64_t> tiles_painted{0};
std::atomic<std::int64_t> updown_painted{0};
bool InRacePlay() {
  return full_auto::IsFullAutoRaceScene()&&!full_auto::HasNativeInRaceMenuShownRecently();
}
class MenuPointer final : public rex::ui::IUIEventListener {
 public:
  void OnUIEvent(const rex::ui::UIEvent& event) override {
    using Type = rex::ui::UIEvent::Type;
    switch (event.GetType()) {
      case Type::kMinimized: case Type::kClosing: case Type::kFocus:
      case Type::kResize: case Type::kDPIChanged: case Type::kMonitorUpdate: {
        std::lock_guard lock(mouse_mutex);
        prompt_pointer_intent.Clear();
        native_mouse_activity.store(false,std::memory_order_relaxed);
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
    const bool active=ui&&ui->IsFocused()&&!ui->IsExclusiveInputActive()&&!event.handled;
    // In a race the mouse buttons are the player's weapons and camera: leave them alone.
    if((event.type==Type::kButtonDown||event.type==Type::kButtonUp)&&active&&InRacePlay())return;
    // A click on one of the button pictures (or its label) presses that button.
    if((event.type==Type::kButtonDown||event.type==Type::kButtonUp)&&active&&event.button==rex::MouseButton::kLeft){
      std::lock_guard lock(mouse_mutex);
      const auto point=permitted?ClientPoint(event):std::nullopt;
      full_auto::LegendGlyph shown[16];
      const auto count=point?full_auto::RecentLegendGlyphs(shown,16):0;
      // Stacked arrows' boxes overlap: take the one whose middle is nearest.
      const full_auto::LegendGlyph* hit=nullptr;float nearest=0.f;
      for(std::size_t i=0;i<count;++i){
        const auto& g=shown[i];
        if((*point)[0]<g.x0||(*point)[0]>g.x1||(*point)[1]<g.y0||(*point)[1]>g.y1)continue;
        const float dx=(*point)[0]-(g.x0+g.x1)*.5f,dy=(*point)[1]-(g.y0+g.y1)*.5f,away=dx*dx+dy*dy;
        if(!hit||away<nearest){hit=&g;nearest=away;}
      }
      if(hit){
        const auto& g=*hit;
        if(event.type==Type::kButtonDown){
          menu_key.store(g.code==0x5808?0x5800:g.code);menu_key_until.store(MenuStepMs()+250);
          // Lists and tile rows also read the stick.
          if(g.code>=0x5810&&g.code<=0x5813)
            full_auto::StepTitleStick(g.code==0x5810||g.code==0x5813?1:-1,g.code>=0x5812);
        }
        event.button=rex::MouseButton::kNone;event.handled=true;
        return;
      }
    }
    if(event.type==Type::kWheel){
      std::lock_guard lock(mouse_mutex);
      static float turned=0.f;
      if(!active||!permitted||InRacePlay()){turned=0.f;return;}
      turned+=event.scroll_y;
      const int whole=static_cast<int>(turned);
      if(whole){
        turned-=static_cast<float>(whole);
        // The pause menu only reads up and down.
        // Sideways along a row of tiles; up and down where the screen shows up and down arrows.
        StepMenu(whole>0?1:-1,!full_auto::HasNativeInRaceMenuShownRecently()&&MenuStepMs()-updown_painted.load()>150);
      }
      return;
    }
    // W and S move up and down lists and the pause menu. Not in an online lobby, where
    // they are also the game's triggers and W removes the highlighted player.
    if(event.type==Type::kKeyDown&&active&&!InRacePlay()&&!full_auto::InOnlineSession()&&
       (event.key==rex::VirtualKey::kW||event.key==rex::VirtualKey::kS)){
      std::lock_guard lock(mouse_mutex);
      if(permitted)StepMenu(event.key==rex::VirtualKey::kW?1:-1,false);
    }
    MenuInputEvent(event);
    // A click in an online lobby that hit nothing must not reach the game as A, which
    // would start the match.
    if((event.type==Type::kButtonDown||event.type==Type::kButtonUp)&&!event.handled&&
       event.button==rex::MouseButton::kLeft&&active&&(full_auto::InOnlineSession()||
       (full_auto::IsFullAutoRaceScene()&&full_auto::HasNativeInRaceMenuShownRecently()))){
      std::lock_guard lock(mouse_mutex);
      if(permitted){event.button=rex::MouseButton::kNone;event.handled=true;}
    }
  }

  void MenuInputEvent(rex::InputEvent& event) {
    using Type = rex::InputEvent::Type;
    const bool focused=ui&&ui->IsFocused()&&!ui->IsExclusiveInputActive()&&event.type!=Type::kFocusLost;
    full_auto::FullAutoIntroContext(focused);
    using Key=full_auto::intro::DeviceKey;
    auto intro_key=Key::other;
    const bool keyboard=event.type==Type::kKeyDown||event.type==Type::kKeyUp;
    // Esc pauses a race and closes its pause menu. It is the Back key in menus, so in a race,
    // and on the pause menu's main list, it is passed on as the player's Start key instead,
    // down and up alike. The pause menu's own pages keep it as Back.
    static rex::VirtualKey esc_sent=rex::VirtualKey::kNone;
    if(keyboard&&event.key==rex::VirtualKey::kEscape){
      if(event.type==Type::kKeyDown&&!event.repeat)
        esc_sent=focused&&!event.handled&&full_auto::IsFullAutoRaceScene()&&(!full_auto::HasNativeInRaceMenuShownRecently()||ResumeMs()-last_pause_list_paint.load(std::memory_order_relaxed)<=160)
            ?PauseKey():rex::VirtualKey::kNone;
      if(esc_sent!=rex::VirtualKey::kNone)event.key=esc_sent;
    }
    if(event.type==Type::kFocusLost){shift_held.store(false);camera_arrows.store(0);}
    // On car select the arrows only turn the camera: they are kept from the keyboard driver,
    // which would also use them to change the car and its paint.
    if(keyboard){
      const unsigned arrow=event.key==rex::VirtualKey::kLeft?1u:event.key==rex::VirtualKey::kRight?2u:
                           event.key==rex::VirtualKey::kUp?4u:event.key==rex::VirtualKey::kDown?8u:0u;
      const bool car=focused&&MenuStepMs()-car_select_painted.load()<=150;
      if(arrow&&event.type==Type::kKeyUp&&(camera_arrows.fetch_and(~arrow)&arrow)){event.key=rex::VirtualKey::kNone;event.handled=true;return;}
      if(arrow&&event.type==Type::kKeyDown&&car){camera_arrows.fetch_or(arrow);event.key=rex::VirtualKey::kNone;event.handled=true;return;}
    }
    if(keyboard&&(event.key==rex::VirtualKey::kShift||event.key==rex::VirtualKey::kLShift||event.key==rex::VirtualKey::kRShift))
      shift_held.store(event.type==Type::kKeyDown);
    // R is the game's X button where the footer shows it: Change Skin on car select (where Space
    // does nothing) and Track Setup on the track menu (where Space works too).
    static bool r_sent=false;
    if(keyboard&&(event.key==rex::VirtualKey::kR||event.key==rex::VirtualKey::kSpace)){
      const bool car=focused&&MenuStepMs()-car_select_painted.load()<=150;
      if(event.key==rex::VirtualKey::kR){
        if(event.type==Type::kKeyDown&&!event.repeat)
          r_sent=car||(focused&&MenuStepMs()-track_menu_painted.load()<=150);
        if(r_sent)event.key=rex::VirtualKey::kSpace;
      } else if(car&&event.type==Type::kKeyDown){event.key=rex::VirtualKey::kNone;event.handled=true;return;}
    }
    const bool mouse=event.type==Type::kButtonDown||event.type==Type::kButtonUp;
    // Any later input cancels a deferred Network gesture. Release below can
    // enqueue its own newly authenticated click; never resurrect an old one.
    if(keyboard||mouse||event.type==Type::kMotion){
      std::lock_guard lock(mouse_mutex);
      // The held proof may survive only the actual left-up or a permitted
      // within-tolerance pointer move. New buttons or keyboard invalidate it.
      if(keyboard||(mouse&&(event.button!=rex::MouseButton::kLeft||event.type==Type::kButtonDown)))
        network_mouse_down.reset();
      CancelHomeNetworkRelease();
    }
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
      prompt_pointer_intent.Clear();
      native_mouse_activity.store(false,std::memory_order_relaxed);
      InvalidatePointerSurface();
      return;
    }
    if(event.type==Type::kButtonDown||event.type==Type::kKeyDown){
      std::lock_guard lock(mouse_mutex);
      arcade_hover.Cancel();
    }
    if (event.type == Type::kMotion) {
      if (!enabled.load(std::memory_order_relaxed)) return;
      std::lock_guard lock(mouse_mutex);
      const auto point = ClientPoint(event);
      if(prompt_pointer_intent.Move(point&&focused&&!event.handled&&permitted,
                                   event.x,event.y))
        native_mouse_activity.store(true,std::memory_order_relaxed);
      home_settings_click.Move(point&&focused&&!event.handled&&permitted,point.value_or(Point{}));
      const auto hs=TrackMs();
      // Pointing at a dimmed card no longer scrolls the menu to it: A/D or the wheel do.
      home_hover.Reset();
      audio_pilot.Move(point&&focused&&!event.handled&&permitted,point.value_or(Point{}));
      settings_main_category.Move(point&&focused&&!event.handled&&permitted,
          static_cast<int>(event.x),static_cast<int>(event.y));
      SetupSliderMotion(event.handled||!permitted,point);
      native_face_click.Move(point&&focused&&!event.handled&&permitted,point.value_or(Point{}));
      const auto hover_at=TrackMs();
      native_card_hover.Move(point&&focused&&!event.handled&&permitted,point.value_or(Point{}),hover_at);
      const auto next=point.value_or(Point{});
      const bool mouse_here=point&&focused&&!event.handled&&permitted;
      if(!locked_preview_mouse||std::abs(next[0]-locked_preview_pointer[0])>.003f||
         std::abs(next[1]-locked_preview_pointer[1])>.003f)locked_preview_since=hover_at;
      locked_preview_mouse=mouse_here;
      locked_preview_pointer=next;
      const bool arcade_fresh=arcade_menu.owned_stamp!=Clock::time_point{}&&
          Clock::now()-arcade_menu.owned_stamp<=100ms;
      if(point&&focused&&!event.handled&&permitted&&arcade_fresh&&!arcade_press&&!steam_arcade_press&&
         !arcade_release&&!steam_arcade_release)
        arcade_hover.Move(ArcadeHoverScope(),*point,hs);
      else arcade_hover.Cancel();
      if(point&&!event.handled)car_gesture.Move(static_cast<int>(event.x),static_cast<int>(event.y));
      else car_gesture.Invalidate();
      if(point&&!event.handled){
        loadout_gesture.Move(static_cast<int>(event.x),static_cast<int>(event.y));
        track_parent_aux_gesture.Move(static_cast<int>(event.x),static_cast<int>(event.y));
      }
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
      if (press && (!point || event.handled || !focused || !permitted ||
                    !full_auto::mouse::StillClick(press->point[0], press->point[1],
                                                (*point)[0], (*point)[1]))){
        press.reset();network_mouse_down.reset();
      }
      // Never swallow motion: racing and Guide pointer motion remain intact.
      return;
    }
    if (event.button != rex::MouseButton::kLeft ||
        (event.type != Type::kButtonDown && event.type != Type::kButtonUp)) return;
    const auto point = ClientPoint(event);
    std::lock_guard lock(mouse_mutex);
    const bool button_down=event.type==Type::kButtonDown;
    struct ClearNetworkMouseUp {
      bool release;
      ~ClearNetworkMouseUp(){if(release)network_mouse_down.reset();}
    } clear_network_mouse_up{!button_down};
    // Arcade mode select draws an "Accept" prompt that nothing hit-tests. Footer prompts
    // are evenly spaced, so it is one prompt width to the left of the proven Back art.
    static bool accept_prompt_press=false;
    {
      const auto now=Clock::now();
      const auto& v=arcade_menu.visual;
      const float left=std::min({v[0][0],v[1][0],v[2][0],v[3][0]}),right=std::max({v[0][0],v[1][0],v[2][0],v[3][0]});
      const float top=std::min({v[0][1],v[1][1],v[2][1],v[3][1]}),bottom=std::max({v[0][1],v[1][1],v[2][1],v[3][1]});
      const bool over=!event.handled&&enabled&&permitted&&point&&ui&&ui->IsFocused()&&!ui->IsExclusiveInputActive()&&
          arcade_menu.stable>=2&&now-arcade_menu.back_stamp<=100ms&&arcade_menu.hover_active_element&&
          (*point)[0]>=left-1.6f*(right-left)&&(*point)[0]<left&&(*point)[1]>=top&&(*point)[1]<=bottom;
      if(button_down)accept_prompt_press=over;
      if(accept_prompt_press){
        if(!button_down){
          accept_prompt_press=false;
          if(over){arcade_accept={now,{},arcade_menu.hover_active_element};arcade_hover.Cancel();}
        }
        native_mouse_activity.store(true,std::memory_order_relaxed);
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
    }
    // Settings main page: a left click on "Back" would otherwise count as Accept.
    static bool back_prompt_press=false;
    if(button_down)back_prompt_press=!event.handled&&enabled&&permitted&&point&&ui&&ui->IsFocused()&&
        !ui->IsExclusiveInputActive()&&settings_main_blank.BackPrompt(*point,steam_native_epoch,TrackMs());
    if(back_prompt_press){
      if(!button_down)back_prompt_press=false;
      event.button=rex::MouseButton::kRight;return;  // the game's own Back binding
    }
    const bool pointer_block=event.handled||!point||!ui||!ui->IsFocused()||ui->IsExclusiveInputActive()||
        (button_down&&(swallowed||require_release||track_press||arcade_press||steam_press||steam_arcade_press));
    // An actual unconsumed pointer-down chooses KB/M even if the game
    // cannot activate the face under it. A button-up never changes family.
    if(button_down&&prompt_pointer_intent.Click(enabled&&permitted&&!pointer_block))
      native_mouse_activity.store(true,std::memory_order_relaxed);
    if(native_face_click.Edge(button_down,enabled&&permitted&&!pointer_block&&dirty_pointer_owner==-1,
         point.value_or(Point{}),TrackMs(),steam_native_epoch)){
      native_mouse_activity.store(true,std::memory_order_relaxed);
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(!button_down&&audio_pilot.Edge(audio_pilot_scene,false,enabled&&permitted&&!pointer_block,
         point.value_or(Point{}),steam_native_epoch,TrackMs())){
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(button_down&&home_settings_click.held){
      home_settings_click.Cancel();event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(!button_down&&home_settings_click.held&&home_settings_click.Up(
         !pointer_block&&point?HomeSettingsScope(*point,TrackMs()):full_auto::menu::HomeSettingsClick::Scene{},
         point.value_or(Point{}),TrackMs())){
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(!button_down&&home_blank_fence.Edge(false,false,{},0,0,0,0)){
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(!button_down&&settings_main_category.Edge(settings_main_blank,false,
         enabled&&permitted&&!pointer_block,point.value_or(Point{}),
         static_cast<int>(event.x),static_cast<int>(event.y),steam_native_epoch,TrackMs())){
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(!button_down&&settings_main_blank.Edge(false,false,{},steam_native_epoch,TrackMs())){
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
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

    if(button_down&&audio_pilot.Edge(audio_pilot_scene,true,enabled&&permitted&&!pointer_block,
         point.value_or(Point{}),steam_native_epoch,TrackMs())){
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(button_down&&settings_main_category.Edge(settings_main_blank,true,
         enabled&&permitted&&!pointer_block,point.value_or(Point{}),
         static_cast<int>(event.x),static_cast<int>(event.y),steam_native_epoch,TrackMs())){
      native_mouse_activity.store(true,std::memory_order_relaxed);
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }
    if(button_down&&settings_main_blank.Edge(true,enabled&&permitted&&!pointer_block,
         point.value_or(Point{}),steam_native_epoch,TrackMs())){
      event.button=rex::MouseButton::kNone;event.handled=true;return;
    }

    const auto aux_edge=[&](bool down,bool allow_blank){
      const auto now=TrackMs();
      const auto scope=track_parent_aux_scope;
      // Host thread relies solely on copied native proofs, not guest reads.
      // Each other footer has its own live, exact parent art and native
      // registration. X artwork may pulse or be absent; it does not lend
      // proof to (or revoke independently observed) Accept/Back/Settings.
      const bool owns=track_opener&&scope.generation==track_epoch&&
          scope.receiver==track_opener->receiver&&scope.root==track_opener->root&&
          scope.ui_thread==track_thread&&track_thread;
      const auto hit=point&&owns?track_parent_aux_pick.PickTarget(scope,now,(*point)[0],(*point)[1]):
          std::nullopt;
      const bool eligible=owns&&point&&enabled&&permitted&&!pointer_block&&!event.handled;
      const bool verified_parent=owns&&
          track_parent_aux_pick.Current(CarFooterIntent::accept,scope,now)&&
          track_parent_aux_pick.Current(CarFooterIntent::back,scope,now);
      const bool consumed=track_parent_aux_fence.Edge(track_parent_aux_gesture,down,hit,
          point?static_cast<int>(event.x):0,point?static_cast<int>(event.y):0,
          now,eligible,allow_blank&&verified_parent);
      if(consumed) {
        native_mouse_activity.store(true,std::memory_order_relaxed);
        event.button=rex::MouseButton::kNone;event.handled=true;
      }
      return consumed;
    };

    // Known parent art is independently tied to the live focus/receiver.
    // Check its exact hit before stale generic child/dirty-menu routes can
    // short-circuit the event. Preserve real dirty prompt ownership.
    const auto fresh_dirty_prompt=[&]{
      if(dirty_pointer_owner!=-1)return true;
      const auto now=ResumeMs();
      return std::ranges::all_of(dirty_choice_hit,[&](const auto& v){
        return v&&v->sampled&&now>=v->sampled&&now-v->sampled<=75;
      });
    };
    if((!button_down||!fresh_dirty_prompt())&&aux_edge(button_down,false))return;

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
      if(aux_edge(true,true))return;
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
      if(!pointer_block&&point&&home_settings_click.Down(HomeSettingsScope(*point,TrackMs()),*point,TrackMs())){
        event.button=rex::MouseButton::kNone;event.handled=true;return;
      }
      if(!pointer_block&&point&&enabled&&permitted&&full_auto::IsFullAutoFrontEnd()){
        const auto window=ui->GetNativeWindow();
        RECT bounds{};
        if(window&&window->type==rex::NativeWindow::Type::kWin32&&window->window&&
           GetClientRect(static_cast<HWND>(window->window),&bounds)&&
           home_blank_fence.Edge(true,true,*point,owner,steam_native_epoch,TrackMs(),
              static_cast<float>(bounds.bottom-bounds.top))){
          event.button=rex::MouseButton::kNone;event.handled=true;return;
        }
      }
      if (!enabled || !ready || event.handled || !point ||
          !full_auto::IsFullAutoFrontEnd() || !HasUsableCards(now)) return;
      // Consume empty space while the pointer owns the menu so it cannot
      // activate the keyboard-focused card through the PadA binding.
      press = Pick(*point, now);
      BeginNetworkMousePress(press,enabled&&permitted&&!pointer_block);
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
      if(aux_edge(false,false))return;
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
        
        if(press->slot==kHomeNetworkSlot){
          if(network_mouse_down) (void)QueueNetworkMouseUp(*press,*network_mouse_down,*point,Clock::now(),
              enabled&&permitted&&!pointer_block);
        }else{
          const auto hit=Pick(*point,Clock::now());
          if(hit&&hit->slot==press->slot&&hit->handle==press->handle)QueueHomeRelease(*hit);
        }
      }
      network_mouse_down.reset();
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
    if(edge!=2)CancelHomeNetworkRelease();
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
          if(hit->slot!=kHomeNetworkSlot||full_auto::mouse::StillClick(
               steam_press->point[0],steam_press->point[1],(*p)[0],(*p)[1]))
            QueueHomeRelease(*hit);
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
    const auto mode=ui->GetVideoMode();
    if(!mode.width||!mode.height||uint64_t(mode.width)*9!=uint64_t(mode.height)*16)return {};
    auto read=[](std::string_view key)->std::optional<std::string>{
      const auto item=REX_SETTINGS().Find(key);
      if(!item)return std::nullopt;
      return std::string((*item)->GetText());
    };
    const auto aspect=read("gpu.xenos.present_aspect"),cutoff=read("gpu.xenos.present_allow_overscan_cutoff"),
               bars=read("gpu.xenos.present_letterbox");
    // Do not guess the paint rectangle for custom aspect or overscan.
    if(!aspect||(!aspect->empty()&&*aspect!="16:9")||!cutoff||*cutoff!="false"||
        !bars||(*bars!="true"&&*bars!="false"))return {};
    return NativeClientPoint(event.x,event.y,rect.right-rect.left,rect.bottom-rect.top,*bars=="true");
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
#ifdef _WIN32
  home_blank_fence.Clear();home_settings_click.Cancel();home_settings_draw_focus=0;home_hover.Reset();
#endif
  if(home_footer_epoch!=UINT64_MAX)++home_footer_epoch;
}
std::uint64_t HomeFooterMs(Clock::time_point t) {
  return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
      t.time_since_epoch()).count());
}
#ifdef _WIN32
full_auto::menu::HomeSettingsClick::Scene HomeSettingsScope(Point p,std::uint64_t now) {
  using Click=full_auto::menu::HomeSettingsClick;
  const auto& s=home_blank_fence;
  const auto& a=s.footer[2];const auto& b=s.footer[3];
  if(!enabled||!permitted||!full_auto::IsFullAutoFrontEnd()||!owner||s.owner!=owner||!s.root||
     !s.thread||!s.view||s.view!=steam_native_epoch||!home_settings_draw_focus||
     !Click::Recent(s.focus_at,now,80)||!s.Fresh(a,now)||!s.Fresh(b,now)||
     a.owner!=b.owner||!a.box.Contains(p)||!b.box.Contains(p))return {};
  return {s.owner,s.root,s.thread,a.owner,home_settings_draw_focus,s.view};
}
void ObserveHomeBlankArt(uint32_t leaf,uint32_t camera,uint32_t adjustment,float alpha) {
  if(!(alpha>=.125f&&alpha<=1.f)||!full_auto::IsFullAutoFrontEnd())return;
  const auto id=CarStockId(leaf);
  const std::string_view art=id.data();
  if(art!="imgMenuIcon"&&art!="imgMenuSquareSelected"&&art!="imgMenuSquareUnselected"&&
     art!="imgButtonBG"&&art!="text_ButtonText")return;
  std::lock_guard lock(mouse_mutex);
  const auto now=Clock::now();
  if(!enabled||!permitted||!owner||!steam_native_epoch||home_hud_tick==Clock::time_point{}||
     now<home_hud_tick||now-home_hud_tick>80ms){home_blank_fence.Clear();return;}
  const auto parent=[](uint32_t e){return Word(e,40);};
  const auto named=[](uint32_t e,std::string_view n){
    return e&&std::string_view(CarStockId(e).data())==n;
  };
  auto root=leaf;
  for(unsigned i=0;root&&i<12&&!named(root,"mainmenu");++i)root=parent(root);
  if(!named(root,"mainmenu"))return;
  const auto f=StockReceiverForSeat(true,0,[](uint32_t a)->std::optional<uint32_t>{
    if(!full_auto::GuestAddress(a,4))return {};
    return Word(a);
  },[](uint32_t h)->std::optional<uint32_t>{
    const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;
  });
  if(!f||!WithinCarScene(f->element,root,parent)){home_blank_fence.Clear();return;}
  constexpr std::array<std::string_view,5> stock_names{
    "MenuBarMainRecords","MenuBarMainCareer","MenuBarMainArcade","MenuBarMainNetwork","MenuBarMainMultiplayer"
  };
  const auto at=HomeFooterMs(now);
  // Original seat must stay inside current native Main. The carousel's
  // selected slot is separately witnessed by its own original artwork:
  // the root-owned input focus need not descend into any card button.
  home_blank_fence.SetScope(owner,root,GetCurrentThreadId(),steam_native_epoch,at);
  home_settings_draw_focus=f->element;
  auto projected=[&](uint32_t element)->std::optional<full_auto::menu::HomeNativeBlankFence::Box>{
    const auto q=ProjectCard(element,camera,adjustment);
    if(!q)return {};
    full_auto::menu::HomeNativeBlankFence::Box b{1,1,0,0};
    for(const auto& point:*q){
      if(!(point[0]>=0&&point[0]<=1&&point[1]>=0&&point[1]<=1))return {};
      b.l=std::min(b.l,point[0]);b.t=std::min(b.t,point[1]);
      b.r=std::max(b.r,point[0]);b.b=std::max(b.b,point[1]);
    }
    return b.Valid()?std::optional(b):std::nullopt;
  };
  const auto group=parent(leaf);
  if(art=="imgMenuIcon"||art=="imgMenuSquareSelected"||art=="imgMenuSquareUnselected"){
    if(!group||group==root||!WithinCarScene(group,root,parent))return;
    const auto group_name=CarStockId(group);
    const auto role=std::ranges::find(stock_names,std::string_view(group_name.data()));
    if(role==stock_names.end())return;
    const auto slot=static_cast<unsigned>(role-stock_names.begin());
    // Paint identities only: original named controls reserve their pointer
    // hull; nothing here grants them native click dispatch authority.
    const auto box=projected(leaf);
    if(!box)return;
    auto& icon=home_blank_fence.cards[slot];
    auto& face=home_blank_fence.card_faces[slot];
    if((icon.owner&&icon.owner!=group)||(face.owner&&face.owner!=group)){
      home_blank_fence.Clear();return;
    }
    if(art=="imgMenuIcon")icon={group,at,*box};
    else {
      face={group,at,*box};
      if(art=="imgMenuSquareSelected"&&alpha>=.8f)
        home_blank_fence.ObserveSelection(slot,group,at);
    }

  }else{
    const auto control=group?parent(group):0;
    if(!control||parent(control)!=root)return;
    const bool a=named(group,"A_Button1")&&named(control,"btnAccept");
    const bool rb=named(group,"RB_Button")&&named(control,"btnRB");
    if(!a&&!rb)return;
    if(const auto b=projected(leaf))
      home_blank_fence.footer[(a?0:2)+(art=="imgButtonBG"?0:1)]={control,at,*b};
  }
}
#endif

void ObserveHomePretypedScope(uint32_t leaf,uint32_t camera,uint32_t adjustment,float alpha) {
#ifdef _WIN32
  if(!full_auto::home_pretyped::Enabled())return;
  const auto name=CarStockId(leaf);
  const auto artwork=std::string_view(name.data());
  const bool exact_image=artwork=="imgButtonBG";
  if(!exact_image&&artwork!="text_ButtonText")return;
  std::unique_lock lock(mouse_mutex,std::try_to_lock);
  if(!lock.owns_lock()||!enabled||!permitted||!owner)return;
  std::array<uint32_t,12> ids{};
  auto id=leaf;
  for(unsigned i=0;i<ids.size()&&id;++i){
    if(!full_auto::GuestAddress(id,44)||std::find(ids.begin(),ids.begin()+i,id)!=ids.begin()+i)return;
    ids[i]=id;id=Word(id,40);
  }
  if(!ids[3])return;
  const auto parent=CarStockId(ids[1]),control=CarStockId(ids[2]),root=CarStockId(ids[3]);
  if(std::string_view(root.data())!="mainmenu")return;
  const unsigned role=std::string_view(parent.data())=="A_Button1"&&
      std::string_view(control.data())=="btnAccept"?1u:
      std::string_view(parent.data())=="RB_Button"&&
      std::string_view(control.data())=="btnRB"?8u:0u;
  if(!role)return;
  // 823A855C precedes stock projection constants, not PM4 emission.
  const bool projected=alpha>=.125f&&alpha<=1.f&&bool(ProjectCard(leaf,camera,adjustment));
  full_auto::home_pretyped::Leaf(leaf,role,owner,ids,steam_native_epoch,home_footer_epoch,
      full_auto::GuestTitleId()==0x534507D5u,full_auto::IsFullAutoFrontEndPaintActive(),projected,exact_image);
#endif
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
    full_auto::home_pretyped::InvalidateNative();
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


std::optional<menu::NativePromptScope> SampleTrackParentHintNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch) {
#ifdef _WIN32
  if(!enabled||!title_epoch||!binding_epoch||!ui.IsFocused()||ui.IsExclusiveInputActive())return {};
  const auto native=ui.GetNativeWindow();
  if(!native||native->type!=rex::NativeWindow::Type::kWin32||!native->window)return {};
  const auto hwnd=static_cast<HWND>(native->window);RECT client{};
  if(!GetClientRect(hwnd,&client)||client.right<=client.left||client.bottom<=client.top)return {};
  std::lock_guard lock(mouse_mutex);
  if(!enabled||!permitted||!track_opener||!track_thread||!steam_native_epoch)return {};
  const auto now=TrackMs();
  const auto generation=track_parent.TrackSetupPromptGeneration(now,track_epoch,true);
  if(!generation)return {};
  // Already copied by the title's per-role native draw. Never dereference
  // guest UI on this host query, or infer a role from a sibling's hit box.
  const CarFooterScope owner{track_opener->receiver,track_opener->root,track_thread,*generation};
  const bool same_owner=owner==track_parent_aux_scope;
  const auto observed=[&](CarFooterIntent intent) {
    return same_owner&&track_parent_aux_pick.Current(intent,owner,now).has_value();
  };
  const auto roles=menu::ObservedTrackParentHintMask(same_owner,
      observed(CarFooterIntent::accept),observed(CarFooterIntent::back),
      observed(CarFooterIntent::settings));
  const auto scene=menu::EncodeTrackParentHintScene(*generation,roles);
  if(!scene)return {};
  return menu::NativePromptScope{title_epoch,*scene,reinterpret_cast<std::uintptr_t>(hwnd),
      steam_native_epoch,binding_epoch,steam_native_epoch};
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
  const bool rb_art=fresh(menu.muted_rb_stamp)&&menu.muted_rb_generation==g&&
    menu.muted_rb_view==steam_native_epoch&&menu.muted_rb_element&&menu.muted_rb_control&&
    full_auto::GuestAddress(menu.muted_rb_element,44)&&full_auto::GuestAddress(menu.muted_rb_control,44);
  const auto scene=menu::EncodeArcadeFooterArt(g,accept,rb_art);
  if(!scene)return {};
  // The verified disabled RB is a cosmetic role in this scope, not an action.
  return menu::NativePromptScope{title_epoch,*scene,reinterpret_cast<std::uintptr_t>(hwnd),
      steam_native_epoch,binding_epoch,steam_native_epoch};
#else
  (void)ui;(void)title_epoch;(void)binding_epoch;return {};
#endif
}

// UI thread: copy only projections already observed by the authentic stock draw hook.
bool CopyLockedCarHoverQuad(float (&out)[8]) {
#ifdef _WIN32
  std::lock_guard lock(mouse_mutex);
  if(!enabled||!permitted||!locked_preview_mouse||dirty_pointer_owner!=-1||
     native_face_click.held||native_face_click.queued.kind||setup_footer_scope.receiver||
     loadout_scope.receiver||!IsFullAutoFrontEndPaintActive())return false;
  const auto now=TrackMs();
  if(now<locked_preview_since||now-locked_preview_since<120)return false;
  const auto& active=native_face_click.face[1];
  if(!active.Live(now,steam_native_epoch)||active.epoch!=car_scope.generation||
     active.receiver!=car_scope.receiver||active.thread!=car_scope.ui_thread)return false;
  const auto same=[&](const NativeFace& p){
    return p.kind==2&&p.root==active.root&&p.receiver==active.receiver&&p.thread==active.thread&&
      p.epoch==active.epoch&&p.view==steam_native_epoch&&p.seen&&p.seen<=now&&now-p.seen<=80;
  };
  const NativeFace* hit=nullptr;
  for(const auto& square:native_card_hover.paint){
    // Ignore inset lock geometry; only a live original menu-square draw can own a border.
    if(!same(square)||square.previous==1||square.tile==active.tile||
       !Inside(square.quad,locked_preview_pointer,.003f))continue;
    if(hit)return false;
    hit=&square;
  }
  // Prefer original square art. Under fresh same-owner Python calibration,
  // allow a verified named stock lock to use its original group quad instead.
  if(!hit&&same(python_outer_calibration)&&python_outer_calibration.Same(active)&&
     !Inside(active.quad,locked_preview_pointer,.003f)){
    for(const auto& outer:locked_calibrated_outer){
      if(!same(outer)||outer.tile==active.tile||
         !Inside(outer.quad,locked_preview_pointer,.003f))continue;
      if(hit)return false;  // Projected stock squares overlap: don't guess.
      hit=&outer;
    }
  }
  if(!hit||!std::ranges::any_of(locked_preview_art.paint,[&](const NativeFace& p){
    return p.tile==hit->tile&&same(p);
  }))return false;
  for(unsigned i=0;i<4;++i){out[i*2]=hit->quad[i][0];out[i*2+1]=hit->quad[i][1];}
  return true;
#else
  (void)out;return false;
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
  home_pretyped::InvalidateNative();
  last_exact_in_race_menu_paint.store(0,std::memory_order_relaxed);
  std::lock_guard lock(mouse_mutex);
  owner = 0;
  if (steam_native_epoch!=UINT64_MAX) ++steam_native_epoch;
  home_hud_tick={};
  InvalidateHomeFooter();
  ready = false;
  prompt_pointer_intent.Clear();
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

bool LobbyListShown() {
  const auto at=lobby_list_painted.load();
  return at&&MenuStepMs()-at<200;
}
std::size_t RecentLegendGlyphs(LegendGlyph* out, std::size_t max) {
  const auto now=MenuStepMs();
  std::lock_guard lock(legend_mutex);
  std::size_t count=0;
  for(const auto& seen:legends)if(seen.at&&now-seen.at<=120&&count<max)out[count++]=seen.glyph;
  return count;
}
bool TileRowShowing() { return MenuStepMs()-tiles_painted.load()<=150; }
bool RaceBoostHeld() { return shift_held.load() && InRacePlay(); }
unsigned CarCameraArrows() { return MenuStepMs()-car_select_painted.load()<=150 ? camera_arrows.load() : 0u; }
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

void FullAutoHomePretypedOuterBegin(PPCRegister& scene,PPCRegister& handle) {
  if(!full_auto::home_pretyped::Enabled()||!scene.u32||!handle.u32||
     full_auto::GuestTitleId()!=0x534507D5u||
     !full_auto::GuestAddress(scene.u32,8)||Word(scene.u32,4)!=handle.u32)return;
  full_auto::home_pretyped::OuterBegin(scene.u32,handle.u32);
}
void FullAutoHomePretypedResolve(unsigned caller,unsigned handle,unsigned resolved) {
  if(!full_auto::home_pretyped::Enabled()||!handle||!resolved||
     full_auto::GuestTitleId()!=0x534507D5u||!full_auto::GuestAddress(resolved,44))return;
  if(caller==0x820F8CE0u){full_auto::home_pretyped::OuterResolved(handle,resolved);return;}
  if(caller!=0x820F8E30u)return;
  std::unique_lock lock(mouse_mutex,std::try_to_lock);
  if(!lock.owns_lock()||!owner||!steam_native_epoch)return;
  full_auto::home_pretyped::Resolve(handle,resolved,owner,steam_native_epoch);
}
void FullAutoHomePretypedCtor(PPCRegister& scene,PPCRegister& original_container) {
  if(!full_auto::home_pretyped::Enabled()||!scene.u32||!original_container.u32||
     full_auto::GuestTitleId()!=0x534507D5u)return;
  std::unique_lock lock(mouse_mutex,std::try_to_lock);
  if(!lock.owns_lock()||owner!=scene.u32||!steam_native_epoch||
     !full_auto::GuestAddress(scene.u32,8))return;
  full_auto::home_pretyped::Ctor(scene.u32,original_container.u32,Word(scene.u32,4),steam_native_epoch);
}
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
void ObserveArcadeProjection(uint32_t drawn, uint32_t camera, uint32_t adjust,float original_draw_alpha) {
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
  // Captured native ancestry: imgButtonBG/RB_Button/btnRB/arcadeevents.
  // Record that existing stock art only. Do not publish an input owner or
  // modify the draw's color, parameters, visibility, or stock disabled state.
  if(count>=4&&elements.root&&parents[3]==elements.root&&
     current.root_handle==binding.root_handle&&current.back_handle==binding.back_handle&&
     original_draw_alpha>=.125f&&original_draw_alpha<=1.f&&
     Float(drawn,12)==234.f&&Float(drawn,16)==50.f&&
     std::string_view(CarStockId(drawn).data())=="imgButtonBG"&&
     std::string_view(CarStockId(parents[1]).data())=="RB_Button"&&
     std::string_view(CarStockId(parents[2]).data())=="btnRB"&&
     std::string_view(CarStockId(parents[3]).data())=="arcadeevents"){
    if(const auto shape=ProjectCard(drawn,camera,adjust)){
      const auto& xy=*shape;
      const bool rectangular=std::abs(xy[0][1]-xy[1][1])<.0005f&&std::abs(xy[2][1]-xy[3][1])<.0005f&&
          std::abs(xy[0][0]-xy[3][0])<.0005f&&std::abs(xy[1][0]-xy[2][0])<.0005f;
      std::lock_guard state(mouse_mutex);
      const auto& bound=arcade_menu.owner;
      if(rectangular&&enabled&&permitted&&steam_native_epoch&&arcade_menu.thread==GetCurrentThreadId()&&
         bound.scene==binding.receiver&&bound.root==binding.root_handle&&
         bound.resolved_root==elements.root&&bound.resolved_sender==elements.back&&bound.generation){
        arcade_menu.muted_rb_stamp=now;
        arcade_menu.muted_rb_generation=bound.generation;
        arcade_menu.muted_rb_view=steam_native_epoch;
        arcade_menu.muted_rb_element=drawn;
        arcade_menu.muted_rb_control=parents[2];
      }
    }
  }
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
            arcade_menu.hover_table=table;
            arcade_menu.hover_table_bytes=bytes;
            arcade_menu.hover_title=reinterpret_cast<uintptr_t>(rex::kernel::GetProcessRuntime());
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
            arcade_menu.hover_active_sender=arcade_menu.hover_active_element=0;
            arcade_menu.hover_active_card=UINT8_MAX;
            if(eligible){
              arcade_menu.hover_active_sender=current_card->sender;
              arcade_menu.hover_active_element=current_card->element;
              arcade_menu.hover_active_card=static_cast<uint8_t>(current_card->card);
            }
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
            if(arcade_menu.extras){
              const auto ms=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count());
              (void)arcade_menu.extras->Observe({{full_auto::arcade::Card::PointToPoint,binding.receiver,
                binding.cards_root_handle,binding.point_handle,elements.point,arcade_menu.owner.generation},
                ToArcadeCard(*owner),ToArcadeCard(*quad),ms},ms);
            }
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

#ifdef _WIN32
namespace {
void ObserveSettingsMainBlankFence(uint32_t leaf,uint32_t camera,uint32_t adjustment,float opacity) {
  if(!(opacity>=.125f&&opacity<=1.f))return;
  constexpr std::array<std::string_view,7> names{
    "btnAudio","btnController","btnCamera","btnSystem","btnExtras","btnA","btnB"
  };
  const auto id=[](uint32_t e){return CarStockId(e);};
  const auto named=[&](uint32_t e,std::string_view want){
    return e&&std::string_view(id(e).data())==want;
  };
  const auto raw=[](uint32_t e)->std::optional<uint32_t>{
    if(!full_auto::GuestAddress(e,4))return {};
    return Word(e);
  };
  const auto resolve=[](uint32_t h)->std::optional<uint32_t>{
    const auto e=ResolveElement(h);
    return e?std::optional(e):std::nullopt;
  };
  const auto f=StockReceiverForSeat(true,0,raw,resolve);
  const auto f_root=f?Word(f->element,40):0;
  const auto f_name=f?id(f->element):std::array<char,32>{};
  const bool category=f&&named(f_root,"main_settings")&&
      std::find(names.begin(),names.begin()+5,std::string_view(f_name.data()))!=names.begin()+5;
  std::lock_guard lock(mouse_mutex);
  if(audio_pilot_scene.owner){
    auto& au=audio_pilot_scene;
    const auto ar=ResolveElement(au.root);
    const bool context=f&&f_root==ar&&named(ar,"settings_audio")&&au.thread==GetCurrentThreadId()&&
        au.epoch&&enabled&&permitted&&steam_native_epoch&&Word(au.owner,4)==au.root;
    bool verified=context;
    for(unsigned i=0;verified&&i<4;++i)
      verified=audio_pilot_widgets[i]&&Word(au.owner,20+4*i)==audio_pilot_widgets[i]&&
          ResolveElement(audio_pilot_widgets[i])==au.rows[i]&&Word(au.rows[i],40)==ar&&
          named(au.rows[i],kAudioPilotNames[i])&&!(Word(au.rows[i],236)&4u);
    if(!verified||std::ranges::find(au.rows,f->element)==au.rows.end()){
      au.focus=0;
      if(f||!enabled||!permitted||!ar||au.view!=steam_native_epoch||
         au.thread!=GetCurrentThreadId()||Word(au.owner,4)!=au.root)audio_pilot.Reset();
    }else{
      if(au.view!=steam_native_epoch){au.view=steam_native_epoch;au.rails={};au.footer={};au.selected_art={};}
      au.focus=f->element;au.focused_at=TrackMs();
      const auto save=[&](AudioPilot::Paint& out){
        if(const auto q=ProjectCard(leaf,camera,adjustment)){
          constexpr float e=.0005f;
          if(std::abs((*q)[0][1]-(*q)[1][1])>e||std::abs((*q)[2][1]-(*q)[3][1])>e||
             std::abs((*q)[0][0]-(*q)[3][0])>e||std::abs((*q)[1][0]-(*q)[2][0])>e)return;
          const AudioPilot::Box b{std::min((*q)[0][0],(*q)[2][0]),std::min((*q)[0][1],(*q)[2][1]),
            std::max((*q)[0][0],(*q)[2][0]),std::max((*q)[0][1],(*q)[2][1])};
          if(b.Valid())out={b,TrackMs()};
        }
      };
      auto g=Word(leaf,40);
      const bool thumb=named(leaf,"graphic_bar");
      if(thumb){
        const auto body=g?Word(g,40):0;
        g=named(g,"Bar")&&named(body,"SliderBody")?Word(body,40):0;
      }
      const auto control=g?Word(g,40):0;
      if(control&&Word(control,40)==ar){
        for(unsigned i=0;i<4;++i)if(au.rows[i]==control&&named(g,"MultistateHorizontalButtonSlide")){
          if(thumb)save(au.rails[i].thumb);
          else if(named(leaf,"graphic_bg"))save(au.rails[i].channel);
          else if(named(leaf,"graphic_box"))save(au.rails[i].line);
          else if(au.focus==control&&opacity>=.95f&&named(leaf,"imgBG")&&
                  ProjectCard(leaf,camera,adjustment))au.selected_art[i]=TrackMs();
        }
        constexpr std::array<std::string_view,3> f_owner{"btnA","btnB","btnX"};
        constexpr std::array<std::string_view,3> f_group{"A_Button1","B_Button1","X_Button1"};
        for(unsigned i=0;i<3;++i)if(named(control,f_owner[i])&&named(g,f_group[i])){
          if(named(leaf,"imgButtonBG"))save(au.footer[2*i]);
          if(named(leaf,"text_ButtonText"))save(au.footer[2*i+1]);
        }
      }
    }
  }
  if(!enabled||!permitted||!steam_native_epoch||(f&&!category)){
    settings_main_blank.ClearScene();settings_main_category.Cancel();return;
  }
  if(!f)return; // A native focus animation may temporarily provide no seat.

  const auto now=TrackMs();
  settings_main_blank.ObserveFocus(f_root,GetCurrentThreadId(),steam_native_epoch,f->element,now);
  const auto group=Word(leaf,40);
  // Case-sensitive: TEXTBG is the title pane, textBG7 is a different
  // nested element. Only textBG is the original Main row backing panel.
  if(group==f_root&&named(leaf,"textBG")){
    const auto q=ProjectCard(leaf,camera,adjustment);
    if(!q)return;
    constexpr float eps=.0005f;
    if(std::abs((*q)[0][1]-(*q)[1][1])>eps||std::abs((*q)[2][1]-(*q)[3][1])>eps||
       std::abs((*q)[0][0]-(*q)[3][0])>eps||std::abs((*q)[1][0]-(*q)[2][0])>eps)return;
    settings_main_blank.ObservePanel(leaf,now,
        {std::min((*q)[0][0],(*q)[2][0]),std::min((*q)[0][1],(*q)[2][1]),
         std::max((*q)[0][0],(*q)[2][0]),std::max((*q)[0][1],(*q)[2][1])});
    return;
  }
  const auto owner=group?Word(group,40):0;
  if(!owner||Word(owner,40)!=f_root)return;
  const auto owner_id=id(owner);
  const auto found=std::find(names.begin(),names.end(),std::string_view(owner_id.data()));
  if(found==names.end())return;
  const auto role=static_cast<unsigned>(found-names.begin());
  const bool row=role<5;
  if(!named(group,row?"MultistateHorizontalButtonSetti":(role==5?"A_Button1":"B_Button1")))return;
  const bool background=named(leaf,row?"imgBG":"imgButtonBG");
  if(!background&&!named(leaf,row?"txtDescription":"text_ButtonText"))return;
  const auto q=ProjectCard(leaf,camera,adjustment);
  if(!q)return;
  // Projected geometry, not a design-resolution table. Require the same
  // axis-aligned shape observed in both original background and label draws.
  constexpr float eps=.0005f;
  if(std::abs((*q)[0][1]-(*q)[1][1])>eps||std::abs((*q)[2][1]-(*q)[3][1])>eps||
     std::abs((*q)[0][0]-(*q)[3][0])>eps||std::abs((*q)[1][0]-(*q)[2][0])>eps)return;
  settings_main_blank.ObservePaint(role,background?0:1,owner,group,leaf,now,
      {std::min((*q)[0][0],(*q)[2][0]),std::min((*q)[0][1],(*q)[2][1]),
       std::max((*q)[0][0],(*q)[2][0]),std::max((*q)[0][1],(*q)[2][1])});
}
}
#endif

#ifdef _WIN32
void ObserveSelectedNativeFace(uint32_t leaf,uint32_t camera,uint32_t adjustment,float opacity){
  if(!(opacity>=.50f&&opacity<=1.f))return;
  const auto label=CarStockId(leaf);
  const std::string_view art_name(label.data());
  const bool selected=art_name=="imgMenuSquareSelected";
  const bool locked=art_name=="imgLocked";
  if(!selected&&!locked&&art_name!="imgMenuSquareUnselected")return;
  std::lock_guard lock(mouse_mutex);
  if(!enabled||!permitted||!steam_native_epoch||dirty_pointer_owner!=-1)return;
  const auto parent=[](uint32_t e){return Word(e,40);};
  const auto group=parent(leaf);
  const auto tile=group?parent(group):0;
  if(!tile||!group)return;
  const auto name=CarStockId(tile), family=CarStockId(group);
  const std::string_view tile_name(name.data()), template_name(family.data());
  const auto thread=GetCurrentThreadId();
  const auto now=TrackMs();
  for(unsigned j=0;j<2;++j){
    const bool track=j==0;
    if(track?(!track_opener||track_thread!=thread||template_name!="TrackSelectButton1"||
          !tile_name.starts_with("btnTrack")||tile_name.size()<=8||
          !std::ranges::all_of(tile_name.substr(8),[](char c){return c>='0'&&c<='9';})):
        (!car_scope.receiver||car_scope.ui_thread!=thread||
          !template_name.starts_with("MenuBarCarIcon")||!tile_name.starts_with("btn")))continue;
    const auto receiver=track?track_opener->receiver:car_scope.receiver;
    const auto root_handle=track?track_opener->root:car_scope.root;
    const auto root=ResolveElement(root_handle);
    if(!root||!WithinCarScene(tile,root,parent))continue;
    if(!track&&std::string_view(CarStockId(root).data())!="carselect")continue;
    if(track){
      const auto* mode=full_auto::GuestAddress(kTrackSetupOpenModeByte,1);
      if(!mode||*mode==1||Word(receiver,4)!=root_handle||Word(receiver,16)!=track_opener->sender)continue;
    }
    const auto focus=StockReceiverForSeat(true,0,[](uint32_t a)->std::optional<uint32_t>{
      return full_auto::GuestAddress(a,4)?std::optional(Word(a)):std::nullopt;
    },[](uint32_t handle)->std::optional<uint32_t>{
      const auto e=ResolveElement(handle);return e?std::optional(e):std::nullopt;
    });
    if(!focus||!WithinCarScene(focus->element,root,parent))continue;
    const auto q=ProjectCard(leaf,camera,adjustment);
    if(!q)continue;
    const auto epoch=track?track_epoch:car_scope.generation;
    auto fresh=NativeFace{j+1,receiver,root,tile,leaf,thread,epoch,steam_native_epoch,now,0,*q};
    auto paint=fresh;paint.previous=locked?1:0;native_card_hover.Observe(paint);
    if(!track&&locked)locked_preview_art.Observe(paint);
    if(!track&&opacity>=.75f){
      const bool python=selected&&tile_name=="btnPython"&&template_name=="MenuBarCarIconPython";
      const int lock_slot=!locked?-1:
        tile_name=="btnKodiak"&&template_name=="MenuBarCarIconKodiak"?0:
        tile_name=="btnArdent"&&template_name=="MenuBarCarIconArdent"?1:
        tile_name=="btnOpulent"&&template_name=="MenuBarCarIconOpulent"?2:-1;
      if(python||lock_slot>=0){
        auto& witness=python?python_outer_calibration:locked_calibrated_outer[lock_slot];
        witness={};
        const auto g=ProjectCard(group,camera,adjustment), t=ProjectCard(tile,camera,adjustment);
        const auto close=[](const Quad& a,const Quad& b){
          for(unsigned i=0;i<4;++i)
            if(!(std::hypot(a[i][0]-b[i][0],a[i][1]-b[i][1])<=.003f))return false;
          return true;
        };
        if(g&&t&&close(*g,*t)&&
           (python?close(*g,*q):std::ranges::all_of(*q,[&](Point point){
             return Inside(*g,point,.003f);
           }))){
          witness=fresh;
          if(!python)witness.quad=*g;
        }
      }
    }
    if(!selected||opacity<.75f)continue;
    auto& old=native_face_click.face[j];
    if(old.Same(fresh)&&now>=old.seen&&now-old.seen<=80){
      if(now-old.seen<7){old.quad=*q;continue;}
      fresh.previous=old.seen;
    }
    old=fresh;
  }
}
#endif
void ObserveLegendGlyph(uint32_t drawn,uint32_t camera,uint32_t adjustment,float opacity) {
  const float w=Float(drawn,12),h=Float(drawn,16);
  const bool cap=w==234.f&&h==50.f,arrow=w==40.f&&h==74.f,tile=w==117.f&&h==117.f;
  if(!cap&&!arrow&&!tile)return;
  const auto own=CarStockId(drawn);
  const std::string_view what(own.data());
  const auto owner=Word(drawn,40);
  if(!owner)return;
  const auto id=CarStockId(owner);
  const std::string_view name(id.data());
  const auto button=Word(owner,40),box=button?Word(button,40):0;
  const auto boxed=[&](std::string_view wanted){
    // imgArrowUp < Menu < screen: the screen is the list's direct parent.
    const auto screen=arrow&&name=="Menu"?button:box;
    return screen&&std::string_view(CarStockId(screen).data())==wanted;
  };
  unsigned short code=0;
  if(tile){
    if(what=="imgMenuSquareSelected")tiles_painted.store(MenuStepMs());
    // Clicking the highlighted weapon tile (including "no weapons") selects it.
    if(what=="imgMenuSquareSelected"&&name=="WeaponSelectPresetButton")code=0x5800;
  } else if(arrow){
    // The game's own arrows: beside a list (pause menu, car paint, weapons) and beside a row of tiles.
    const bool stacked=name=="grpArrows"||name.starts_with("grpVertical_Arrows");
    // The arrows pulse, so one counts as shown if it was bright in the last moments. An arrow of a
    // list that is not in use stays dark.
    static std::unordered_map<uint32_t,std::int64_t> bright;  // render thread only
    if(opacity>=.5f){if(bright.size()>64)bright.clear();bright[drawn]=MenuStepMs();}
    else if(const auto at=bright.find(drawn);at==bright.end()||MenuStepMs()-at->second>1500)return;
    if(stacked&&what=="imgArrowUp")code=0x5810;
    else if(stacked&&what=="imgArrowUp1")code=0x5811;
    else if(name=="Menu"&&what=="imgArrowUp"&&boxed("weaponselect_profile"))code=0x5810;
    else if(name=="Menu"&&what=="imgArrowDown"&&boxed("weaponselect_profile"))code=0x5811;
    else if(name.starts_with("grpHorizontal_Arrows")&&what=="imgArrowLeft")code=0x5812;
    else if(name.starts_with("grpHorizontal_Arrows")&&what=="imgArrowRight")code=0x5813;
  } else if(what=="imgButtonBG"){
    // The footer's A. The renderer's picture swap misses some states of it (a joining player's
    // Ready), so it gets a drawn key cap like the others. Its own code: 0x5800 is a menu tile.
    if(name=="A_Button1")code=0x5808;
    else if(name=="LT_Button")code=0x5806;
    else if(name=="RT_Button")code=0x5807;
    else if(name=="Y_Button1")code=0x5803;
    else if(name=="B_Button1"&&boxed("grpDlgBox"))code=0x5801;
    else if(name=="B_Button"&&boxed("pause_settings"))code=0x5801;
  }
  if(!code)return;
  if(code==0x5810||code==0x5811)updown_painted.store(MenuStepMs());
  const auto q=ProjectCard(drawn,camera,adjustment);
  if(!q)return;
  const float ax=(*q)[0][0],ay=(*q)[0][1],bx=(*q)[2][0],by=(*q)[2][1];
  // The arrows are small and bounce, so their hit areas are a good deal larger than the pictures.
  const float padx=code>=0x5810&&code<=0x5813?.014f:0.f,pady=padx>0.f?.016f:0.f;
  const full_auto::LegendGlyph glyph{code,std::min(ax,bx)-padx,std::min(ay,by)-pady,std::max(ax,bx)+padx,std::max(ay,by)+pady};
  const auto now=MenuStepMs();
  std::lock_guard lock(legend_mutex);
  SeenLegend* slot=&legends[0];
  for(auto& seen:legends){
    if(seen.glyph.code==code){slot=&seen;break;}
    if(seen.at<slot->at)slot=&seen;
  }
  *slot={glyph,now};
}
void ObserveCarSelect(uint32_t drawn) {
  uint32_t node=drawn;
  for(int i=0;i<8&&node;++i,node=Word(node,40)){
    const auto id=CarStockId(node);
    const std::string_view name(id.data());
    if(name=="Button_lobby_white_720"||name=="btnPlayer"){lobby_list_painted.store(MenuStepMs());return;}
    if(name=="carselect"){car_select_painted.store(MenuStepMs());return;}
    if(name=="trackselect"){track_menu_painted.store(MenuStepMs());return;}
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
  ObserveArcadeProjection(drawn,camera,adjustment,opacity_leaf==drawn?stock_opacity:-1.f);
  ObserveHomePretypedScope(drawn,camera,adjustment,opacity_leaf==drawn?stock_opacity:-1.f);
  if(opacity_leaf==drawn)ObserveHomeFooterDraw(drawn,camera,adjustment,stock_opacity);
#ifdef _WIN32
  if(opacity_leaf==drawn){
    ObserveLegendGlyph(drawn,camera,adjustment,stock_opacity);
    ObserveCarSelect(drawn);
    ObserveHomeBlankArt(drawn,camera,adjustment,stock_opacity);
    ObserveSelectedNativeFace(drawn,camera,adjustment,stock_opacity);
    ObserveSettingsMainBlankFence(drawn,camera,adjustment,stock_opacity);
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
      if(const auto p=CurrentTrackParentAuxScope();p.receiver&&track_alpha>=.125f&&track_alpha<=1.f&&
           std::string_view(CarStockId(drawn).data())=="imgButtonBG"){
        for(const auto& slot:kTrackParentAuxSlots) {
          const auto sender=TrackParentAuxSender(p,slot,drawn);
          if(!sender)continue;
          const auto q=ProjectCard(drawn,camera,adjustment);
          const auto frame=ProjectCard(sender,camera,adjustment);
          if(q&&frame&&std::ranges::all_of(*q,[&](const auto& pt){return Inside(*frame,pt,-.001f);})&&
             std::abs((*q)[0][1]-(*q)[1][1])<.0005f&&std::abs((*q)[2][1]-(*q)[3][1])<.0005f&&
             std::abs((*q)[0][0]-(*q)[3][0])<.0005f&&std::abs((*q)[1][0]-(*q)[2][0])<.0005f) {
            track_parent_aux_scope=p;
            track_parent_aux_pick.PublishScope(p);
            track_parent_aux_pick.Observe(slot.intent,{p,sender,drawn,TrackMs(),
              {(*q)[0][0],(*q)[0][1],(*q)[2][0],(*q)[2][1]},true,true,false});
          }
        }
      }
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
  // Network actual action type 1 must originate from the independently
  // observed stock named Network group, not a reused or misordered button.
  if(static_cast<unsigned>(it-cards.begin())==kHomeNetworkSlot&&
     std::string_view(CarStockId(Word(drawn,40)).data())!="MenuBarMainNetwork")return;
  const auto quad = ProjectCard(drawn, camera, adjustment);
  const auto parent_quad = ProjectCard(parent, camera, adjustment);
  if (!quad || !parent_quad) {network_mouse_down.reset();CancelHomeNetworkRelease();return;}
  if(network_release||network_mouse_down){
    auto observed=cards;
    auto& current=observed[static_cast<size_t>(it-cards.begin())];
    current.quad=*quad;current.parent_quad=*parent_quad;
    if(network_mouse_down&&!BoundedNetworkMotion(*network_mouse_down,owner,steam_native_epoch,observed))
      network_mouse_down.reset();
    if(network_release&&!(network_release_mouse?BoundedNetworkMotion(*network_release,owner,steam_native_epoch,observed):SameHomeNetworkRelease(*network_release,owner,steam_native_epoch,observed)))
      CancelHomeNetworkRelease();
  }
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
  // A clicked mode card is pressed the same way as with Enter or A, so it
  // flashes and slides away like every other menu. Calling its handler directly
  // (below, still used for other controls) skips that animation.
  if (work->sender!=current.sender && ArcadeCardPlace(work->resolved_sender)<5) {
    std::lock_guard lock(mouse_mutex);
    arcade_accept={Clock::now(),{},work->resolved_sender};
    arcade_hover.Cancel();
    return;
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
  // Read-only snapshot probe, deferred after the mouse mutex on every return.
  struct SeasonalHomeAfterTick {
    std::uint32_t scene{};
    ~SeasonalHomeAfterTick(){full_auto::stock_record::ObserveNativeStockHome(scene);}
  } seasonal_home;
  const uint32_t scene = context.r31.u32;
  // Original sub_820F91E8 receiver, selectable gate after 0x820F9208,
  // and live typed vector are independent of pointer focus/listener.
  // Reject a contradictory retained constructor owner; if pointer reset
  // cleared it, original receiver + current native vector prove this scene.
  const auto seasonal_stock_home=[&]{
    return !context.r3.u32&&scene&&full_auto::IsFullAutoFrontEnd()&&(!owner||owner==scene);
  };
  if (!enabled.load(std::memory_order_relaxed)) {
    std::lock_guard lock(mouse_mutex);
    if(seasonal_stock_home()&&CurrentHomeFields(scene))seasonal_home.scene=scene;
    return; // original disabled pointer/HUD behavior
  }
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
    const bool stock_home_success=enabled&&permitted&&!context.r3.u32&&scene&&scene==owner&&
       std::ranges::all_of(cards,[](const Card& card){return card.field!=0;});
    full_auto::home_pretyped::Tick(stock_home_success,scene,steam_native_epoch);
    home_hud_tick=home?Clock::now():Clock::time_point{};
    const bool restore_home=seasonal_stock_home();
    const auto home_fields=restore_home?CurrentHomeFields(scene):decltype(CurrentHomeFields(scene)){};
    seasonal_home.scene=restore_home&&home_fields?scene:0;
    if (!enabled || !permitted || context.r3.u32 || !scene || scene != owner || !full_auto::IsFullAutoFrontEnd()) {
      ready = false;
      for (auto& card : cards) card.stable = 0;
      CancelPointer();
      return;
    }
    // CaptureField supplies the original owner/construction witnesses, not
    // durable addresses. Rebind every current stock record before geometry.
    const auto fields=restore_home?home_fields:CurrentHomeFields(scene);
    if(!fields||!std::ranges::all_of(cards,[](const Card& card){return card.field!=0;})){
      ready=false;for(auto& card:cards)card.stable=0;CancelPointer();return;
    }
    ready=true;
    for(unsigned i=0;i<cards.size();++i){
      auto& card=cards[i];const auto field=(*fields)[i];
      const auto current=Word(field);const auto element=ResolveElement(current);
      if(card.field!=field||card.handle!=current||card.element!=element){
        network_mouse_down.reset();card={};card.field=field;card.handle=current;card.element=element;
      }
    }
    // Ambiguous or unresolved stock button identities cannot be clickable.
    for(unsigned i=0;i<cards.size();++i){
      if(!cards[i].handle||!cards[i].element){cards[i].stable=0;continue;}
      for(unsigned j=0;j<i;++j)if(cards[i].handle==cards[j].handle||cards[i].element==cards[j].element){
        ready=false;for(auto& card:cards)card.stable=0;CancelPointer();return;
      }
    }
    const auto now=Clock::now();
    if(pending&&pending->slot==kHomeNetworkSlot){
      // The old exchange consumed a valid release before checking geometry.
      // Retain it only within the SAME verified release-time 100 ms lease while
      // every original card identity and quad remains unchanged. Re-evaluate
      // the full five-card freshness/overlap fence on a later native tick.
      if(!network_release||now<pending->stamp||now-pending->stamp>100ms||
         !(network_release_mouse?BoundedNetworkMotion(*network_release,owner,steam_native_epoch,cards):SameHomeNetworkRelease(*network_release,owner,steam_native_epoch,cards))){
        CancelHomeNetworkRelease();return;
      }
      if(!HasUsableCards(now))return; // No native action on any stale card.
    }
    const auto clicked = std::exchange(pending, {});
    network_release.reset();network_release_mouse=false;
    if (!clicked || now-clicked->stamp > 100ms) return;
    const auto current = Pick(clicked->point, now);
    if (!current || current->slot != clicked->slot || current->handle != clicked->handle) return;
    handle = current->handle;
    slot = current->slot;
    ready = false;
  }
  auto* runtime = rex::kernel::GetProcessRuntime();
  if (!runtime || !runtime->IsRunning() || !handle || scene > UINT32_MAX - 20) return;
  auto* base = runtime->GetMembase().GetBase();
  const auto before_fields=CurrentHomeFields(scene);
  if(!before_fields||slot>=before_fields->size()||Word((*before_fields)[slot])!=handle)return;
  auto check = context;
  check.r3.u64 = scene + 20;
  check.r4.u64 = handle;
  sub_820EB1A8(check, base);
  // Stock lookup returns physical record ordinal; stock dispatcher then
  // independently reads action type at record+8 (821309F8). Revalidate both
  // current expected record and exact unchanged captured handle before call.
  const auto fields=CurrentHomeFields(scene);
  if(!fields||*fields!=*before_fields||slot>=fields->size()||
     check.r3.u32!=HomeNativeOrdinal(*fields,slot)||
     Word((*fields)[slot])!=handle||Word((*fields)[slot],8)!=slot)return;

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

void FullAutoAudioRailOriginalBind(unsigned site,unsigned owner,unsigned root,unsigned out,unsigned result){
  unsigned slot=0;
  switch(site){
    case 0x820FB378u:slot=28;break;case 0x820FB3B0u:slot=32;break;
    case 0x820FB3E4u:slot=20;break;case 0x820FB418u:slot=24;break;
    default:return;
  }
  if(result||!owner||owner>UINT32_MAX-32||out!=owner+slot||Word(owner,4)!=root)return;
  const auto root_art=ResolveElement(root),widget=Word(out), row=ResolveElement(widget);
  const auto index=(slot-20)/4;
  if(!root_art||!row||Word(row,40)!=root_art||
     std::string_view(CarStockId(root_art).data())!="settings_audio"||
     std::string_view(CarStockId(row).data())!=kAudioPilotNames[index])return;
  const auto thread=GetCurrentThreadId();
  std::lock_guard lock(mouse_mutex);
  if(audio_pilot_scene.owner!=owner||audio_pilot_scene.root!=root||audio_pilot_scene.thread!=thread||
     (slot==28&&audio_pilot_widgets[index])){
    if(audio_pilot_epoch==UINT64_MAX)return;
    audio_pilot_scene={}; audio_pilot_widgets={}; audio_pilot.Reset();
    audio_pilot_scene.owner=owner;audio_pilot_scene.root=root;
    audio_pilot_scene.thread=thread;audio_pilot_scene.epoch=++audio_pilot_epoch;
  }
  audio_pilot_widgets[index]=widget;audio_pilot_scene.rows[index]=row;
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
  if(!empty&&Word(c.r1.u32,88)==0x8212DC90u)CancelHomeNetworkRelease();
  if(empty&&raw&&enabled&&permitted&&menu_key.load()&&Word(c.r1.u32,88)==0x8212DC90u){
    const auto code=menu_key.exchange(0);
    if(code&&MenuStepMs()<menu_key_until.load()){
      rex::xam::X_INPUT_KEYSTROKE key{};
      key.virtual_key=static_cast<std::uint16_t>(code);
      key.flags=1u;
      std::memcpy(raw,&key,sizeof(key));c.r3.u64=0;return;
    }
  }
  // R123 independently observed ordinary mapped Right Shoulder, exact
  // native poll and its sole stock return site with scoped Home paint.
  if(home_settings_click.queued&&home_settings_click.queued->scene.thread==thread&&
     Word(c.r1.u32,88)==0x8212DC90u){
    auto s=HomeSettingsScope(home_settings_click.queued->p,TrackMs());
    const auto f=StockReceiverForSeat(true,0,[](uint32_t a)->std::optional<uint32_t>{
      if(!full_auto::GuestAddress(a,4))return {};
      return Word(a);
    },[](uint32_t h)->std::optional<uint32_t>{
      const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;
    });
    if(!s||!f||f->element!=s.focus||Word(s.control,40)!=s.root||
       std::string_view(CarStockId(s.root).data())!="mainmenu"||
       std::string_view(CarStockId(s.control).data())!="btnRB"||
       !WithinCarScene(f->element,s.root,[](uint32_t e){return Word(e,40);}))s={};
    if(home_settings_click.Drain(s,TrackMs(),true,raw!=nullptr,empty)){
      rex::xam::X_INPUT_KEYSTROKE key{};key.virtual_key=0x5804u;key.flags=1u;
      std::memcpy(raw,&key,sizeof(key));c.r3.u64=0;return;
    }
  }
  if(home_hover.pending&&Word(c.r1.u32,88)==0x8212DC90u){
    using Fence=full_auto::menu::HomeNativeBlankFence;
    const auto now=TrackMs();
    const auto& art=home_blank_fence;
    if(!empty||!raw||!enabled||!permitted||now>home_hover.expires||
       !art.owner||art.owner!=owner||!art.root||art.root!=home_hover.root||
       art.view!=home_hover.view||art.view!=steam_native_epoch||art.thread!=thread||
       !art.focus_at||now<art.focus_at||now-art.focus_at>80||
       std::string_view(CarStockId(art.root).data())!="mainmenu"){
      home_hover.Reset();
    }else{
      const auto f=StockReceiverForSeat(true,0,[](uint32_t a)->std::optional<uint32_t>{
        if(!full_auto::GuestAddress(a,4))return {};
        return Word(a);
      },[](uint32_t h)->std::optional<uint32_t>{
        const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;
      });
      if(!f||f->element!=home_settings_draw_focus||
         !WithinCarScene(f->element,art.root,[](uint32_t e){return Word(e,40);})){
        home_hover.Reset();
      }else{
        int selected=-1,target=-1;
        bool ambiguous=false;
        for(unsigned i=0;i<art.card_faces.size();++i){
          const auto& face=art.card_faces[i];
          const auto& icon=art.cards[i];
          if(!Fence::Fresh(face,now)||!Fence::Fresh(icon,now)||face.owner!=icon.owner)continue;
          const auto& selection=art.selections[i];
          if(selection.owner==face.owner&&selection.at<=now&&now-selection.at<=75){
            if(selected>=0)ambiguous=true;
            selected=static_cast<int>(i);
          }
          if(home_hover.goal?face.owner==home_hover.goal:
             face.box.Contains(home_hover.point)||icon.box.Contains(home_hover.point)){
            if(target>=0)ambiguous=true;
            target=static_cast<int>(i);
          }
        }
        if(!ambiguous&&selected>=0&&target>=0&&selected!=target){
          const auto& from=art.card_faces[selected];
          const auto& to=art.card_faces[target];
          const float dx=(to.box.r+to.box.l)-(from.box.r+from.box.l);
          if(home_hover.dwell_target!=to.owner){
            home_hover.dwell_target=to.owner;home_hover.dwell_since=now;
          }
          if(now-home_hover.dwell_since>=full_auto::arcade::kMenuDwellMs&&now>=home_hover.wait_until&&
             (!last_home_hover_step||now-last_home_hover_step>=full_auto::arcade::kMenuStepMs)&&
             home_hover.previous_selection!=from.owner&&std::abs(dx)>.01f){
            // A hover only moves native focus. It must never accept or open a tile.
            home_hover.previous_selection=from.owner;
            last_home_hover_step=now;
            home_hover.wait_until=now+full_auto::arcade::kMenuStepMs;
            home_hover.goal=to.owner; // The row slides now; keep the card that was pointed at.
            rex::xam::X_INPUT_KEYSTROKE key{};
            key.virtual_key=dx<0?0x5812u:0x5813u;key.flags=1u;
            std::memcpy(raw,&key,sizeof(key));c.r3.u64=0;return;
          }
        }else if(!ambiguous&&selected>=0&&target==selected){
          if(home_hover.goal)home_hover_rest.Arrive(home_hover.point,home_hover.root,home_hover.view);
          home_hover.Reset();
        }
      }
    }
  }
  if(audio_pilot.Busy()&&audio_pilot_scene.thread==thread){
    const auto f=StockReceiverForSeat(true,0,[](uint32_t addr)->std::optional<uint32_t>{
      if(!full_auto::GuestAddress(addr,4))return {};
      return Word(addr);
    },[](uint32_t h)->std::optional<uint32_t>{
      const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;
    });
    const auto& a=audio_pilot_scene;
    const auto ar=ResolveElement(a.root);
    const bool exact_root=enabled&&permitted&&a.owner&&Word(a.owner,4)==a.root&&ar;
    std::uint32_t focus=0;
    if(f){
      if(!exact_root||Word(f->element,40)!=ar)audio_pilot.Reset();
      else for(unsigned i=0;i<a.rows.size();++i){
        if(a.rows[i]==f->element&&Word(a.owner,20+4*i)==audio_pilot_widgets[i]&&
           ResolveElement(audio_pilot_widgets[i])==f->element)focus=f->element;
      }
      if(!focus)audio_pilot.Reset();
    }
    if(const auto pulse=audio_pilot.Poll(a,thread,focus,steam_native_epoch,
         TrackMs(),!empty,raw!=nullptr&&exact_root)){
      using Pulse=AudioPilot::Pulse;
      rex::xam::X_INPUT_KEYSTROKE key{};
      key.virtual_key=*pulse==Pulse::down?0x5811u:*pulse==Pulse::right?0x5813u:0x5812u;key.flags=1;
      std::memcpy(raw,&key,sizeof(key));c.r3.u64=0;return;
    }
  }


  // The existing TU1 title-owned native poll, not a Host mouse callback.
  // A nonempty stock record always wins, including an intervening D-pad key.
  if(!enabled||!permitted)settings_main_category.Cancel();
  else if(settings_main_category.Busy()&&settings_main_blank.thread==thread){
    const auto f=StockReceiverForSeat(true,0,[](uint32_t addr)->std::optional<uint32_t>{
      if(!full_auto::GuestAddress(addr,4))return {};
      return Word(addr);
    },[](uint32_t h)->std::optional<uint32_t>{
      const auto e=ResolveElement(h);
      return e?std::optional(e):std::nullopt;
    });
    const auto root=f?Word(f->element,40):0;
    const auto now=TrackMs();
    if(const auto step=settings_main_category.Poll(settings_main_blank,root,
         f?f->element:0,thread,steam_native_epoch,now,!empty,raw!=nullptr)){
      using Pulse=full_auto::menu::SettingsMainCategoryClick::Pulse;
      rex::xam::X_INPUT_KEYSTROKE key{};
      key.virtual_key=*step==Pulse::up?0x5810:*step==Pulse::down?0x5811:0x5800;
      key.flags=1;
      std::memcpy(raw,&key,sizeof(key));
      c.r3.u64=0;
      return;
    }
  }


  if(arcade_accept.card&&arcade_menu.thread==thread){
    const auto now=Clock::now();
    if(!enabled||!permitted||now-arcade_accept.start>1500ms)arcade_accept={};
    else if(empty&&raw){
      arcade_hover.Cancel();
      const auto f=StockReceiverForSeat(true,0,[](uint32_t a)->std::optional<uint32_t>{
        return full_auto::GuestAddress(a,4)?std::optional(Word(a)):std::nullopt;
      },[](uint32_t h)->std::optional<uint32_t>{
        const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;
      });
      const auto parent=[](uint32_t e){return Word(e,40);};
      const auto active=arcade_menu.hover_active_element;
      uint32_t send=0;
      if(f&&WithinCarScene(f->element,arcade_accept.card,parent)){
        send=0x5800u;arcade_accept={};  // Stock Accept.
      }else if(f&&active&&WithinCarScene(f->element,active,parent)&&
               now-arcade_accept.step>=std::chrono::milliseconds(full_auto::arcade::kMenuStepMs)){
        const auto here=ArcadeCardPlace(active),there=ArcadeCardPlace(arcade_accept.card);
        if(here<5&&there<5&&here!=there){
          send=full_auto::arcade::HoverRoute::Rightward(here,there)?0x5813u:0x5812u;  // Right or left.
          arcade_accept.step=now;
        }
      }
      if(send){
        rex::xam::X_INPUT_KEYSTROKE key{};
        key.virtual_key=static_cast<uint16_t>(send);key.flags=1u;
        std::memcpy(raw,&key,sizeof(key));c.r3.u64=0;return;
      }
    }
  }

  if(arcade_hover.Pending()&&arcade_menu.thread==thread){
    using full_auto::arcade::HoverStep;
    const auto now=Clock::now();
    const auto at=TrackMs();
    const auto p=arcade_hover.Point();
    const auto scope=ArcadeHoverScope();
    const auto sample=ArcadeSample(p,now,permitted);
    const bool free=empty&&raw&&enabled&&permitted&&dirty_pointer_owner==-1&&
      !arcade_press&&!arcade_release&&!steam_arcade_press&&!steam_arcade_release&&
      !sample.home&&!full_auto::IsFullAutoRaceScene();
    const auto root=arcade_menu.owner.resolved_root;
    const auto cards=ResolveElement(arcade_menu.cards_root);
    const auto back=arcade_menu.owner.sender;
    const auto active=arcade_menu.hover_active_element;
    const auto active_sender=arcade_menu.hover_active_sender;
    const auto table=Word(scope.receiver,16),bytes=Word(table,4);
    const auto parent=[](uint32_t e){return Word(e,40);};
    const bool identity=free&&scope&&
       scope.title==reinterpret_cast<uintptr_t>(rex::kernel::GetProcessRuntime())&&
       table==scope.table&&bytes==scope.table_bytes&&bytes&&bytes%12==0&&bytes<=16*12&&
       root&&cards&&back&&Word(scope.receiver,4)==scope.root&&
       Word(scope.receiver,12)==back&&ResolveElement(scope.root)==root&&
       ResolveElement(back)==arcade_menu.owner.resolved_sender&&WithinCarScene(cards,root,parent);
    const bool owned=identity&&sample.render_fresh&&sample.native_action_ready&&
       sample.owner.generation==scope.generation&&active&&active_sender&&active_sender!=back&&
       now-arcade_menu.focused_arcade_accept<=100ms&&
       ResolveElement(active_sender)==active&&ExactArcadeSlot(table,bytes,active_sender)&&
       WithinCarScene(active,cards,parent);
    const bool navigable=owned&&sample.point_inside&&!sample.overlap&&
       sample.owner.sender!=back&&sample.owner.resolved_sender&&
       ExactArcadeSlot(table,bytes,sample.owner.sender)&&
       ResolveElement(sample.owner.sender)==sample.owner.resolved_sender&&
       WithinCarScene(sample.owner.resolved_sender,cards,parent);
    bool focus_inside=false,other_owner=false;
    if(identity){
      const auto f=StockReceiverForSeat(true,0,[](uint32_t a)->std::optional<uint32_t>{
        return full_auto::GuestAddress(a,4)?std::optional(Word(a)):std::nullopt;
      },[](uint32_t h)->std::optional<uint32_t>{
        const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;
      });
      other_owner=f&&!WithinCarScene(f->element,root,parent);
      focus_inside=owned&&f&&WithinCarScene(f->element,active,parent);
    }
    using full_auto::arcade::HoverCard;
    HoverCard point{};
    if(navigable){
      const auto id=CarStockId(sample.owner.resolved_sender);
      const auto& catalog=full_auto::arcade::rules;
      const auto rule=std::ranges::find_if(catalog,[&](const auto& e){return e.name==id.data();});
      if(rule!=catalog.end())point={sample.owner.sender,sample.owner.resolved_sender,static_cast<uint8_t>(rule->card)};
    }
    auto goal=arcade_hover.Goal();
    const auto exact_goal=[&]{
      if(!goal||!identity||!ExactArcadeSlot(table,bytes,goal.sender)||
         ResolveElement(goal.sender)!=goal.element||!WithinCarScene(goal.element,cards,parent))return false;
      const auto id=CarStockId(goal.element);
      return full_auto::arcade::rules[goal.authored].name==id.data();
    };
    if(const auto step=arcade_hover.Poll({scope,{active_sender,active,arcade_menu.hover_active_card},
         point,free,identity&&!other_owner,focus_inside,navigable,exact_goal()},at)){
      rex::xam::X_INPUT_KEYSTROKE key{};
      key.virtual_key=*step==HoverStep::left?0x5812u:0x5813u;
      key.flags=1u;
      std::memcpy(raw,&key,sizeof(key));c.r3.u64=0;
      native_mouse_activity.store(true,std::memory_order_relaxed);
      return;
    }
  }
  if(!empty)locked_preview_mouse=false; // Authentic nonempty native input takes ownership.
  if(native_card_hover.moving&&!native_face_click.held&&!native_face_click.queued.kind&&
     empty&&raw&&enabled&&permitted&&dirty_pointer_owner==-1&&
     full_auto::IsFullAutoFrontEnd()){
    const auto now=TrackMs();
    if(now>native_card_hover.expires)native_card_hover.Cancel();
    const NativeFace* target=nullptr;
    const NativeFace* active=nullptr;
    bool ambiguous=false;
    for(const auto& card:native_card_hover.paint){
      if(!card.kind||card.thread!=thread||card.view!=steam_native_epoch||
         !card.seen||card.seen>now||now-card.seen>80||
         !(native_card_hover.goal?card.tile==native_card_hover.goal:
           Inside(card.quad,native_card_hover.pointer,.003f)))continue;
      const auto& here=native_face_click.face[card.kind-1];
      if(!here.Live(now,steam_native_epoch)||here.receiver!=card.receiver||
         here.root!=card.root||here.epoch!=card.epoch)continue;
      if(target){ambiguous=true;break;}
      target=&card;active=&here;
    }
    if(!ambiguous&&target&&active){
      if(target->tile==active->tile){
        if(native_card_hover.goal)native_card_hover.rest.Arrive(native_card_hover.pointer,0,0);
        native_card_hover.Cancel();
      }
      else {
        if(native_card_hover.target!=target->tile){
          native_card_hover.target=target->tile;native_card_hover.since=now;
        }
        if(now-native_card_hover.since>=full_auto::arcade::kMenuDwellMs&&
           (!native_card_hover.last_step||now-native_card_hover.last_step>=full_auto::arcade::kMenuStepMs)&&
           native_card_hover.prior!=active->tile){
          const auto parent=[](uint32_t e){return Word(e,40);};
          const auto f=StockReceiverForSeat(true,0,[](uint32_t a)->std::optional<uint32_t>{
            return full_auto::GuestAddress(a,4)?std::optional(Word(a)):std::nullopt;
          },[](uint32_t h)->std::optional<uint32_t>{
            const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;
          });
          bool owns=false;
          if(target->kind==1){
            const auto* mode=full_auto::GuestAddress(kTrackSetupOpenModeByte,1);
            const auto child=ResolveElement(track_child_root);
            owns=track_opener&&track_opener->receiver==target->receiver&&track_thread==thread&&
              track_epoch==target->epoch&&mode&&*mode!=1&&
              ResolveElement(track_opener->root)==target->root&&
              (!child||!f||!WithinCarScene(f->element,child,parent));
          }else owns=car_scope.receiver==target->receiver&&car_scope.ui_thread==thread&&
            car_scope.generation==target->epoch&&ResolveElement(car_scope.root)==target->root;
          const auto x=[](const Quad& q){return (q[0][0]+q[1][0]+q[2][0]+q[3][0])*.25f;};
          const auto dx=x(target->quad)-x(active->quad);
          const bool car_locked=target->kind==2&&std::ranges::any_of(locked_preview_art.paint,[&](const NativeFace& lock){
            return lock.tile==target->tile&&lock.root==target->root&&lock.receiver==target->receiver&&
              lock.epoch==target->epoch&&lock.view==target->view&&lock.thread==thread&&
              lock.seen&&lock.seen<=now&&now-lock.seen<=80;
          });
          if(car_locked)native_card_hover.Cancel(); // No locked-Car D-pad pulse; preserve later stock handlers.
          if(!car_locked&&owns&&f&&WithinCarScene(f->element,target->root,parent)&&
             WithinCarScene(target->tile,target->root,parent)&&std::abs(dx)>.01f){
            native_card_hover.last_step=now;native_card_hover.prior=active->tile;
            native_card_hover.goal=target->tile;
            native_mouse_activity.store(true,std::memory_order_relaxed);
            rex::xam::X_INPUT_KEYSTROKE key{};
            key.virtual_key=dx<0?0x5812u:0x5813u;key.flags=1u; // Focus only, even on a locked tile.
            std::memcpy(raw,&key,sizeof(key));c.r3.u64=0;return;
          }
        }
      }
    }else if(!target){native_card_hover.target=0;native_card_hover.since=0;}
  }else if(!empty)native_card_hover.Cancel();
  if(native_face_click.queued.kind&&native_face_click.queued.thread==thread){
    const auto wanted=native_face_click.queued;const auto now=TrackMs();
    const auto* hit=enabled&&permitted&&dirty_pointer_owner==-1&&now<=native_face_click.expires?
      native_face_click.Pick(native_face_click.released,now,steam_native_epoch):nullptr;
    native_face_click.queued={};
    if(empty&&raw&&hit&&wanted.Same(*hit)){
      const bool track=wanted.kind==1;
      const auto root_handle=track?(track_opener?track_opener->root:0):car_scope.root;
      const auto root=ResolveElement(root_handle);
      const auto parent=[](uint32_t e){return Word(e,40);};
      const auto f=StockReceiverForSeat(true,0,[](uint32_t a)->std::optional<uint32_t>{
        return full_auto::GuestAddress(a,4)?std::optional(Word(a)):std::nullopt;
      },[](uint32_t h)->std::optional<uint32_t>{
        const auto e=ResolveElement(h);return e?std::optional(e):std::nullopt;
      });
      bool owner=false;
      if(track){
        const auto* mode=full_auto::GuestAddress(kTrackSetupOpenModeByte,1);
        owner=track_opener&&track_opener->receiver==wanted.receiver&&track_thread==thread&&
          track_epoch==wanted.epoch&&mode&&*mode!=1&&Word(wanted.receiver,4)==root_handle&&
          Word(wanted.receiver,16)==track_opener->sender;
        if(f&&WithinCarScene(f->element,ResolveElement(track_child_root),parent))owner=false;
      }else owner=car_scope.receiver==wanted.receiver&&car_scope.ui_thread==thread&&
        car_scope.generation==wanted.epoch&&std::string_view(CarStockId(root).data())=="carselect";
      if(owner&&root&&root==wanted.root&&f&&WithinCarScene(f->element,root,parent)&&
         WithinCarScene(wanted.tile,root,parent)&&WithinCarScene(wanted.art,wanted.tile,parent)&&
         std::string_view(CarStockId(wanted.art).data())=="imgMenuSquareSelected"){
        rex::xam::X_INPUT_KEYSTROKE key{};
        key.virtual_key=0x5800u;key.flags=1u;  // Stock Accept; no unlock, focus, or menu replacement.
        std::memcpy(raw,&key,sizeof(key));c.r3.u64=0;return;
      }
    }
  }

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
  if(const auto pending=track_parent_aux_gesture.PendingTarget()){
    const auto scope=CurrentTrackParentAuxScope();
    const auto slot=std::ranges::find_if(kTrackParentAuxSlots,[&](const auto& s){return s.intent==pending->intent;});
    const auto target=track_parent_aux_pick.Current(pending->intent,scope,now);
    if(slot==kTrackParentAuxSlots.end()||!target||
       TrackParentAuxSender(scope,*slot,target->element)!=target->sender){
      track_parent_aux_gesture.Invalidate();
    }else if(const auto chosen=track_parent_aux_gesture.Drain(target,now,empty&&raw)){
      rex::xam::X_INPUT_KEYSTROKE record{};
      record.virtual_key=*chosen==CarFooterIntent::accept?0x5800:*chosen==CarFooterIntent::back?0x5801:0x5804;
      record.flags=1;
      std::memcpy(raw,&record,sizeof(record));
      c.r3.u64=0;
      return;
    }
  }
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


#ifdef _WIN32
struct VerifiedTopPauseBack {
  full_auto::menu::PauseBackOwner owner;
  full_auto::menu::TopPauseRow focus;
  bool resume_visible;
};

static std::optional<VerifiedTopPauseBack> ReadTopPauseBack() {
  if(!enabled||!permitted||!stock_pause_receiver||!steam_native_epoch||full_auto::IsFullAutoFrontEnd())
    return {};
  const auto thread=GetCurrentThreadId();
  const auto word=[](unsigned at)->std::optional<unsigned>{
    return at<=UINT32_MAX-3&&full_auto::GuestAddress(at,4)?std::optional(Word(at)):std::nullopt;
  };
  const auto resolve=[](unsigned at)->std::optional<unsigned>{
    const auto el=ResolveElement(at);return el?std::optional(el):std::nullopt;
  };
  const auto top=stock_pause_rows.Lookup(word,PausePointerAction::resume,stock_pause_receiver,thread);
  if(!top||top->proof.receiver>UINT32_MAX-348)return {};
  const auto* blocked=full_auto::GuestAddress(top->proof.receiver+348,1);
  const auto focus=full_auto::menu::StockReceiverForSeat(true,0,word,resolve);
  const auto root=resolve(top->proof.root);
  if(!blocked||*blocked||!focus||!root)return {};
  const auto parent=[&](unsigned el)->std::optional<unsigned>{
    return el<=UINT32_MAX-40?word(el+40):std::nullopt;
  };
  std::optional<full_auto::menu::TopPauseRow> active;
  for(auto action : {PausePointerAction::resume,PausePointerAction::restart,
                       PausePointerAction::settings,PausePointerAction::quit}){
    const auto row=stock_pause_rows.Lookup(word,action,stock_pause_receiver,thread);
    if(!row||row->proof.root!=top->proof.root||row->proof.generation!=top->proof.generation) continue;
    const auto item=resolve(row->proof.child);
    if(!item||!full_auto::menu::InSelectedPauseRow(parent,focus->element,*item,*root))continue;
    if(active)return {};
    active=static_cast<full_auto::menu::TopPauseRow>(static_cast<unsigned>(action));
  }
  if(!active)return {};
  const auto& visual=stock_pause_pointer_visuals[0];
  const full_auto::menu::PauseDrawKey draw_key{top->proof.receiver,top->proof.root,top->proof.child,
      visual.leaf,top->proof.generation};
  const bool resume_visible=visual.leaf&&visual.draw.Lookup(draw_key,ResumeMs()).has_value();
  const auto id=top->proof;
  return VerifiedTopPauseBack{{id.receiver,id.root,thread,id.generation,steam_native_epoch},*active,resume_visible};
}

static bool CompleteTopPauseBack(unsigned output,unsigned stock_result) {
  const bool empty=stock_result==4306u||stock_result==0x800710d2u;
  rex::xam::X_INPUT_KEYSTROKE prior{};
  if(!empty){
    const auto* source=stock_result==0?full_auto::GuestAddress(output,sizeof(prior)):nullptr;
    if(!source){pause_back_route.Cancel();return false;}
    std::memcpy(&prior,source,sizeof(prior));
    const auto key=static_cast<unsigned>(prior.virtual_key);
    const auto flags=static_cast<unsigned>(prior.flags);
    if(key==0x5801u&&(flags&2u)&&pause_back_route.Active())return false;
    if(key!=0x5801u||(flags&1u)==0u||(flags&4u)!=0u){
      pause_back_route.Cancel();return false;
    }
  } else if(!pause_back_route.Active())return false;

  const auto live=ReadTopPauseBack();
  if(!live){pause_back_route.Cancel();return false;}
  const auto now=ResumeMs();
  if(!empty&&!pause_back_route.Start(live->owner,live->focus,now))return false;
  const auto step=pause_back_route.Poll(live->owner,live->focus,now,false,false,live->resume_visible);
  if(!step)return false;
  auto* target=full_auto::GuestOutput(output,sizeof(prior));
  if(!target){pause_back_route.Cancel();return false;}
  rex::xam::X_INPUT_KEYSTROKE next{};
  next.virtual_key=*step==full_auto::menu::PauseBackStep::up?0x5810u:0x5800u;
  next.flags=1u;
  std::memcpy(target,&next,sizeof(next));
  if(*step==full_auto::menu::PauseBackStep::accept) InvalidatePausePointerVisuals();
  return true;
}
#endif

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
#ifdef _WIN32
  if(CompleteTopPauseBack(output,stock_result))return true;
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

