#pragma once
#include <chrono>
namespace full_auto::pipeline_qa {
struct ShortWaitBudget {
 const void* owner=nullptr;bool consumed=false;
 void Reset(const void* id){owner=id;consumed=false;}
 bool Take(const void* id){if(owner!=id)Reset(id);if(consumed)return false;consumed=true;return true;}
 template<class Read,class Now,class Pause>
 auto Poll(const void* id,Read read,Now now,Pause pause){
  using namespace std::chrono_literals;
  auto ready=read();
  if(ready||!Take(id))return ready;
  const auto deadline=now()+250us;
  while(now()<deadline){pause();if((ready=read()))return ready;}
  return decltype(ready){};
 }
};
}
