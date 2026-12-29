#pragma once
#include <array>
#include <cstdint>
namespace full_auto::menu {
struct SettingsMainBlankFence {
  static constexpr unsigned kButtons=7; // five categories, A and B
  using Point=std::array<float,2>;
  struct Bounds {
    float left{}, top{}, right{}, bottom{};
    constexpr bool Valid()const {
      return left>=0&&top>=0&&right<=1&&bottom<=1&&left<right&&top<bottom;
    }
    constexpr bool Covers(Point p)const {
      return p[0]>=left&&p[0]<=right&&p[1]>=top&&p[1]<=bottom;
    }
  };
  struct Witness {std::uint32_t leaf{};std::uint64_t at{};Bounds bounds{};};
  struct Button {std::uint32_t owner{},group{};std::array<Witness,2> draw{};};
  std::array<Button,kButtons> buttons{};
  Witness row_panel{};
  std::uint64_t row_panel_conflict{};
  std::uint32_t root{},thread{},focus{};
  std::uint64_t viewport{},focus_at{},episode{};
  bool held=false; // exactly one release for a blank down, even across invalidation
  static constexpr bool Fresh(std::uint64_t at,std::uint64_t now) {
    return at&&now>=at&&now-at<=80;
  }
  constexpr void ClearScene(){
    buttons={};row_panel={};row_panel_conflict=0;
    root=thread=focus=0; viewport=focus_at=0;
  }
  constexpr void ObserveFocus(std::uint32_t r,std::uint32_t t,std::uint64_t v,
                              std::uint32_t f,std::uint64_t at) {
    if(!r||!t||!v||!f||!at){ClearScene();return;}
    if(root!=r||thread!=t||viewport!=v){
      ClearScene();
      if(episode==UINT64_MAX)return;
      ++episode;
    }
    root=r;thread=t;viewport=v;focus=f;focus_at=at;
  }
  constexpr void ObservePaint(unsigned id,unsigned layer,std::uint32_t owner,
      std::uint32_t group,std::uint32_t leaf,std::uint64_t at,Bounds bounds) {
    if(!root||!thread||!focus||!at||!owner||!group||!leaf||id>=kButtons||layer>=2||!bounds.Valid())return;
    auto& b=buttons[id];
    if(b.owner!=owner||b.group!=group)b={owner,group,{}};
    b.draw[layer]={leaf,at,bounds};
  }
  // Optional visual clipping: only the exact original named panel, as
  // established by the source observer; never used for A and B footers.
  constexpr void ObservePanel(std::uint32_t leaf,std::uint64_t at,Bounds bounds){
    if(!root||!leaf||!at||!bounds.Valid())return;
    if(row_panel.leaf&&row_panel.leaf!=leaf&&Fresh(row_panel.at,at))row_panel_conflict=at;
    row_panel={leaf,at,bounds};
  }
  constexpr bool PanelMatchesRows(std::uint64_t now)const {
    if(!row_panel.leaf||!Fresh(row_panel.at,now)||Fresh(row_panel_conflict,now))return false;
    const auto& p=row_panel.bounds;
    for(unsigned i=0;i<5;++i){
      const auto& bg=buttons[i].draw[0].bounds;
      const auto& label=buttons[i].draw[1].bounds;
      if(!p.Covers({bg.left,bg.top})||!p.Covers({bg.left,bg.bottom})||
         !p.Covers({label.left,label.top})||!p.Covers({label.right,label.bottom})||
         !(bg.right>p.right))return false;
    }
    return true;
  }
  constexpr bool CategoryCovers(unsigned i,Point point,bool clip_rows)const {
    if(i>=5||(clip_rows&&!row_panel.bounds.Covers(point)))return false;
    return buttons[i].draw[0].bounds.Covers(point)||buttons[i].draw[1].bounds.Covers(point);
  }
  constexpr bool Complete(std::uint64_t v,std::uint64_t now)const {
    if(!root||!thread||!focus||!v||viewport!=v||!Fresh(focus_at,now))return false;
    bool focus_seen=false;
    for(unsigned i=0;i<kButtons;++i){
      const auto& b=buttons[i];
      if(!b.owner||!b.group||!b.draw[0].leaf||!b.draw[1].leaf||b.draw[0].leaf==b.draw[1].leaf||
         !Fresh(b.draw[0].at,now)||!Fresh(b.draw[1].at,now))return false;
      for(unsigned j=0;j<i;++j)
        if(buttons[j].owner==b.owner||buttons[j].group==b.group)return false;
      if(i<5&&b.owner==focus)focus_seen=true;
    }
    return focus_seen;
  }
  // The whole Back prompt, from its glyph to the end of its label.
  constexpr bool BackPrompt(Point p,std::uint64_t v,std::uint64_t now)const {
    if(!Complete(v,now))return false;
    Bounds all=buttons[6].draw[0].bounds;
    const auto& label=buttons[6].draw[1].bounds;
    all={all.left<label.left?all.left:label.left,all.top<label.top?all.top:label.top,
         all.right>label.right?all.right:label.right,all.bottom>label.bottom?all.bottom:label.bottom};
    return all.Covers(p);
  }
  constexpr bool Edge(bool down,bool eligible,Point point,std::uint64_t v,std::uint64_t now) {
    if(!down){const bool release=held;held=false;return release;}
    if(held)return true;
    if(!eligible||!Complete(v,now)||!(point[0]>=0&&point[0]<=1&&point[1]>=0&&point[1]<=1))return false;
    const bool clip_rows=PanelMatchesRows(now);
    for(unsigned i=0;i<5;++i)if(CategoryCovers(i,point,clip_rows))return false;
    for(unsigned i=5;i<kButtons;++i)
      for(const auto& d:buttons[i].draw)if(d.bounds.Covers(point))return false;
    return held=true;
  }
};
}
