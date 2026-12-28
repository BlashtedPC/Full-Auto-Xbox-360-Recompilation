#pragma once
#include "wii_ir_navigation.h"
#include <optional>
#include <cmath>
#include <utility>
namespace full_auto::wii {
enum class ScopeKind { none, menu, guide, race };
enum class Navigation { left, right, up, down };
struct RouteFrame {
  SensorRoute route{};
  ScopeKind scope{};
  std::uint64_t scene{}, stamp{};
  bool focused{}, enabled{}, calibrating{};
  bool a{}, home{}, dleft{}, dright{}, dup{}, ddown{};
  float thumb_x{},thumb_y{};
  std::optional<IrPointer> cursor;
};
struct MenuActions {
  std::optional<IrPointer> hover, click;
  std::optional<Navigation> nav;
  bool select{}, open_guide{};
};
class WiiMenuRouter {
  struct Press {
    ScopeKind scope{};
    std::uint64_t scene{}, down{};
    std::optional<IrPointer> point;
    bool moved{};
  };
  SensorRoute route_{};
  std::uint64_t last_{},repeat_at_{};
  bool seen_a_{},seen_home_{}, waiting_neutral_{true};
  std::optional<Press> press_;
  std::optional<Navigation> prior_dir_;
  static bool Good(const IrPointer& p){
    return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.tilt_degrees)&&
           p.x>=0&&p.x<=1&&p.y>=0&&p.y<=1&&std::abs(p.tilt_degrees)<=50;
  }
  static std::optional<Navigation> Direction(const RouteFrame& f){
    const std::array bits{f.dleft,f.dright,f.dup,f.ddown};
    const std::array dirs{Navigation::left,Navigation::right,Navigation::up,Navigation::down};
    const auto n=std::ranges::count(bits,true);
    if(n>1)return {};
    if(n==1)return dirs[std::ranges::find(bits,true)-bits.begin()];
    if(!std::isfinite(f.thumb_x)||!std::isfinite(f.thumb_y)||
       std::abs(f.thumb_x)>1||std::abs(f.thumb_y)>1)return {};
    const auto x=std::abs(f.thumb_x),y=std::abs(f.thumb_y);
    if(std::max(x,y)<.58f||std::abs(x-y)<.16f)return {};
    if(x>y)return f.thumb_x<0 ? Navigation::left : Navigation::right;
    return f.thumb_y<0 ? Navigation::up : Navigation::down;
  }
 public:
  void Bind(SensorRoute owned){*this={};route_=owned;}
  void LoseFocus(){waiting_neutral_=true;press_.reset();prior_dir_.reset();}
  MenuActions Update(const RouteFrame& f,std::uint64_t now){
    MenuActions out;
    if(!route_.device||!route_.generation||f.route!=route_||!f.stamp||f.stamp<=last_||
       f.stamp>now||now-f.stamp>85)return out;
    if(last_&&f.stamp-last_>150)LoseFocus();
    last_=f.stamp;
    if(!f.scene||!f.focused||!f.enabled||f.calibrating||f.scope==ScopeKind::none){LoseFocus();return out;}
    const auto dir=Direction(f);
    if(waiting_neutral_){
      if(f.a||f.home||dir||f.dleft||f.dright||f.dup||f.ddown)return out;
      waiting_neutral_=false;seen_a_=seen_home_=false;
    }
    const bool new_A=f.a&&!std::exchange(seen_a_,f.a);
    if(!f.a)seen_a_=false;
    const bool new_Home=f.home&&!std::exchange(seen_home_,f.home);
    if(!f.home)seen_home_=false;
    if(new_Home){
      press_.reset();prior_dir_.reset();
      out.open_guide=f.scope!=ScopeKind::guide;
      return out; // opening the Guide never also clicks through
    }
    const bool in_ui=f.scope==ScopeKind::menu||f.scope==ScopeKind::guide;
    if(!in_ui){press_.reset();prior_dir_.reset();return out;}
    if(f.cursor&&Good(*f.cursor))out.hover=f.cursor;
    if(dir&&(!prior_dir_||dir!=prior_dir_||f.stamp>=repeat_at_)){
      out.nav=dir;repeat_at_=f.stamp+(dir==prior_dir_?90:330);
      if(press_)press_->moved=true;
    }
    prior_dir_=dir;
    if(new_A&&!out.nav)press_=Press{f.scope,f.scene,f.stamp,out.hover,false};
    if(press_){
      if(press_->scope!=f.scope||press_->scene!=f.scene||f.stamp-press_->down>450)press_.reset();
      else if(press_->point&&(!out.hover||
              std::hypot((press_->point->x-out.hover->x)*16.f/9.f,press_->point->y-out.hover->y)>.016f))
           press_->moved=true;
    }
    if(!f.a&&press_){
      if(!press_->moved&&!out.nav){
        if(press_->point&&out.hover)out.click=out.hover;
        else if(!press_->point&&!out.hover)out.select=true;
      }
      press_.reset();
    }
    return out;
  }
};
}

