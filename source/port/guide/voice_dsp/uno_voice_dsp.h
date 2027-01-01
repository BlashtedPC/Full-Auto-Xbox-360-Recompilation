// Voice chat sound: Opus coding, and WebRTC's echo cancellation, noise suppression and
// automatic volume. Everything is 48 kHz mono 16-bit. One thread (the voice worker) uses
// these; no library headers leak out of here, so other recomps can copy the pair as it is.
#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <span>
#include <vector>

namespace uno::voice {

constexpr int kRate = 48000;
constexpr int kTick = kRate / 100;   // 10 ms, what WebRTC processes
constexpr int kFrame = kRate / 50;   // 20 ms, one packet
constexpr size_t kMaxOpus = 400;     // bytes in one coded frame

// Loud enough to count as someone talking.
bool Speaking(std::span<const int16_t> pcm);

// The microphone side: cleans each block and codes 20 ms frames.
class Sender {
 public:
  Sender();
  ~Sender();
  // What is about to come out of the speakers, so its echo can be taken out. kTick samples.
  void Heard(const int16_t* pcm);
  // Microphone samples, any count; cleaned frames of kFrame come out of Take().
  void Captured(std::span<const int16_t> pcm);
  bool Take(std::vector<int16_t>& frame);
  // Codes one kFrame; returns the byte count, 0 on failure.
  size_t Encode(std::span<const int16_t> frame, std::span<uint8_t> out);
  void Reset();

 private:
  struct State;
  std::unique_ptr<State> s_;
};

// One other player: decodes, fills lost packets and smooths out uneven arrival.
class Receiver {
 public:
  Receiver();
  ~Receiver();
  Receiver(Receiver&&) noexcept;
  Receiver& operator=(Receiver&&) noexcept;
  // One Opus packet with its sequence number. Returns the decoded frame's loudness test.
  bool Opus(uint16_t sequence, std::span<const uint8_t> packet);
  // Raw samples already at kRate (an older player's voice).
  bool Samples(std::span<const int16_t> pcm);
  // Adds the next kTick samples into mix; silence when nothing is buffered.
  void Mix(int32_t* mix);

 private:
  bool Push(std::span<const int16_t> pcm);
  struct State;
  std::unique_ptr<State> s_;
};

}  // namespace uno::voice
