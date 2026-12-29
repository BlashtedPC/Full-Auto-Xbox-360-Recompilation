#pragma once
// Two helper threads that take work off the command processor thread.
//  UploadCopier: copies guest memory into upload buffers, in order. Drained before anything
//  that tells the guest the GPU has progressed (fences, interrupts, memory writes, read pointer).
//  Submitter: records and submits one closed deferred command list at a time. Flushed before
//  any direct use of the queue and before a frame is handed to the presenter.
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <functional>
#include <thread>
#include <immintrin.h>

namespace rex::gpu::full_auto_workers {

template <class Ready>
void SpinThenWait(std::atomic<uint64_t>& value, Ready ready) {
  for (int i = 0; i < 4000; ++i) {
    if (ready(value.load(std::memory_order_acquire))) return;
    _mm_pause();
  }
  for (;;) {
    const uint64_t seen = value.load(std::memory_order_acquire);
    if (ready(seen)) return;
    value.wait(seen, std::memory_order_acquire);
  }
}

class UploadCopier {
 public:
  ~UploadCopier() { Stop(); }

  void Copy(void* destination, const void* source, size_t size) {
    if (!thread_.joinable()) thread_ = std::thread([this] { Run(); });
    const uint64_t index = next_;
    SpinThenWait(done_, [index](uint64_t done) { return index - done < kJobs; });
    jobs_[index % kJobs] = {destination, source, size};
    next_ = index + 1;
    posted_.store(next_, std::memory_order_release);
    posted_.notify_one();
  }

  /** Producer thread only. */
  uint64_t GetPosted() const { return next_; }
  void Drain() { WaitFor(next_); }

  /** Any thread. */
  void WaitFor(uint64_t count) {
    SpinThenWait(done_, [count](uint64_t done) { return done >= count; });
  }

  void Stop() {
    if (!thread_.joinable()) return;
    Drain();
    stop_ = true;
    posted_.store(next_ + 1, std::memory_order_release);
    posted_.notify_one();
    thread_.join();
    stop_ = false;
    posted_ = next_;
  }

 private:
  struct Job {
    void* destination;
    const void* source;
    size_t size;
  };
  static constexpr uint64_t kJobs = 4096;

  void Run() {
    uint64_t index = done_.load(std::memory_order_relaxed);
    for (;;) {
      SpinThenWait(posted_, [index](uint64_t posted) { return posted > index; });
      if (stop_) return;
      const Job job = jobs_[index % kJobs];
      std::memcpy(job.destination, job.source, job.size);
      done_.store(++index, std::memory_order_release);
      done_.notify_all();
    }
  }

  std::array<Job, kJobs> jobs_;
  uint64_t next_ = 0;
  alignas(64) std::atomic<uint64_t> posted_{0};
  alignas(64) std::atomic<uint64_t> done_{0};
  std::atomic<bool> stop_{false};
  std::thread thread_;
};

class Submitter {
 public:
  ~Submitter() { Stop(); }

  bool IsIdle() const { return done_.load(std::memory_order_acquire) == next_; }

  /** Jobs that may be outstanding at once, so the caller doesn't stall on the one before. */
  static constexpr uint64_t kDepth = 3;

  /** Waits until fewer than kDepth jobs are outstanding, and returns the slot the next Post uses:
   *  whatever the caller keeps per slot is free to overwrite. Producer thread only. */
  size_t WaitForSlot() {
    SpinThenWait(done_, [this](uint64_t done) { return next_ - done < kDepth; });
    return size_t(next_ % kDepth);
  }

  /** Jobs run one at a time, in the order posted. */
  void Post(std::function<void()> job) {
    if (!thread_.joinable()) thread_ = std::thread([this] { Run(); });
    jobs_[WaitForSlot()] = std::move(job);
    posted_.store(++next_, std::memory_order_release);
    posted_.notify_one();
  }

  void Flush() {
    SpinThenWait(done_, [this](uint64_t done) { return done == next_; });
  }

  void Stop() {
    if (!thread_.joinable()) return;
    Post(nullptr);
    thread_.join();
  }

 private:
  void Run() {
    uint64_t index = done_.load(std::memory_order_relaxed);
    for (;;) {
      SpinThenWait(posted_, [index](uint64_t posted) { return posted > index; });
      std::function<void()>& job = jobs_[index % kDepth];
      const bool stop = !job;
      if (!stop) job();
      done_.store(++index, std::memory_order_release);
      done_.notify_all();
      if (stop) return;
    }
  }

  std::array<std::function<void()>, kDepth> jobs_;
  uint64_t next_ = 0;
  alignas(64) std::atomic<uint64_t> posted_{0};
  alignas(64) std::atomic<uint64_t> done_{0};
  std::thread thread_;
};

}  // namespace rex::gpu::full_auto_workers
