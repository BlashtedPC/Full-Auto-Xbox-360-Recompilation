#pragma once
#include <cstdint>
#include <optional>

namespace full_auto::wii {
// Track the exact local UI control that was under the glove when A went
// down. A list reorder or scrolling during the press cannot click whatever
// de novo appears at that coordinate on release.
class GuideIrHitLatch {
 public:
  void StartFrame(std::uint64_t page,std::uint64_t profile,std::uint64_t generation,
                  bool enabled,bool down,bool release) {
    if(!page||!profile||!generation||!enabled||page!=page_||
       profile!=profile_||generation!=generation_){
      armed_.reset();
      // Held input after a surface/profile change cannot start a gesture.
      was_down_=down;
    }
    page_=page;profile_=profile;generation_=generation;
    acquire_=enabled&&down&&!was_down_&&!release;
    commit_=enabled&&release&&!down&&was_down_;
    if(!down&&!commit_)armed_.reset();
    was_down_=down;
    inspected_=false;
  }
  bool Visit(std::uint64_t exact_control,bool eligible,bool hit){
    if(!eligible||!hit||!exact_control||inspected_)return false;
    inspected_=true;
    if(acquire_)armed_=exact_control;
    if(!commit_)return false;
    const bool matches=armed_&&*armed_==exact_control;
    armed_.reset();
    commit_=false;
    return matches;
  }
  void EndFrame(){
    if(commit_)armed_.reset();
    commit_=acquire_=false;
  }
 private:
  std::uint64_t page_{},profile_{},generation_{};
  std::optional<std::uint64_t> armed_;
  bool acquire_{},commit_{},was_down_{},inspected_{};
};
}