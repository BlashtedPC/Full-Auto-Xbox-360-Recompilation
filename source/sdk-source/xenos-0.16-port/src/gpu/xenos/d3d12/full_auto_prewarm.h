#pragma once

// Finds the game's shaders in guest memory before they are first drawn with, so that known
// pipelines can be compiled ahead of the race that needs them. The list of known shaders holds
// hashes and sizes only. Shaders the game patches while loading a level are rebuilt from its own
// unpatched copy and the few words listed for them.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#include <Windows.h>
#include <xxhash.h>

#include <rex/types.h>
#include <rex/xenos/register.h>

namespace rex::gpu::d3d12 {

class ShaderPrewarm {
 public:
  struct Found {
    xenos::ShaderType type;
    std::vector<u32> ucode;  // guest byte order, as in memory
  };

  ~ShaderPrewarm() { Stop(); }

  // The index is 16 bytes a shader: ucode hash, dword count and type, hash of its first 8 bytes.
  bool Load(const std::filesystem::path& index_path) {
    Stop();
    wanted_.clear();
    keys_.clear();
    patches_.clear();
    std::memset(filter_, 0, sizeof(filter_));
    FILE* file = nullptr;
    if (_wfopen_s(&file, index_path.c_str(), L"rb")) return false;
    Entry entry;
    while (std::fread(&entry, sizeof(entry), 1, file) == 1) {
      const u32 dwords = entry.info & 0x7FFFFFFF;
      if (dwords < 2 || dwords > 0x10000) continue;
      keys_.emplace(entry.key, wanted_.size());
      filter_[entry.key >> 16] |= u64(1) << (entry.key & 63);
      wanted_.push_back(entry);
      patches_.emplace_back();
    }
    std::fclose(file);
    LoadRecipes(std::filesystem::path(index_path).replace_extension(".patch"));
    return !wanted_.empty();
  }

  // base: the start of guest physical memory. Scans on its own thread until every shader is found.
  void Start(const u8* base) {
    if (thread_.joinable() || wanted_.empty()) return;
    stop_ = false;
    thread_ = std::thread([this, base] { Run(base); });
  }

  std::vector<Found> Take() {
    std::lock_guard<std::mutex> lock(lock_);
    return std::exchange(found_, {});
  }

  void Stop() {
    {
      std::lock_guard<std::mutex> lock(lock_);
      stop_ = true;
    }
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
    found_.clear();
  }

 private:
  struct Entry {
    u64 hash;
    u32 info;
    u32 key;
  };
  struct Patch {
    u32 index;
    u32 value;
  };

  // An entry, a patch count, then the patches. The key is that of the unpatched shader.
  void LoadRecipes(const std::filesystem::path& path) {
    FILE* file = nullptr;
    if (_wfopen_s(&file, path.c_str(), L"rb")) return;
    Entry entry;
    u32 count;
    while (std::fread(&entry, sizeof(entry), 1, file) == 1 && std::fread(&count, 4, 1, file) == 1) {
      const u32 dwords = entry.info & 0x7FFFFFFF;
      if (dwords < 2 || dwords > 0x10000 || count > dwords) break;
      std::vector<Patch> patches(count);
      if (std::fread(patches.data(), sizeof(Patch), count, file) != count) break;
      if (std::any_of(patches.begin(), patches.end(),
                      [dwords](const Patch& patch) { return patch.index >= dwords; })) {
        break;
      }
      keys_.emplace(entry.key, wanted_.size());
      filter_[entry.key >> 16] |= u64(1) << (entry.key & 63);
      wanted_.push_back(entry);
      patches_.push_back(std::move(patches));
    }
    std::fclose(file);
  }
  static constexpr size_t kPhysicalSize = size_t(512) << 20;

  void Run(const u8* base) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    std::vector<bool> done(wanted_.size());
    size_t remaining = wanted_.size();
    while (remaining) {
      const u8* at = base;
      const u8* const end = base + kPhysicalSize;
      MEMORY_BASIC_INFORMATION info;
      while (!stop_ && at < end && VirtualQuery(at, &info, sizeof(info))) {
        const u8* region_end = std::min(end, static_cast<const u8*>(info.BaseAddress) + info.RegionSize);
        if (info.State == MEM_COMMIT && !(info.Protect & (PAGE_NOACCESS | PAGE_GUARD))) {
          for (const u8* p = at; p + 8 <= region_end; p += 4) {
            u64 first;
            std::memcpy(&first, p, 8);
            const u32 key = u32((first * 0x9E3779B97F4A7C15ull) >> 32);
            if (!(filter_[key >> 16] & (u64(1) << (key & 63)))) continue;
            for (auto [it, last] = keys_.equal_range(key); it != last; ++it) {
              const size_t i = it->second;
              const size_t dwords = wanted_[i].info & 0x7FFFFFFF;
              if (done[i] || p + dwords * 4 > region_end) continue;
              Found found{static_cast<xenos::ShaderType>(wanted_[i].info >> 31), std::vector<u32>(dwords)};
              std::memcpy(found.ucode.data(), p, dwords * 4);
              for (const Patch& patch : patches_[i]) found.ucode[patch.index] = patch.value;
              if (XXH3_64bits(found.ucode.data(), dwords * 4) != wanted_[i].hash) continue;
              done[i] = true;
              --remaining;
              std::lock_guard<std::mutex> lock(lock_);
              found_.push_back(std::move(found));
            }
          }
        }
        at = region_end;
      }
      // Later levels bring more shaders into memory.
      std::unique_lock<std::mutex> lock(lock_);
      if (wake_.wait_for(lock, std::chrono::seconds(5), [this] { return stop_.load(); })) return;
    }
  }

  std::vector<Entry> wanted_;
  std::vector<std::vector<Patch>> patches_;  // empty for a shader used as it is
  std::unordered_multimap<u32, size_t> keys_;
  u64 filter_[65536] = {};
  std::thread thread_;
  std::mutex lock_;
  std::condition_variable wake_;
  std::atomic<bool> stop_{false};
  std::vector<Found> found_;
};

}  // namespace rex::gpu::d3d12
