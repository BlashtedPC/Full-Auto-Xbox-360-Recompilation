#pragma once
#include "native_mount_choice.h"
#include <memory>
#include <rex/kernel/object/file_object.h>
#include <rex/kernel/object/object_table.h>

namespace rex::filesystem {class IFile;}
namespace full_auto::progression_qa {
struct NativeFileCandidate {
    const rex::kernel::TitleRuntime* runtime{};
    std::uint64_t effective_local_owner{},runtime_generation{};
    std::uint32_t handle{},requested_bytes{};
    bool original_open_existing{},original_local_identity{};
    std::filesystem::path owned_save_root;
};
class SdkStockReadEvidence {
 public:
  // Called in the original native read lane, leaving the SDK/guest operation
  // unmodified. The runtime supplies the effective current local owner and
  // never resolves this around an online RexLiveless identity.
  static std::optional<SdkStockReadEvidence> ObserveBefore(const NativeFileCandidate& input);
  SdkStockReadEvidence(const SdkStockReadEvidence&)=delete;
  SdkStockReadEvidence& operator=(const SdkStockReadEvidence&)=delete;
  SdkStockReadEvidence(SdkStockReadEvidence&&)=default;
  SdkStockReadEvidence& operator=(SdkStockReadEvidence&&)=default;
  std::optional<PhysicalFileStamp> ConfirmAfter(const NativeFileCandidate& actual);
 private:
  SdkStockReadEvidence()=default;
  NativeFileCandidate owner_;
  rex::kernel::Pinned<rex::kernel::FileObject> pin_;
  const rex::filesystem::IFile* io_{};
  std::optional<NativeSaveMountChoice> mount_;
  std::optional<PhysicalFileStamp> before_;
  bool consumed_{};
};
}
