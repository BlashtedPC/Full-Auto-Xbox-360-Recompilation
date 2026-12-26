#include "sdk_stock_read_evidence.h"
#include <rex/filesystem/file_system.h>
#include <rex/filesystem/file.h>
#include <rex/kernel/title_runtime.h>

namespace full_auto::progression_qa {
namespace {
using rex::kernel::GetProcessRuntime;
using rex::kernel::TitleRuntime;
std::optional<NativeSaveMountChoice> MatchCurrent(TitleRuntime& runtime,std::string_view path,
                                    const NativeFileCandidate& input) {
  const auto native=runtime.GetFileSystem().GetMounts();
  if(native.size()>128)return {};
  std::vector<StockMountSnapshot> entries;
  entries.reserve(native.size());
  for(const auto& entry:native)entries.push_back({entry.path,entry.source,
    entry.type==rex::filesystem::ProviderType::kHostDirectory&&!entry.provider,
    entry.vfs_overlays.empty()&&entry.vfs_write_overlay.empty()&&entry.null_paths.empty()});
  return SelectNativeSaveMount(path,entries,input.owned_save_root,
     {0x534507D5,input.effective_local_owner,input.original_local_identity,true,true,true,true});
}
bool Current(const NativeFileCandidate& input,TitleRuntime* runtime) {
  return runtime&&runtime==input.runtime&&runtime->IsRunning()&&runtime->GetTitleID()==0x534507D5&&
    input.effective_local_owner&&input.runtime_generation&&input.original_open_existing&&
    input.original_local_identity&&input.handle&&input.requested_bytes&&input.requested_bytes<=1024*1024;
}
bool SameOwner(const NativeFileCandidate& before,const NativeFileCandidate& after) {
  return before.runtime==after.runtime&&before.effective_local_owner==after.effective_local_owner&&
    before.runtime_generation==after.runtime_generation&&before.handle==after.handle&&
    before.requested_bytes==after.requested_bytes&&before.owned_save_root==after.owned_save_root;
}
}
std::optional<SdkStockReadEvidence> SdkStockReadEvidence::ObserveBefore(const NativeFileCandidate& requested) {
  auto* runtime=GetProcessRuntime();
  if(!Current(requested,runtime))return {};
  auto pin=runtime->GetObjectTable().Get<rex::kernel::FileObject>(requested.handle);
  if(!pin||pin->owner!=runtime||!pin->file||
     !rex::HasFlags(pin->file->GetAccess(),rex::filesystem::Access::kReadData)||
     pin->GetSize()!=requested.requested_bytes)return {};
  auto match=MatchCurrent(*runtime,pin->GetAbsolutePath(),requested);
  if(!match)return {};
  auto device=ReadPhysicalStockIdentity(match->source);
  if(!device||device->bytes!=requested.requested_bytes)return {};
  SdkStockReadEvidence res;
  res.owner_=requested;res.io_=pin->file.get();res.pin_=std::move(pin);
  res.mount_=std::move(match);res.before_=device;
  return res;
}
std::optional<PhysicalFileStamp> SdkStockReadEvidence::ConfirmAfter(const NativeFileCandidate& observed) {
  if(std::exchange(consumed_,true))return {};
  auto* runtime=GetProcessRuntime();
  if(!Current(observed,runtime)||!SameOwner(owner_,observed)||!before_||!mount_||!pin_)return {};
  auto next=runtime->GetObjectTable().Get<rex::kernel::FileObject>(observed.handle);
  if(!next||&*next!=&*pin_||next->owner!=runtime||next->file.get()!=io_||
     !rex::HasFlags(next->file->GetAccess(),rex::filesystem::Access::kReadData)||
     next->GetSize()!=observed.requested_bytes)return {};
  const auto live=MatchCurrent(*runtime,next->GetAbsolutePath(),observed);
  if(!live||*live!=*mount_)return {};
  const auto after=ReadPhysicalStockIdentity(live->source);
  if(!after||*after!=*before_)return {};
  return after;
}
}
