#pragma once
#include <array>
#include <cstdint>
#include <optional>
namespace pause_resume_qa {
struct Owner {
 std::uint32_t receiver{}, root{}, child{}, ctor_thread{};
 std::uint64_t generation{};
};
template<class Word>
std::optional<std::uint32_t> ResumeSlot(Word word,std::uint32_t receiver) noexcept {
 if(!receiver||receiver>0xffffffeF) return {};
 const auto ptr=word(receiver+16);
 if(!ptr||!*ptr||*ptr>0xffffffA0) return {};
 const auto cap=word(*ptr), used=word(*ptr+4);
 if(!cap||!used||*used<12||*used>96||*used%12||*cap<*used) return {};
 return *ptr+8;
}
template<class Word>
std::optional<Owner> Bind(Word word,std::uint32_t native_return,std::uint32_t receiver,
                          std::uint32_t root,std::uint32_t out,std::uint32_t stock_result,
                          std::uint32_t thread,std::uint64_t generation) noexcept {
 if(native_return!=0x8211DF58||!root||stock_result||!thread||!generation) return {};
 const auto slot=ResumeSlot(word,receiver);
 if(!slot||out!=*slot||word(receiver+4)!=root) return {};
 const auto child=word(out);
 if(!child||!*child||*child==root)return {};
 return Owner{receiver,root,*child,thread,generation};
}
template<class Word,class Resolve>
bool OwnsRenderedLeaf(Word word,Resolve resolve,const Owner& owner,
                      std::uint32_t leaf,std::uint64_t generation) noexcept {
 if(!owner.generation||generation!=owner.generation||!owner.ctor_thread||
    !owner.root||!owner.child||!leaf) return false;
 const auto slot=ResumeSlot(word,owner.receiver);
 // The constructor vector can resize between lookups, so use the fresh
 // allocation's first slot, not the output pointer from the constructor.
 if(!slot||word(*slot)!=owner.child||word(owner.receiver+4)!=owner.root) return false;
 const auto sender=resolve(owner.child), root=resolve(owner.root);
 if(!sender||!root||!*sender||!*root||*sender==*root)return false;
 bool saw_sender=false;
 std::array<std::uint32_t,20> visited{};
 auto p=leaf;
 for(unsigned i=0;i<visited.size()&&p;++i) {
  for(unsigned j=0;j<i;++j)if(visited[j]==p)return false;
  visited[i]=p;
  if(p==*sender)saw_sender=true;
  if(p==*root)return saw_sender;
  if(p>0xffffffd7)return false;
  const auto next=word(p+40);
  if(!next)return false;
  p=*next;
 }
 return false;
}
} // namespace pause_resume_qa
