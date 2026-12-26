#pragma once
#include "settings_main_blank_fence.h"
#include <optional>
namespace full_auto::menu {
class SettingsMainCategoryClick {
 public:
  using Paint=SettingsMainBlankFence;
  enum class Pulse{up,down,accept};
  struct Scope {
    std::uint32_t root{},thread{};
    std::uint64_t viewport{},episode{};
    std::array<std::uint32_t,5> rows{};
    constexpr bool operator==(const Scope&)const=default;
  };
  struct Hit {Scope scope{};unsigned row{};constexpr bool operator==(const Hit&)const=default;};
 private:
  struct Press{Hit hit;int x,y;std::uint64_t at;};
  struct Job{Hit hit;unsigned last_focus;std::optional<unsigned> next;std::uint64_t start,issued;};
  std::optional<Press> press_;
  std::optional<Job> job_;
  bool holds_release_=false;
  static constexpr Scope Identity(const Paint& p){
    Scope s{p.root,p.thread,p.viewport,p.episode,{}};
    for(unsigned i=0;i<5;++i)s.rows[i]=p.buttons[i].owner;
    return s;
  }
  static constexpr unsigned Focus(const Paint& p,const Scope& s){
    for(unsigned i=0;i<5;++i)if(p.focus==s.rows[i])return i;
    return 5;
  }
  static constexpr bool Ordered(const Paint& p){
    for(unsigned i=1;i<5;++i)
      if(!(p.buttons[i-1].draw[0].bounds.bottom<p.buttons[i].draw[0].bounds.top))return false;
    return true;
  }
  static constexpr std::optional<Hit> Find(const Paint& p,Paint::Point point,
       std::uint64_t v,std::uint64_t now){
    if(!p.Complete(v,now)||!Ordered(p))return {};
    const auto s=Identity(p);
    for(unsigned i=5;i<7;++i)for(const auto& d:p.buttons[i].draw)
      if(d.bounds.Covers(point))return {};
    std::optional<Hit> hit;
    const bool clip_rows=p.PanelMatchesRows(now);
    for(unsigned i=0;i<5;++i)
      if(p.CategoryCovers(i,point,clip_rows)){
        if(hit&&hit->row!=i)return {};
        hit=Hit{s,i};
      }
    return hit;
  }
 public:
  constexpr void Cancel(){press_.reset();job_.reset();}
  constexpr bool Busy()const{return press_.has_value()||job_.has_value();}
  constexpr void Move(bool eligible,int x,int y){
    if(!press_)return;
    const auto dx=std::int64_t{x}-press_->x,dy=std::int64_t{y}-press_->y;
    if(!eligible||dx<-6||dx>6||dy<-6||dy>6)press_.reset();
  }
  constexpr bool Edge(const Paint& p,bool down,bool eligible,Paint::Point point,int x,int y,
       std::uint64_t v,std::uint64_t now){
    if(down){
      if(holds_release_)return true;
      const auto hit=eligible?Find(p,point,v,now):std::nullopt;
      if(!hit){Cancel();return false;}
      job_.reset();
      press_=Press{*hit,x,y,now};
      return holds_release_=true;
    }
    if(!holds_release_)return false;
    holds_release_=false;
    Move(eligible,x,y);
    const auto hit=eligible?Find(p,point,v,now):std::nullopt;
    if(press_&&hit&&*hit==press_->hit&&now>=press_->at&&now-press_->at<=450){
      const auto focus=Focus(p,hit->scope);
      if(focus<5)job_=Job{*hit,focus,{},now,0};
    }
    press_.reset();
    return true;
  }
  constexpr std::optional<Pulse> Poll(const Paint& p,std::uint32_t root,
       std::uint32_t real_focus,std::uint32_t thread,std::uint64_t viewport,
       std::uint64_t now,bool native_busy,bool usable_output){
    if(native_busy){Cancel();return {};}
    if(!job_)return {};
    auto& j=*job_;
    const auto stop=[&]()->std::optional<Pulse>{job_.reset();return {};};
    if(now<j.start||now-j.start>750||thread!=j.hit.scope.thread||
       viewport!=j.hit.scope.viewport||
       (root&&root!=j.hit.scope.root)||p.episode!=j.hit.scope.episode||
       (j.next&&(now<j.issued||now-j.issued>175)))return stop();
    if(!usable_output||!root||!real_focus||!p.Complete(viewport,now))return {};
    if(Identity(p)!=j.hit.scope||!Ordered(p))return stop();
    const auto seen=Focus(p,j.hit.scope);
    if(seen>=5||real_focus!=p.focus)return {};
    if(j.next){
      if(seen==j.last_focus)return {};
      if(seen!=*j.next)return stop();
      if(p.focus_at<=j.issued||p.buttons[seen].draw[0].at<=j.issued||
         p.buttons[seen].draw[1].at<=j.issued)return {};
      j.last_focus=seen;j.next.reset();
    }else if(seen!=j.last_focus)return stop();
    if(seen==j.hit.row){job_.reset();return Pulse::accept;}
    const bool down=seen<j.hit.row;
    j.next=down?seen+1:seen-1;j.issued=now;
    return down?Pulse::down:Pulse::up;
  }
};
}
