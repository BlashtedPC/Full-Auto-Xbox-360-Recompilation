#pragma once
#include "full_auto_pretyped_draw.h"
#include "full_auto_pretyped_bind_wire.h"
#include <mutex>
#include <atomic>
namespace full_auto_pretyped_publication {
using W=std::uint32_t;using U=std::uint64_t;using Pub=full_auto_pretyped_bind::Publication;
inline bool Enabled() noexcept {return full_auto_pretyped_draw::Enabled();}
struct Row {Pub pub{};bool consumed{};};
struct Tracker {std::mutex mutex;const void* owner{};W base{},words{};U generation{},serial{},write{},read{},freed{};bool valid{};std::array<Row,128> rows{};};
inline Tracker tracker;
inline thread_local bool primary_valid{};
inline thread_local U primary_absolute{};
inline thread_local W primary_index{},primary_words{};
inline thread_local Pub active_ib{};
inline void Reset(const void* owner,W base,W bytes,W initial_wptr) noexcept try {
 if(!Enabled())return;auto& t=tracker;std::lock_guard lock(t.mutex);
 t.owner=owner;t.base=base&0x1FFFFFFFu;t.words=bytes/4;t.write=t.read=t.freed=0;t.rows={};
 t.valid=owner&&!(bytes&3u)&&t.words&&!(t.words&(t.words-1))&&bytes<=0x20000000u-t.base&&t.generation!=UINT64_MAX;
 if(t.valid){
   ++t.generation;
   // Worker explicitly reset actual read cursor to zero. Account for any
   // already visible native WPTR as unsealed history only. Never infer a
   // publication or IB header not actually seen at UpdateWritePointer.
   if(initial_wptr<t.words)t.write=initial_wptr;
   else if(initial_wptr!=0xBAADF00Du)t.valid=false;
 }
 
}catch(...){}
// Retry a lost proof epoch only after the real worker cursor and actual
// atomic WPTR agree at a drained ring. Empty sidecar; future actual
// publications only. If a CPU publication races the snapshot, next actual
// consumed span will not match and proof fails closed again.
template<class ReadAtomic> void RebaseIfDrained(const void* owner,W worker_read,ReadAtomic read_atomic) noexcept try {
 if(!Enabled())return;auto& t=tracker;std::lock_guard lock(t.mutex);
 if(t.valid||owner!=t.owner||!t.words||worker_read>=t.words||t.generation==UINT64_MAX)return;
 const W wptr=read_atomic();if(wptr!=worker_read)return;
 t.write=t.read=t.freed=worker_read;t.rows={};++t.generation;t.valid=true;
 
}catch(...){}
inline full_auto_pretyped_bind::SealFn SealExport() noexcept {static const auto fn=reinterpret_cast<full_auto_pretyped_bind::SealFn>(GetProcAddress(GetModuleHandleW(nullptr),"FullAutoPretypedPublicationSealV1"));return fn;}
// Called before native CP_RB_WPTR publication. Uses independently synchronized
// ring state initialized on the worker (never races raw CommandProcessor members).
// Never changes ring memory or scheduling. A malformed/oversized span is unsealed.
template<class Map> void Publish(const void* owner,W index,Map map) noexcept try {
 if(!Enabled())return;auto& t=tracker;std::lock_guard lock(t.mutex);
 if(!t.valid||owner!=t.owner){return;}
 
 if(index==0xBAADF00Du){t.valid=false;return;}
 if(index>=t.words||t.write<t.freed||t.write-t.freed>=t.words){t.valid=false;return;}
 const W mask=t.words-1,old=static_cast<W>(t.write)&mask,delta=(index-old)&mask;
 if(!delta)return;
 if(t.write>UINT64_MAX-delta||delta>=t.words-(t.write-t.freed)||t.serial==UINT64_MAX){t.valid=false;return;}
 const U start=t.write;const U serial=++t.serial;t.write+=delta;
 if(!full_auto_pretyped_draw::Active()||delta>4096||!SealExport()){return;}
 const auto* ptr=map(t.base,t.words*4);if(!ptr){return;}
 auto word=[&](W i){const auto* b=ptr+4*((old+i)&mask);return W(b[0])<<24|W(b[1])<<16|W(b[2])<<8|W(b[3]);};
 // First validate the complete span so partial malformed publications donate no rows.
 auto span=[&](W i,W h)->W{if(h==0)return 1;switch(h>>30){case 0:case 3:return 2+((h>>16)&0x3FFFu);case 1:return 3;default:return 1;}};
 for(W i=0;i<delta;){const W head=word(i),n=span(i,head);if(n>delta-i){return;}i+=n;}
 for(W i=0;i<delta;){const W head=word(i),n=span(i,head),op=(head>>8)&0x7Fu;
  if((head>>30)==3&&n==3&&!(head&1u)&&(op==0x3Fu||op==0x37u)){
   const W address=word(i+1)&0x1FFFFFFFu,len=word(i+2);
   if(len&&!(len&~0xFFFFFu)&&!(address&3u)&&len<=(0x20000000u-address)/4){
    Pub pub{sizeof(Pub),1,t.base,t.words*4,((old+i)&mask)*4,address,len*4,0,t.generation,serial,start+i};
    // Reserve a row before app seal. Never overwrite a live unconsumed span.
    Row* row=nullptr;for(auto& v:t.rows)if(!v.pub.generation||v.consumed||v.pub.absolute_dword<t.freed){row=&v;break;}
    
    const unsigned sealed=row?SealExport()(&pub):0;
    
    if(row&&sealed){*row={pub,false};}
   }
  }i+=n;
 }
}catch(...){}
inline void BeginPrimary(const void* owner,W read,W write) noexcept try {
 primary_valid=false;if(!Enabled())return;auto& t=tracker;std::lock_guard lock(t.mutex);
 if(!t.valid||owner!=t.owner||read>=t.words||write>=t.words||((t.read)&(t.words-1))!=read){return;}
 const W delta=(write-read)&(t.words-1);if(t.read>UINT64_MAX-delta||t.read+delta>t.write){return;}
 primary_absolute=t.read;primary_index=read;primary_words=t.words;primary_valid=true;
}catch(...){}
inline void ReadProgress(const void* owner,W index) noexcept try {
 if(!Enabled())return;
 auto& t=tracker;std::lock_guard lock(t.mutex);
 if(!t.valid||owner!=t.owner||index>=t.words)return;
 const W old=static_cast<W>(t.freed)&(t.words-1),delta=(index-old)&(t.words-1);
 if(t.freed>UINT64_MAX-delta||t.freed+delta>t.write){t.valid=false;return;}
 t.freed+=delta;
}catch(...){}
inline void EndPrimary(const void* owner,W read,W write,bool success) noexcept try {
 if(!Enabled())return;auto& t=tracker;std::lock_guard lock(t.mutex);
 if(!primary_valid||!success||owner!=t.owner||!t.valid){if(owner==t.owner)t.valid=false;primary_valid=false;return;}
 const W delta=(write-read)&(t.words-1);t.read=primary_absolute+delta;if(t.read>t.freed)t.freed=t.read;primary_valid=false;
}catch(...){}
struct IndirectScope {Pub previous{};
 IndirectScope(const void* owner,W base,W bytes) noexcept try {
  previous=active_ib;active_ib={};if(!Enabled())return;
  if(!primary_valid){auto& t=tracker;std::lock_guard lock(t.mutex);return;}
  const auto& q=full_auto_pretyped_draw::current;
  if(q.depth!=1||!q.occurrence||(q.offset&3u)||q.offset/4>=primary_words)return;
  const U absolute=primary_absolute+((q.offset/4-primary_index)&(primary_words-1));
  auto& t=tracker;std::lock_guard lock(t.mutex);if(!t.valid||owner!=t.owner)return;
  Row* row=nullptr;for(auto& v:t.rows)if(v.pub.generation==t.generation&&v.pub.absolute_dword==absolute){if(row||v.consumed)return;row=&v;}
  if(!row||row->pub.primary_offset!=q.offset||row->pub.ib_base!=(base&0x1FFFFFFFu)||row->pub.ib_size!=bytes){return;}
  row->consumed=true;active_ib=row->pub;
 }catch(...){}
 ~IndirectScope(){active_ib=previous;}
};
inline Pub Read() noexcept {return active_ib;}
}
