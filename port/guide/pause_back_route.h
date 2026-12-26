#pragma once
#include <cstdint>
#include <optional>
namespace full_auto::menu {
struct PauseBackOwner {
  std::uint32_t receiver{},root{},thread{};
  std::uint64_t generation{},viewport{};
  friend bool operator==(const PauseBackOwner&,const PauseBackOwner&)=default;
  constexpr bool valid()const{return receiver&&root&&thread&&generation&&viewport;}
};
enum class TopPauseRow : std::uint8_t { resume,restart,settings,quit };
enum class PauseBackStep : std::uint8_t { up,accept };
class PauseBackRoute {
 public:
  bool Start(PauseBackOwner owner,TopPauseRow row,std::uint64_t now){
    Cancel();
    if(!owner.valid()||!now||!Valid(row))return false;
    owner_=owner;row_=row;since_=now;return true;
  }
  std::optional<PauseBackStep> Poll(PauseBackOwner live,TopPauseRow row,std::uint64_t now,
        bool competing_input,bool blocking_menu,bool resume_row_currently_visible){
    if(!owner_||*owner_!=live||!Valid(row)||competing_input||blocking_menu||
       now<since_||now-since_>550){Cancel();return {};}
    if(expected_){
      if(row==row_)return {};
      if(row!=*expected_){Cancel();return {};}
      row_=row;expected_.reset();
    }
    if(row!=row_){Cancel();return {};}
    if(row==TopPauseRow::resume){
      if(!resume_row_currently_visible)return {};
      Cancel();return PauseBackStep::accept;
    }
    expected_=static_cast<TopPauseRow>(static_cast<unsigned>(row)-1u);
    return PauseBackStep::up;
  }
  bool Active()const{return owner_.has_value();}
  void Cancel(){owner_.reset();expected_.reset();since_=0;}
 private:
  static constexpr bool Valid(TopPauseRow row){return static_cast<unsigned>(row)<=3;}
  std::optional<PauseBackOwner> owner_;
  std::optional<TopPauseRow> expected_;
  TopPauseRow row_{};
  std::uint64_t since_{};
};
}

