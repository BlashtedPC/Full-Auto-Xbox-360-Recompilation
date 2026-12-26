#pragma once
#include <array>
#include <cstdint>
#include <optional>
namespace full_auto::menu {
class FrontAudioRailPilot {
 public:
  using Point=std::array<float,2>;
  enum class Pulse{down,left,right};
  struct Box {float l{},t{},r{},b{};
    constexpr bool Valid()const{return l>=0&&t>=0&&r<=1&&b<=1&&l<r&&t<b;}
    constexpr bool Covers(Point p)const{return p[0]>=l&&p[0]<=r&&p[1]>=t&&p[1]<=b;}
  };
  struct Paint {Box box{};std::uint64_t at{};};
  struct Rail{Paint channel{},line{},thumb{};};
  struct Scene {
    std::uint32_t owner{},root{},thread{},focus{};
    std::uint64_t epoch{},view{},focused_at{};
    std::array<std::uint32_t,4> rows{};
    std::array<Rail,4> rails{};
    std::array<std::uint64_t,4> selected_art{};
    std::array<Paint,6> footer{}; // A/B/X image and caption
    static constexpr bool Fresh(Paint p,std::uint64_t now){return p.box.Valid()&&p.at&&now>=p.at&&now-p.at<=80;}
    constexpr bool Complete(std::uint64_t v,std::uint64_t n)const{
      if(!owner||!root||!thread||!epoch||v!=view||!v||!focused_at||n<focused_at||n-focused_at>80)return false;
      bool has_focus=false;
      for(unsigned i=0;i<4;++i){
        if(!rows[i]||!Fresh(rails[i].channel,n)||!Fresh(rails[i].line,n)||!Fresh(rails[i].thumb,n))return false;
        const auto c=rails[i].channel.box,l=rails[i].line.box,t=rails[i].thumb.box;
        if(!c.Covers({l.l,l.t})||!c.Covers({l.r,l.b})||t.l<c.l||t.r>c.r||t.t>l.t||t.b<l.b||
           (i&&rails[i-1].channel.box.b>=c.t))return false;
        for(unsigned j=0;j<i;++j)if(rows[j]==rows[i])return false;
        has_focus|=rows[i]==focus;
      }
      if(!has_focus)return false;
      for(const auto& f:footer)if(!Fresh(f,n))return false;
      return true;
    }
  };
 private:
  struct Pick{bool right;unsigned target;std::uint32_t owner,root,focus;std::uint64_t epoch,view,at;Point point;};
  bool held_=false;
  struct Job{Pick click;std::uint64_t down_at{};};
  std::optional<Pick> press_;
  std::optional<Job> pending_;
  static constexpr std::optional<bool> Direction(const Scene&s,unsigned row,Point p){
    if(row>=4)return {};
    const auto& rail=s.rails[row];
    if(!rail.channel.box.Covers(p)||
       p[0]<rail.line.box.l||p[0]>rail.line.box.r)return {};
    if(p[0]<rail.thumb.box.l)return false;
    if(p[0]>rail.thumb.box.r)return true;
    return {};
  }
  static constexpr bool NewFocusArt(const Scene&s,unsigned row,std::uint64_t now){
    return row<4&&s.selected_art[row]&&now>=s.selected_art[row]&&now-s.selected_art[row]<=80;
  }
  static constexpr bool Same(const Pick&p,const Scene&s){
    return p.owner==s.owner&&p.root==s.root&&p.epoch==s.epoch&&p.view==s.view;
  }
 public:
  constexpr bool Busy()const{return press_.has_value()||pending_.has_value();}
  constexpr void Reset(){press_.reset();pending_.reset();}
  constexpr void Move(bool ok,Point p){
    if(!press_)return;
    const auto dx=p[0]-press_->point[0],dy=p[1]-press_->point[1];
    if(!ok||!(dx>=-.007f&&dx<=.007f&&dy>=-.008f&&dy<=.008f))press_.reset();
  }
  constexpr bool Edge(const Scene&s,bool down,bool ok,Point p,std::uint64_t view,std::uint64_t now){
    if(!down){
      if(!held_)return false;
      held_=false;Move(ok,p);
      if(press_&&Same(*press_,s)&&press_->focus==s.focus&&s.Complete(view,now)&&press_->at<=now&&now-press_->at<=400&&
         Direction(s,press_->target,p)==std::optional<bool>(press_->right)) {
        pending_=Job{*press_,0};pending_->click.at=now;
      }
      press_.reset();return true;
    }
    if(held_)return true;
    if(!ok||!s.Complete(view,now)||!(p[0]>=0&&p[0]<=1&&p[1]>=0&&p[1]<=1))return false;
    for(const auto& f:s.footer)if(f.box.Covers(p)){Reset();return false;}
    Reset();
    const auto capture=[&](unsigned row,bool right){press_=Pick{right,row,s.owner,s.root,s.focus,s.epoch,s.view,now,p};};
    // All four stock focused steps passed R117. The formerly verified
    // Menu SFX route is unchanged; other newly enabled rows also demand
    // their own fresh original selected art at press and poll.
    for(unsigned i=0;i<4;++i)if(s.focus==s.rows[i]&&(i==1||NewFocusArt(s,i,now))){
      if(const auto dir=Direction(s,i,p)){capture(i,*dir);break;}
    }
    // The only off-focus route remains the exact R114 MMusic -> MSFX hop.
    if(!press_&&s.focus==s.rows[0]&&NewFocusArt(s,0,now))
      if(const auto dir=Direction(s,1,p))capture(1,*dir);
    return held_=true; // blank or non-proven rail is inert, not generic Accept
  }
  constexpr std::optional<Pulse> Poll(const Scene&s,std::uint32_t thread,std::uint32_t actual_focus,
       std::uint64_t view,std::uint64_t now,bool stock_busy,bool output){
    if(stock_busy){Reset();return {};}
    if(!pending_)return {};
    auto& job=*pending_;
    const auto& p=job.click;
    const auto stop=[&]()->std::optional<Pulse>{pending_.reset();return {};};
    if(!output||p.at>now||thread!=s.thread||!Same(p,s)||view!=s.view)return stop();
    if(!job.down_at){
      if(now-p.at>100||actual_focus!=p.focus||s.focus!=p.focus||!s.Complete(view,now)||
         Direction(s,p.target,p.point)!=std::optional<bool>(p.right))return stop();
      if(p.target>=4)return stop();
      if(p.target==1&&p.focus==s.rows[0]){
        if(!NewFocusArt(s,0,now))return stop();
        job.down_at=now;
        return Pulse::down;
      }
      if(p.focus!=s.rows[p.target]||(p.target!=1&&!NewFocusArt(s,p.target,now)))return stop();
    }else{
      if(now<job.down_at||now-job.down_at>180)return stop();
      if(actual_focus&&actual_focus!=s.rows[0]&&actual_focus!=s.rows[1])return stop();
      if(actual_focus!=s.rows[1]||s.focus!=actual_focus||!s.Complete(view,now))return {};
      const auto& rail=s.rails[1];
      if(s.focused_at<=job.down_at||s.selected_art[1]<=job.down_at||
         now<s.selected_art[1]||now-s.selected_art[1]>80||
         rail.channel.at<=job.down_at||rail.line.at<=job.down_at||rail.thumb.at<=job.down_at)return {};
      if(p.target!=1||Direction(s,1,p.point)!=std::optional<bool>(p.right))return stop();
    }
    const auto result=p.right?Pulse::right:Pulse::left;
    pending_.reset();
    return result;
  }
};
}
