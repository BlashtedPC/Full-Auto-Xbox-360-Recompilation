#pragma once
namespace full_auto::mouse {
class PromptPointerIntent {
 public:
  void Clear(){seeded_=false;}
  bool Click(bool eligible){if(!eligible){Clear();return false;}return true;}
  bool Move(bool eligible,float x,float y){
    if(!eligible){Clear();return false;}
    if(!seeded_){seeded_=true;x_=x;y_=y;return false;}
    const float dx=x-x_,dy=y-y_;
    if(dx*dx+dy*dy<16.0f)return false;
    x_=x;y_=y;return true;
  }
 private:
  float x_{},y_{};
  bool seeded_{};
};
}
