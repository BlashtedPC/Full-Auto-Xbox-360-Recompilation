#pragma once
// Textures placed in shared heaps. A committed resource per texture cost up to
// 10 ms each, which showed as a stall when explosions brought in new textures.
#include <d3d12.h>
#include <wrl/client.h>

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace rex::gpu::d3d12 {

class FullAutoTexturePool : public std::enable_shared_from_this<FullAutoTexturePool> {
  static constexpr UINT64 kHeapSize = 64ull << 20, kLargest = 16ull << 20;
  struct Heap {
    Microsoft::WRL::ComPtr<ID3D12Heap> heap;
    std::map<UINT64, UINT64> free;  // offset -> size
  };
  // Attached to the resource: its last release returns the block, whoever held it.
  class Block final : public IUnknown {
    std::atomic<ULONG> refs_{1};
    std::shared_ptr<FullAutoTexturePool> pool_;
    size_t heap_;
    UINT64 offset_, size_;

   public:
    Block(std::shared_ptr<FullAutoTexturePool> pool, size_t heap, UINT64 offset, UINT64 size)
        : pool_(std::move(pool)), heap_(heap), offset_(offset), size_(size) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
      if (id != __uuidof(IUnknown)) { *out = nullptr; return E_NOINTERFACE; }
      *out = this; AddRef(); return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override {
      const ULONG left = --refs_;
      if (!left) { pool_->Free(heap_, offset_, size_); delete this; }
      return left;
    }
  };

  std::mutex mutex_;
  std::vector<Heap> heaps_;

  void Free(size_t index, UINT64 offset, UINT64 size) {
    std::lock_guard lock(mutex_);
    auto& free = heaps_[index].free;
    auto next = free.lower_bound(offset);
    if (next != free.end() && offset + size == next->first) {
      size += next->second;
      next = free.erase(next);
    }
    if (next != free.begin()) {
      auto prev = std::prev(next);
      if (prev->first + prev->second == offset) { prev->second += size; return; }
    }
    free.emplace(offset, size);
  }

 public:
  // Null when the texture does not fit the pool; the caller then commits it.
  Microsoft::WRL::ComPtr<ID3D12Resource> Create(ID3D12Device* device, const D3D12_RESOURCE_DESC& desc,
                                                D3D12_HEAP_FLAGS flags, D3D12_RESOURCE_STATES state) {
    Microsoft::WRL::ComPtr<ID3D12Resource> resource;
    const D3D12_RESOURCE_ALLOCATION_INFO info = device->GetResourceAllocationInfo(0, 1, &desc);
    if (!info.SizeInBytes || info.SizeInBytes > kLargest || !info.Alignment ||
        info.Alignment > D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT) return resource;
    constexpr UINT64 kUnit = D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT;
    const UINT64 size = (info.SizeInBytes + kUnit - 1) & ~(kUnit - 1);
    size_t index = 0;
    UINT64 offset = 0;
    Microsoft::WRL::ComPtr<ID3D12Heap> heap;
    {
      std::lock_guard lock(mutex_);
      for (; index < heaps_.size() && !heap; ++index) {
        for (auto it = heaps_[index].free.begin(); it != heaps_[index].free.end(); ++it) {
          if (it->second < size) continue;
          offset = it->first;
          const UINT64 left = it->second - size;
          heaps_[index].free.erase(it);
          if (left) heaps_[index].free.emplace(offset + size, left);
          heap = heaps_[index].heap;
          break;
        }
        if (heap) break;
      }
      if (!heap) {
        D3D12_HEAP_DESC make{};
        make.SizeInBytes = kHeapSize;
        make.Properties.Type = D3D12_HEAP_TYPE_DEFAULT;
        make.Flags = flags | D3D12_HEAP_FLAG_ALLOW_ONLY_NON_RT_DS_TEXTURES;
        if (FAILED(device->CreateHeap(&make, IID_PPV_ARGS(&heap)))) return resource;
        index = heaps_.size();
        offset = 0;
        heaps_.push_back({heap, {{size, kHeapSize - size}}});
      }
    }
    if (FAILED(device->CreatePlacedResource(heap.Get(), offset, &desc, state, nullptr,
                                            IID_PPV_ARGS(&resource)))) {
      Free(index, offset, size);
      return nullptr;
    }
    auto* block = new Block(shared_from_this(), index, offset, size);
    const HRESULT kept = resource->SetPrivateDataInterface(__uuidof(ID3D12Heap), block);
    if (FAILED(kept)) resource.Reset();  // Release the resource before its block.
    block->Release();
    return resource;
  }
};

}  // namespace rex::gpu::d3d12
