#pragma once

#include <cstdint>
#include <memory>
#include <mutex>

#include <rex/kernel/object/xam_object.h>

namespace full_auto {
class GuestEnumerator : public rex::kernel::IXAMObject {
 public:
  static constexpr uint32_t kTag = 0x524C5354; // RLST
  explicit GuestEnumerator(uint32_t required_size) : size(required_size) {}
  uint32_t GetTag() const override { return kTag; }
  virtual uint32_t WriteItems(uint32_t address, uint8_t* data, uint32_t* written) = 0;
  const uint32_t size;
  std::mutex mutex;
};

uint32_t AddGuestEnumerator(std::unique_ptr<GuestEnumerator> enumerator);
}  // namespace full_auto
