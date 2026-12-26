#include "guest_enumerator.h"

#include <rex/kernel/object/object_table.h>

#include "guest.h"
#include "guest_bridge.h"

uint32_t full_auto::AddGuestEnumerator(std::unique_ptr<GuestEnumerator> enumerator) {
  auto* runtime = rex::kernel::GetProcessRuntime();
  if (!runtime) {
    return 0;
  }
  const auto result = runtime->GetObjectTable().AddXAMObject(std::move(enumerator), {});
  return result ? *result : 0;
}

extern "C" REX_FUNC(__imp__XamEnumerate) {
  using namespace rexglue_guide::guest;
  using namespace rex::kernel;
  auto* runtime = GetProcessRuntime();
  auto enumerator = runtime ? runtime->GetObjectTable().Get<full_auto::GuestEnumerator>(ctx.r3.u32)
                            : Pinned<full_auto::GuestEnumerator>{};
  if (!enumerator) {
    return CallOriginal("__imp__XamEnumerate", ctx, base);
  }
  const auto address = ctx.r5.u32;
  const auto overlapped = ctx.r8.u32;
  auto* data = ctx.r6.u32 >= enumerator->size ? full_auto::GuestOutput(address, enumerator->size)
                                             : nullptr;
  uint32_t written = 0;
  uint32_t result = X_ERROR_INSUFFICIENT_BUFFER;
  if (data) {
    std::lock_guard lock(enumerator->mutex);
    result = enumerator->WriteItems(address, data, &written);
  }
  if (overlapped) {
    full_auto::GuestComplete(ctx, overlapped,
                            result == X_ERROR_SUCCESS ? result : X_ERROR_FUNCTION_FAILED,
                            XHRESULTFromWin32(result), 0);
    ctx.r3.u64 = X_ERROR_IO_PENDING;
    return;
  }
  if (auto* count = full_auto::GuestOutput(ctx.r7.u32, sizeof(uint32_t))) {
    Store32(count, written);
  }
  ctx.r3.u64 = result;
}
