#pragma once
#include <cstdint>
#include <optional>

namespace full_auto::intro {
enum class Stage : std::uint8_t { none, opening_clip, initial_attract, pressed_start, credits, attract_from_menu, playing };
enum class DeviceKey : std::uint8_t { enter, space, primary_mouse, other };
struct MovieScope {
  std::uint64_t title{},media{},decoder{},foreground{};
  Stage stage{Stage::none};
  bool operator==(const MovieScope&)const=default;
  bool Live()const{return title&&media&&decoder&&foreground&&(stage==Stage::opening_clip||stage==Stage::initial_attract);}
};
struct IntroObservation {
  MovieScope scope;
  bool visible_movie_frame{}, guarded_original_skip_route{};
};
struct Disposition { bool consumed{},trigger_original_skip{}; };
class OpeningSkipGate {
 public:
  void Observe(const IntroObservation& p) {
    if(!p.scope.Live()||!p.visible_movie_frame||!p.guarded_original_skip_route){
      active_.reset();return;
    }
    if(last_.has_value()&&*last_==p.scope&&issued_)return;
    active_=p.scope;
  }
  Disposition Edge(DeviceKey key,bool down,bool repeat,MovieScope now,bool overlay_or_unfocused) {
    if(key==DeviceKey::other)return {};
    if(release_&&*release_==key){
      if(!down){release_.reset();return {true,false};}
      return {true,false};
    }
    if(!active_||overlay_or_unfocused||repeat||!down||!now.Live()||*active_!=now)return {};
    if(issued_&&last_&&*last_==now)return {};
    issued_=true;last_=now;release_=key;active_.reset();return {true,true};
  }
  void ResetTitle() {
    active_.reset();last_.reset();release_.reset();issued_=false;
  }
 private:
  std::optional<MovieScope> active_,last_;
  std::optional<DeviceKey> release_;
  bool issued_{};
};
}

