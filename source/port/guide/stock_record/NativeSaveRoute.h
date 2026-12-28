#pragma once
#include <cstdint>
#include <optional>
#include <utility>

namespace full_auto::progression_qa {
// Read-only instrumentation contract; no authority provider, memory reads or persistence here.
// Runtime must supply stable identities, not recycled guest addresses or caller XUID arguments.
class NativeSaveRoute {
public:
 static constexpr std::uint32_t kTitle=0x534507D5, kParsed=0x8212BD00;
 struct Scope {
   std::uint64_t signed_account{}, sign_in_epoch{}, runtime_epoch{};
   bool operator==(const Scope&) const=default;
   bool Valid() const { return signed_account && sign_in_epoch && runtime_epoch; }
 };
 struct Mount {
   std::uint64_t effective_owner{}, device{}, generation{};
   std::uint32_t title{};
   bool owned_content{}, open_existing_succeeded{};
 };
 struct File {
   std::uint64_t device{}, generation{}, object{}, object_epoch{};
   bool exact_leaf{}, read_access{};
   bool operator==(const File&) const=default;
 };
 struct Read {
   File file;
   std::uint64_t token{};
   std::uint32_t buffer{}, requested{}, transferred{};
   bool complete{}, start_at_zero{};
 };
 struct Record {
   std::uint32_t address{}, index{};
   std::uint64_t collection_epoch{};
   bool operator==(const Record&) const=default;
 };
 struct Evidence {
   std::uint64_t mount_generation{}, object_epoch{}, collection_epoch{};
 };
 class SelectedLease {
   friend class NativeSaveRoute;
   Scope scope_{};
   Read read_{};
   Record record_{};
   Evidence facts_{};
   bool armed_{true};
   SelectedLease(Scope scope,Read read,Record record,Evidence facts)
       :scope_(scope),read_(read),record_(record),facts_(facts){}
  public:
   SelectedLease(const SelectedLease&)=delete;
   SelectedLease& operator=(const SelectedLease&)=delete;
   SelectedLease(SelectedLease&& a)noexcept
       :scope_(a.scope_),read_(a.read_),record_(a.record_),facts_(a.facts_),
        armed_(std::exchange(a.armed_,false)){}
   const Evidence& Summary()const{return facts_;}
   // The caller must retrieve immutable bytes from the same observed native
   // read, not another file through a path or a guest-supplied owner string.
   std::optional<std::uint32_t> Consume(Scope now,File file,std::uint64_t token,
         std::uint32_t buffer,std::uint32_t bytes,Record active) {
     if(!std::exchange(armed_,false)||now!=scope_||file!=read_.file||
        token!=read_.token||buffer!=read_.buffer||bytes!=read_.transferred||
        active!=record_)return {};
     return record_.index;
   }
 };
 bool Begin(Scope s, Mount m) {
   Reset();
   if (!s.Valid() || m.effective_owner!=s.signed_account || !m.device ||
       !m.generation || m.title!=kTitle || !m.owned_content || !m.open_existing_succeeded)
     return false;
   owner_=s; mount_=m; return true;
 }
 bool Open(Scope s, File f) {
   if (!Same(s) || file_ || f.device!=mount_->device || f.generation!=mount_->generation ||
       !f.object || !f.object_epoch || !f.exact_leaf || !f.read_access) return Fail();
   file_=f; return true;
 }
 bool ReadDone(Scope s, Read r) {
   if (!Same(s) || !file_ || read_ || r.file!=*file_ || !r.token || !r.buffer ||
       !r.requested || (std::uint64_t{r.buffer}+r.requested)>0x100000000ULL ||
       r.requested!=r.transferred || !r.complete || !r.start_at_zero) return Fail();
   read_=r; return true;
 }
 bool Parsed(Scope s, std::uint32_t site, std::uint64_t token, std::uint32_t parser_buffer,
             bool successful_io_and_parse, Record emitted) {
   if (!Same(s) || !read_ || parsed_ || site!=kParsed || token!=read_->token ||
       parser_buffer!=read_->buffer || !successful_io_and_parse ||
       !emitted.address || !emitted.collection_epoch) return Fail();
   parsed_=emitted; return true;
 }
 std::optional<SelectedLease> TakeSelected(Scope s,Record selected) {
   if (!Same(s)||!read_||!file_||!parsed_||*parsed_!=selected){
     Reset();
     return {};
   }
   SelectedLease out{s,*read_,selected,
                     {mount_->generation,file_->object_epoch,selected.collection_epoch}};
   Reset();
   return std::optional<SelectedLease>(std::move(out));
 }
 std::optional<Evidence> Selected(Scope s, Record selected) {
   if(auto exact=TakeSelected(s,selected))return exact->Summary();
   return {};
 }
 void Reset() { owner_={}; mount_.reset(); file_.reset(); read_.reset(); parsed_.reset(); }
private:
 bool Same(Scope s) const { return mount_ && s.Valid() && owner_==s; }
 bool Fail() { Reset(); return false; }
 Scope owner_{};
 std::optional<Mount> mount_;
 std::optional<File> file_;
 std::optional<Read> read_;
 std::optional<Record> parsed_;
};
}
