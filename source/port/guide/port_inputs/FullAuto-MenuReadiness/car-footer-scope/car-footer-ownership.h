#pragma once
#include "car-footer-pick.h"
#include <array>
#include <algorithm>

namespace full_auto::menu {
template<class Parent>
bool WithinCarScene(uint32_t node,uint32_t scene,Parent parent) {
  if(!node||!scene)return false;
  std::array<uint32_t,16> seen{};
  for(unsigned n=0;node&&n<seen.size();++n) {
    if(node==scene)return true;
    if(std::find(seen.begin(),seen.begin()+n,node)!=seen.begin()+n)return false;
    seen[n]=node;
    node=parent(node);
  }
  return false;
}

// The stock receiver may switch to an outer menu root while the original
// Car Select scene and its sender remain live. Never accept a shared outer
// menu as focus proof, and do not carry ownership across a replaced sender.
template<class Parent>
bool CarFooterOwnsRender(uint32_t exactScene,uint32_t expectedSender,
                         uint32_t liveSender,uint32_t art,uint32_t focused,
                         bool modal,bool available,Parent parent) {
  return !modal&&available&&expectedSender&&expectedSender==liveSender&&
    expectedSender!=exactScene&&WithinCarScene(expectedSender,exactScene,parent)&&
    art!=expectedSender&&WithinCarScene(art,expectedSender,parent)&&
    WithinCarScene(focused,exactScene,parent);
}
template<class Parent>
bool CarFooterOwnsNativeMenu(uint32_t exactScene,uint32_t liveMenu,
                            uint32_t symbolicMenu,uint32_t expectedSender,
                            uint32_t liveSender,uint32_t art,uint32_t focus,
                            bool blocked,bool available,Parent parent) {
  // The stock receiver now points at its child named Menu. Require the
  // exact resolved live child and its original parent, not any other Menu.
  return liveMenu&&liveMenu==symbolicMenu&&parent(liveMenu)==exactScene&&
    WithinCarScene(focus,liveMenu,parent)&&
    CarFooterOwnsRender(exactScene,expectedSender,liveSender,art,focus,blocked,available,parent);
}
}
