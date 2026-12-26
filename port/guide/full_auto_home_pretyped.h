#pragma once
#include <atomic>
#include <array>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string_view>
#include <type_traits>
#include "full_auto_pretyped_bind_wire.h"
#include "full_auto_home_glyph_origin.h"

namespace full_auto::home_pretyped {
using U=std::uint64_t;
inline U Now() noexcept {
 return std::chrono::duration_cast<std::chrono::microseconds>(
   std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline bool Enabled() noexcept {return full_auto::home_glyph::Session()!=0;}
struct Scope {
 std::uint32_t size{},abi{},roles{},reserved{};
 U serial{},title{},window{},native_gen{},home_epoch{},binding{},intent_revision{},
   root_serial{},gate_us{},intent_us{},leaf_us{},native_revision{},input_revision{};
};
static_assert(sizeof(Scope)==120&&std::is_trivially_copyable_v<Scope>);
struct Native {std::uint32_t receiver{},handle{},object{},outer{};U gen{},root_serial{},gate_us{},revision{};};
struct Input {U title{},window{},bind{},edge{},updated{},revision{};};
// Only the actual successful outer lookup from the same constructor's guest
// thread may donate its already resolved scene object to the current stamp.
struct OuterPending {std::uint32_t receiver{},handle{},object{};U begin{};};
inline thread_local OuterPending outer_pending{};
inline Native native{};
inline Input input{};

inline std::mutex mutex;
inline std::atomic_uint64_t native_revision{1},input_revision{1},gate_generation{},ctor_generation{},ctor_expire{};
inline U ctor_us{}, typed_pending_us{}, handoff_us{}; // protected by mutex; exact native-to-UI handoff
inline constexpr U kHandoffDrainUs=150000,kAwaitTypedUiUs=150000;
// Only previously authored and already exactly identified packet stamps may
// drain after the first exact typed UI publication. Never authorize a new draw after it.
inline bool PretypedLifetimeAllows(U authored,U now) noexcept {
 const auto expires=ctor_expire.load(std::memory_order_acquire);
 return expires && now<=expires &&
        (!handoff_us || (authored && authored<=handoff_us && now>=handoff_us && now-handoff_us<=kHandoffDrainUs));
}
inline bool ClaimedLifetimeAllows(U now) noexcept {
 const auto expires=ctor_expire.load(std::memory_order_acquire);
 return expires && now<=expires && (!handoff_us || (now>=handoff_us && now-handoff_us<=kHandoffDrainUs));
}
// If typed Home stops being current, immediately withdraw the short drain.
inline void WithdrawTypedGate() noexcept {
 if(gate_generation.exchange(0,std::memory_order_acq_rel)) {
   ctor_generation.store(0,std::memory_order_release);
   ctor_expire.store(0,std::memory_order_release);
 }
}
struct PendingPacket {Scope scope{};std::uint32_t physical{},viz{},initiator{};U emitted{};bool used{},ambiguous{};};
inline std::array<PendingPacket,128> pending_packets{};
inline std::array<std::atomic_uint32_t,128> packet_addresses{};
inline std::array<std::atomic_uint64_t,128> packet_expirations{};
inline U label_revision{},label_binding{};
inline std::array<std::array<char,28>,2> labels{};
inline std::array<std::uint32_t,2> label_lengths{};
inline U serial{};

inline U Next() noexcept {return serial==UINT64_MAX?0:++serial;}
inline bool BindEnabled() noexcept {return Enabled();}
inline bool Active() noexcept {return Enabled()&&ctor_generation.load(std::memory_order_acquire)!=0&&Now()<=ctor_expire.load(std::memory_order_acquire);}
inline void Labels(U binding,std::string_view accept,std::string_view settings) noexcept try {
 if(!BindEnabled()||!binding)return;
 std::unique_lock lock(mutex,std::try_to_lock);if(!lock.owns_lock()||input.bind!=binding)return;
 labels={};label_lengths={};label_revision=input.revision;label_binding=binding;
 const std::array<std::string_view,2> src{accept,settings};
 for(unsigned i=0;i<2;++i){auto label=src[i];if(label.empty()||label.size()>=labels[i].size())continue;
  bool ok=true;for(char c:label)ok&=(c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c==' '||c=='/'||c=='-'||c=='+';
  if(!ok)continue;for(unsigned k=0;k<label.size();++k)labels[i][k]=label[k];label_lengths[i]=static_cast<std::uint32_t>(label.size());}
}catch(...){}
inline bool Recent(U now,U since,U age) noexcept {return since&&now>=since&&now-since<=age;}
// The emission witness is local to the authentic guest leaf call's
// dynamic stack. A nested draw cannot inherit its parent's certification.
struct DrawScope;
inline thread_local DrawScope* current_draw_scope{};
struct DrawScope {
 const void* context{};
 std::uint32_t leaf{};
 Scope stamp{};
 DrawScope* previous{};
 explicit DrawScope(const void* c,std::uint32_t p) noexcept {
   if(Enabled()){context=c;leaf=p;previous=current_draw_scope;current_draw_scope=this;}
 }
 ~DrawScope(){if(context)current_draw_scope=previous;}
 DrawScope(const DrawScope&)=delete;
 DrawScope& operator=(const DrawScope&)=delete;
};
// Common camera wrapper: report the actual callsite, not assumed material path.
struct ProjectionScope;
inline thread_local ProjectionScope* projection_scope{};
struct ProjectionScope {
 std::uint32_t leaf{},caller{},resolved{};ProjectionScope* previous{};bool active{};
 ProjectionScope(std::uint32_t l,std::uint32_t c) noexcept {
  if(Enabled()){active=true;leaf=l;caller=c;previous=projection_scope;projection_scope=this;}
 }
 ~ProjectionScope(){if(active)projection_scope=previous;}
};

struct B798Scope;
inline thread_local B798Scope* active_b798{};
struct B798Scope {
 DrawScope draw;
 B798Scope* previous{};
 bool material{},engaged{};
 explicit B798Scope(const void* context) noexcept:draw(context,0) {
   if(Enabled()){engaged=true;previous=active_b798;active_b798=this;}
 }
 ~B798Scope(){if(engaged)active_b798=previous;}
};
inline void ResolveProjectionLeaf(const void* context,std::uint32_t leaf) noexcept {
 auto* p=projection_scope;auto* b=active_b798;
 if(!Enabled()||!p||p->caller!=0x8239B7F4u||!b||!leaf||
     current_draw_scope!=&b->draw||b->draw.context!=context||b->draw.leaf)return;
 // r3 is the actual class lookup's successful result, not camera wrapper r4.
 p->resolved=leaf;b->draw.leaf=leaf;
}
struct B798MaterialScope {
 B798Scope* owner{};
 bool previous{};
 explicit B798MaterialScope(const void* context) noexcept {
  auto* b=active_b798;
  if(b&&current_draw_scope==&b->draw&&b->draw.context==context&&b->draw.leaf){
   owner=b;previous=b->material;b->material=true;
  }
 }
 ~B798MaterialScope(){if(owner)owner->material=previous;}
};

inline bool CurrentEmissionScope(const void* context) noexcept {
 const auto* d=current_draw_scope;
 if(!Enabled()||!d||d->context!=context||!d->stamp.serial)return false;
 const auto& s=d->stamp;
 return s.native_revision==native_revision.load(std::memory_order_acquire)&&
        s.input_revision==input_revision.load(std::memory_order_acquire)&&
        s.root_serial==(s.reserved==1?ctor_generation.load(std::memory_order_acquire):gate_generation.load(std::memory_order_acquire))&&
        Recent(Now(),s.leaf_us,50000);
}
inline void ExactDirectPacket(const void* context,std::uint32_t caller,
  std::uint32_t address,std::uint32_t viz,std::uint32_t initiator) noexcept try {
 // One-use packet receipt: known SDK physical 64KiB window only.
 // Invalidate same physical occurrence if direct packet writer overwrites it.
 if(BindEnabled()&&ctor_generation.load(std::memory_order_acquire)&&address>=0xA0000000u&&address<=0xBFFFFFF3u&&!(address&3u)){
   const auto physical=address-0xA0000000u;const auto now=Now();
   const auto* active=active_b798;
   const bool author=active&&active->material&&current_draw_scope==&active->draw&&CurrentEmissionScope(context)&&
        current_draw_scope->stamp.reserved==1&&caller==0x82330CE8u&&viz==0&&initiator==0x00060084u;
   bool watched=false;for(unsigned i=0;i<packet_addresses.size();++i)
     if(packet_addresses[i].load(std::memory_order_acquire)==physical+1u&&packet_expirations[i].load(std::memory_order_acquire)>=now)watched=true;
   if(author||watched){std::unique_lock lock(mutex,std::try_to_lock);
   if(lock.owns_lock()){
     for(unsigned i=0;i<pending_packets.size();++i){auto& q=pending_packets[i];
       if(!q.scope.serial)continue;
       if(q.used||!Recent(now,q.emitted,150000)){
         // A previous consumed occurrence cannot poison a newly authored ring slot.
         q={};packet_addresses[i].store(0,std::memory_order_release);packet_expirations[i].store(0,std::memory_order_release);continue;
       }
       if(q.physical==physical)q.ambiguous=true;
     }
     if(author&&CurrentEmissionScope(context)){
       auto* slot=static_cast<PendingPacket*>(nullptr);bool collision=false;
       for(auto& q:pending_packets){if(q.scope.serial&&q.physical==physical&&Recent(now,q.emitted,150000))collision=true;
        if(!slot&&(!q.scope.serial||!Recent(now,q.emitted,150000)))slot=&q;}
       if(slot&&!collision){*slot={current_draw_scope->stamp,physical,viz,initiator,now,false,false};
         const auto i=slot-pending_packets.data();packet_expirations[i].store(now+150000,std::memory_order_release);
         packet_addresses[i].store(physical+1u,std::memory_order_release);}
     }
   }else if(watched)ctor_generation.store(0,std::memory_order_release); // fail closed on missed reuse observation
   }
 }
}catch(...){}
// Invalidate without waiting; an unsuccessful lock must not keep a prior lease.
inline void InvalidateNative() noexcept {
 native_revision.fetch_add(1,std::memory_order_acq_rel);
 gate_generation.store(0,std::memory_order_release);
 ctor_generation.store(0,std::memory_order_release);
 ctor_expire.store(0,std::memory_order_release);
}
inline void WithdrawInput() noexcept {InvalidateNative();input_revision.fetch_add(1,std::memory_order_acq_rel);}
inline void OuterBegin(std::uint32_t receiver,std::uint32_t handle) noexcept {
 if(Enabled())outer_pending={receiver,handle,0,Now()};
}
inline void OuterResolved(std::uint32_t handle,std::uint32_t object) noexcept {
 if(Enabled()&&handle&&object&&outer_pending.handle==handle&&
    Recent(Now(),outer_pending.begin,250000))outer_pending.object=object;
}
inline void Ctor(std::uint32_t receiver,std::uint32_t root,std::uint32_t scene_handle,U gen) noexcept try {
 if(!Enabled()||!receiver||!root||!gen)return;
 const auto pending=outer_pending;outer_pending={};
 const bool outer=pending.receiver==receiver&&pending.handle==scene_handle&&
     pending.object&&Recent(Now(),pending.begin,250000);
 InvalidateNative();
 std::unique_lock lock(mutex,std::try_to_lock);
 if(!lock.owns_lock())return;
 const auto id=Next();if(!id)return;
 native={receiver,root,0,outer?pending.object:0,gen,id,0,native_revision.load(std::memory_order_acquire)};
 typed_pending_us=handoff_us=0;ctor_us=Now();if(BindEnabled()&&outer){ctor_expire.store(ctor_us+2500000,std::memory_order_release);ctor_generation.store(id,std::memory_order_release);}
}catch(...){}
inline void Resolve(std::uint32_t handle,std::uint32_t object,
                    std::uint32_t receiver,U gen) noexcept try {
 if(!Enabled()||!handle||!object)return;
 std::unique_lock lock(mutex,std::try_to_lock);
 if(!lock.owns_lock()||handle!=native.handle||receiver!=native.receiver||gen!=native.gen||
    native.revision!=native_revision.load(std::memory_order_acquire))return;
 if(native.object&&native.object!=object){
   InvalidateNative();return;
 }
 if(!native.object){
   native.object=object;
 }
}catch(...){}
inline void Tick(bool home,std::uint32_t receiver,U gen) noexcept try {
 if(!Enabled())return;
 if(!home){WithdrawTypedGate();return;}
 std::unique_lock lock(mutex,std::try_to_lock);
 if(!lock.owns_lock()){WithdrawTypedGate();return;}
 if(native.receiver!=receiver||native.gen!=gen||
    native.revision!=native_revision.load(std::memory_order_acquire)){
    WithdrawTypedGate();return;
 }
 const auto now=Now();
 if(!native.gate_us && ctor_generation.load(std::memory_order_acquire)==native.root_serial){
   // Native Home is now exact, but the UI's typed selection can arrive
   // a draw later. Bound this to the original constructor, at most
   // 150ms awaiting actual published UI scope plus the existing drain.
   typed_pending_us=now;
   const auto until=ctor_expire.load(std::memory_order_acquire);
   const auto stop=now+kAwaitTypedUiUs+kHandoffDrainUs;
   if(until>stop)ctor_expire.store(stop,std::memory_order_release);
 }
 native.gate_us=now;
 if(!ClaimedLifetimeAllows(now)){
   ctor_generation.store(0,std::memory_order_release);
   ctor_expire.store(0,std::memory_order_release);
 }
 gate_generation.store(native.root_serial,std::memory_order_release);
}catch(...){}
inline void TypedUiPublished(U title,U hwnd,U bind,U native_gen) noexcept try {
 if(!BindEnabled()||!title||!hwnd||!bind||!native_gen)return;
 std::unique_lock lock(mutex,std::try_to_lock);if(!lock.owns_lock())return;
 const auto now=Now();
 if(handoff_us||!typed_pending_us||!ClaimedLifetimeAllows(now)||
    native.gen!=native_gen||native.revision!=native_revision.load(std::memory_order_acquire)||
    native.root_serial!=ctor_generation.load(std::memory_order_acquire)||
    native.root_serial!=gate_generation.load(std::memory_order_acquire)||!Recent(now,native.gate_us,100000)||
    input.title!=title||input.window!=hwnd||input.bind!=bind||
    input.revision!=input_revision.load(std::memory_order_acquire)||!Recent(now,input.updated,120000))return;
 handoff_us=now; // no new exact stamps after actual typed UI publication
 const auto until=ctor_expire.load(std::memory_order_acquire);
 const auto drain=now+kHandoffDrainUs;
 if(until>drain)ctor_expire.store(drain,std::memory_order_release);
}catch(...){}
// Only while holding mutex, after exact owner/ancestry/intent predicates.
// Mask 127 adds only an already observed matching native tick.
inline bool AllowPretypedLeaf(unsigned mask,U now) noexcept {
 if(handoff_us||!ClaimedLifetimeAllows(now))return false;
 if(mask==123)return !native.gate_us&&!typed_pending_us;
 return mask==127&&typed_pending_us&&Recent(now,typed_pending_us,kAwaitTypedUiUs)&&
   gate_generation.load(std::memory_order_acquire)==native.root_serial;
}
inline void Intent(bool selected,bool genuine_edge,U title,U hwnd,U bind) noexcept try {
 if(!Enabled())return;
 if(!selected||!title||!hwnd||!bind){
   input_revision.fetch_add(1,std::memory_order_acq_rel);
   return;
 }
 std::unique_lock lock(mutex,std::try_to_lock);
 if(!lock.owns_lock())return;
 const auto now=Now();
 auto rev=input_revision.load(std::memory_order_acquire);
 if(input.title!=title||input.window!=hwnd||input.bind!=bind||input.revision!=rev||
    (input.updated&&!Recent(now,input.updated,120000))){
   rev=input_revision.fetch_add(1,std::memory_order_acq_rel)+1;
   input={title,hwnd,bind,0,0,rev};
 }
 if(genuine_edge){
   rev=input_revision.fetch_add(1,std::memory_order_acq_rel)+1;
   input.revision=rev;input.edge=now;
 }
 input.updated=now;
}catch(...){}
inline void Leaf(std::uint32_t leaf,std::uint32_t role,std::uint32_t receiver,
                 const std::array<std::uint32_t,12>& parents,U gen,U epoch,
                 bool same_title,bool visible,bool stock_shape,bool exact_image) noexcept try {
 if(!Enabled()||(role!=1&&role!=8))return;
 const auto now=Now();
 std::unique_lock lock(mutex,std::try_to_lock);if(!lock.owns_lock())return;
 const auto nr=native_revision.load(std::memory_order_acquire);
 const auto ir=input_revision.load(std::memory_order_acquire);
 const bool owner=receiver&&receiver==native.receiver&&gen&&gen==native.gen&&native.revision==nr;
 unsigned inner_depth=0,outer_depth=0;
 for(unsigned i=3;i<parents.size()&&parents[i];++i){
   if(parents[i]==native.object)inner_depth=i;
   if(parents[i]==native.outer)outer_depth=i;
 }
 const unsigned ancestor_depth=inner_depth?inner_depth:outer_depth;
 const bool root_exact=ancestor_depth!=0;
 const bool tick=owner&&gate_generation.load(std::memory_order_acquire)==native.root_serial&&
     Recent(now,native.gate_us,100000);
 const bool intent=input.revision==ir&&input.title&&input.window&&input.bind&&
     input.edge&&input.edge<=now&&Recent(now,input.updated,120000);
 const unsigned mask=unsigned(owner)|(unsigned(root_exact)<<1)|(unsigned(tick)<<2)|
      (unsigned(intent)<<3)|(unsigned(visible)<<4)|(unsigned(stock_shape)<<5)|
      (unsigned(same_title&&epoch)<<6);
 const bool pretyped=BindEnabled()&&AllowPretypedLeaf(mask,now)&&exact_image&&outer_depth&&native.object&&native.outer&&
      ctor_generation.load(std::memory_order_acquire)==native.root_serial&&Recent(now,ctor_us,2500000)&&
      active_b798&&current_draw_scope==&active_b798->draw&&current_draw_scope->leaf==leaf&&projection_scope&&projection_scope->resolved==leaf&&projection_scope->caller==0x8239B7F4u;
 if(!pretyped)return;
 const auto token=Next();if(!token)return;
 current_draw_scope->stamp={sizeof(Scope),1u,role,1u,token,input.title,input.window,gen,epoch,input.bind,
      ir,native.root_serial,ctor_us,input.edge,now,nr,ir};
}catch(...){}
// Independent proof-only sidecar, keyed by exact current token. Does not alter
// PendingPacket layout or actual r5b Claim, and cannot poison the binding.
struct PublicationProof {U token{};full_auto_pretyped_bind::Publication pub{};bool checked{},ambiguous{};};
inline std::array<PublicationProof,128> publication_sidecar{};
inline unsigned SealPublication(const full_auto_pretyped_bind::Publication& pub) noexcept try {
 if(!BindEnabled()||!ctor_generation.load(std::memory_order_acquire)||pub.size!=sizeof(pub)||pub.abi!=1||!pub.generation||!pub.serial||!pub.ib_size||pub.ib_size<12||
     pub.ib_base>0x1FFFFFFFu||pub.ib_size>0x20000000u-pub.ib_base||pub.primary_offset>=pub.ring_size||pub.primary_offset%4||pub.ring_size<4||(pub.ring_size&3u)||(pub.ib_size&3u)||
     pub.absolute_dword%(pub.ring_size/4)!=pub.primary_offset/4)return 0;
 std::unique_lock lock(mutex,std::try_to_lock);if(!lock.owns_lock())return 0;
 const auto now=Now();unsigned sealed=0;
 for(auto& e:pending_packets){
  if(!e.scope.serial||e.used||e.ambiguous||!Recent(now,e.emitted,150000)||!PretypedLifetimeAllows(e.scope.leaf_us,now)||e.scope.root_serial!=ctor_generation.load(std::memory_order_acquire)||
    e.physical<pub.ib_base||e.physical-pub.ib_base>pub.ib_size-12)continue;
  auto& side=publication_sidecar[&e-pending_packets.data()];
  if(side.token!=e.scope.serial)side={};
  if(side.pub.generation){side.ambiguous=true;continue;}
  side.token=e.scope.serial;side.pub=pub;++sealed;
 }
 return sealed;
}catch(...){return 0;}
inline bool GrantCurrent(const full_auto_pretyped_bind::Grant& g) noexcept {
 if(!BindEnabled()||!g.token||g.root!=ctor_generation.load(std::memory_order_acquire)||
    g.intent!=input_revision.load(std::memory_order_acquire)||g.native_revision!=native_revision.load(std::memory_order_acquire))return false;
 std::unique_lock lock(mutex,std::try_to_lock);if(!lock.owns_lock())return false;
 return g.title==input.title&&g.window==input.window&&g.bindings==input.bind&&g.intent==input.revision&&
     g.root==native.root_serial&&ClaimedLifetimeAllows(Now())&&Recent(Now(),input.updated,120000)&&Recent(Now(),ctor_us,2500000)&&
     label_revision==g.intent&&label_binding==g.bindings;
}
inline bool Claim(const full_auto_pretyped_bind::Publication& pub,const full_auto_pretyped_bind::Request& q,full_auto_pretyped_bind::Grant& g) noexcept try {
 if(!BindEnabled()||q.size!=sizeof(q)||q.abi!=1||(q.role!=1&&q.role!=8)||q.header!=0xC0012201u||q.viz||q.initiator!=0x00060084u||
    q.depth!=2||!q.occurrence||!q.invocation||!q.parent_packet||!q.window||q.offset>q.ib_size||q.ib_size-q.offset<12||
    q.ib_base>0x1FFFFFFFu||q.offset>0x1FFFFFFFu-q.ib_base||q.physical!=q.ib_base+q.offset)return false;
 std::unique_lock lock(mutex,std::try_to_lock);if(!lock.owns_lock())return false;
 const auto now=Now();PendingPacket* candidate=nullptr;
 for(auto& e:pending_packets)if(e.scope.serial&&!e.used&&e.physical==q.physical&&Recent(now,e.emitted,150000)){
  if(candidate||e.ambiguous)return false;candidate=&e;}
 if(!candidate||candidate->scope.roles!=q.role||candidate->viz!=q.viz||candidate->initiator!=q.initiator||q.ib_base!=pub.ib_base||q.ib_size!=pub.ib_size)return false;
 auto& publication=publication_sidecar[candidate-pending_packets.data()];
 if(publication.token!=candidate->scope.serial||publication.checked||publication.ambiguous||publication.pub!=pub||!pub.generation)return false;
 const auto& s=candidate->scope;const unsigned i=q.role==1?0u:1u;
 if(s.reserved!=1||s.window!=q.window||s.root_serial!=ctor_generation.load(std::memory_order_acquire)||s.root_serial!=native.root_serial||
     s.native_revision!=native_revision.load(std::memory_order_acquire)||s.input_revision!=input_revision.load(std::memory_order_acquire)||
     s.title!=input.title||s.binding!=input.bind||s.input_revision!=input.revision||!PretypedLifetimeAllows(s.leaf_us,now)||
     !Recent(now,input.updated,120000)||!Recent(now,ctor_us,2500000)||label_revision!=s.input_revision||label_binding!=s.binding||!label_lengths[i])return false;
 publication.checked=true;candidate->used=true;
 const auto i_slot=candidate-pending_packets.data();packet_addresses[i_slot].store(0,std::memory_order_release);packet_expirations[i_slot].store(0,std::memory_order_release);
 g={sizeof(g),1u,q.role,label_lengths[i],s.serial,s.root_serial,s.title,s.window,s.binding,s.input_revision,s.native_revision,q.occurrence,labels[i]};
 return true;
}catch(...){return false;}
}
