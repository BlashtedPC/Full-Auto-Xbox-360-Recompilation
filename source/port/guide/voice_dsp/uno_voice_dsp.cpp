#include "uno_voice_dsp.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <modules/audio_processing/include/audio_processing.h>
#include <opus.h>

namespace uno::voice {

bool Speaking(std::span<const int16_t> pcm) {
  if (pcm.empty()) return false;
  double sum = 0;
  for (int16_t v : pcm) sum += double(v) * v;
  return std::sqrt(sum / double(pcm.size())) > 250.0;  // about -42 dB of full scale
}

struct Sender::State {
  rtc::scoped_refptr<webrtc::AudioProcessing> apm;
  OpusEncoder* encoder = nullptr;
  std::vector<int16_t> input, output;
};

Sender::Sender() : s_(std::make_unique<State>()) {
  s_->apm = webrtc::AudioProcessingBuilder().Create();
  if (s_->apm) {
    webrtc::AudioProcessing::Config config;
    config.high_pass_filter.enabled = true;
    config.echo_canceller.enabled = true;
    config.noise_suppression.enabled = true;
    config.noise_suppression.level = webrtc::AudioProcessing::Config::NoiseSuppression::kHigh;
    config.gain_controller2.enabled = true;
    config.gain_controller2.adaptive_digital.enabled = true;
    s_->apm->ApplyConfig(config);
  }
  int error = 0;
  s_->encoder = opus_encoder_create(kRate, 1, OPUS_APPLICATION_VOIP, &error);
  if (s_->encoder) {
    opus_encoder_ctl(s_->encoder, OPUS_SET_BITRATE(40000));
    opus_encoder_ctl(s_->encoder, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
    opus_encoder_ctl(s_->encoder, OPUS_SET_COMPLEXITY(9));
    opus_encoder_ctl(s_->encoder, OPUS_SET_INBAND_FEC(1));
    opus_encoder_ctl(s_->encoder, OPUS_SET_PACKET_LOSS_PERC(15));
  }
}

Sender::~Sender() {
  if (s_->encoder) opus_encoder_destroy(s_->encoder);
}

void Sender::Heard(const int16_t* pcm) {
  if (!s_->apm) return;
  const webrtc::StreamConfig format(kRate, 1);
  std::array<int16_t, kTick> unused;
  s_->apm->ProcessReverseStream(pcm, format, format, unused.data());
}

void Sender::Captured(std::span<const int16_t> pcm) {
  auto& in = s_->input;
  in.insert(in.end(), pcm.begin(), pcm.end());
  const webrtc::StreamConfig format(kRate, 1);
  size_t used = 0;
  for (; used + kTick <= in.size(); used += kTick) {
    std::array<int16_t, kTick> clean;
    std::copy_n(in.data() + used, kTick, clean.data());
    if (s_->apm) {
      // Speaker buffer plus device delay; the canceller measures the rest itself.
      s_->apm->set_stream_delay_ms(60);
      s_->apm->ProcessStream(in.data() + used, format, format, clean.data());
    }
    s_->output.insert(s_->output.end(), clean.begin(), clean.end());
  }
  in.erase(in.begin(), in.begin() + ptrdiff_t(used));
}

bool Sender::Take(std::vector<int16_t>& frame) {
  auto& out = s_->output;
  if (out.size() < size_t(kFrame)) return false;
  frame.assign(out.begin(), out.begin() + kFrame);
  out.erase(out.begin(), out.begin() + kFrame);
  return true;
}

size_t Sender::Encode(std::span<const int16_t> frame, std::span<uint8_t> out) {
  if (!s_->encoder || frame.size() != size_t(kFrame)) return 0;
  const int bytes = opus_encode(s_->encoder, frame.data(), kFrame, out.data(), opus_int32(out.size()));
  return bytes > 0 ? size_t(bytes) : 0;
}

void Sender::Reset() {
  s_->input.clear();
  s_->output.clear();
}

struct Receiver::State {
  OpusDecoder* decoder = nullptr;
  std::deque<int16_t> buffer;
  uint16_t expected = 0;
  bool started = false, playing = false;
  ~State() {
    if (decoder) opus_decoder_destroy(decoder);
  }
};

Receiver::Receiver() : s_(std::make_unique<State>()) {}
Receiver::~Receiver() = default;
Receiver::Receiver(Receiver&&) noexcept = default;
Receiver& Receiver::operator=(Receiver&&) noexcept = default;

bool Receiver::Push(std::span<const int16_t> pcm) {
  auto& b = s_->buffer;
  b.insert(b.end(), pcm.begin(), pcm.end());
  // A burst after a stall would stay late for good: drop back to a short delay.
  if (b.size() > size_t(kRate / 5)) b.erase(b.begin(), b.end() - kRate * 60 / 1000);
  return Speaking(pcm);
}

bool Receiver::Samples(std::span<const int16_t> pcm) { return Push(pcm); }

bool Receiver::Opus(uint16_t sequence, std::span<const uint8_t> packet) {
  if (!s_->decoder) {
    int error = 0;
    s_->decoder = opus_decoder_create(kRate, 1, &error);
    if (!s_->decoder) return false;
    // 5 and up turns on the neural concealment of lost packets.
    opus_decoder_ctl(s_->decoder, OPUS_SET_COMPLEXITY(6));
  }
  std::array<int16_t, kFrame> pcm;
  const auto decode = [&](const uint8_t* data, size_t size, int fec) {
    return opus_decode(s_->decoder, data, opus_int32(size), pcm.data(), kFrame, fec);
  };
  if (s_->started) {
    const auto gap = int16_t(uint16_t(sequence - s_->expected));
    if (gap < 0 && gap > -50) return false;  // late; its time has passed
    if (gap > 0 && gap <= 5) {
      for (int i = 0; i + 1 < gap; ++i)
        if (const int n = decode(nullptr, 0, 0); n > 0) Push({pcm.data(), size_t(n)});
      // The packet just before this one can be rebuilt from this one.
      if (const int n = decode(packet.data(), packet.size(), 1); n > 0) Push({pcm.data(), size_t(n)});
    }
  }
  s_->started = true;
  s_->expected = uint16_t(sequence + 1);
  const int n = decode(packet.data(), packet.size(), 0);
  return n > 0 && Push({pcm.data(), size_t(n)});
}

void Receiver::Mix(int32_t* mix) {
  auto& b = s_->buffer;
  // Wait for two frames before starting, so uneven arrival doesn't chop words.
  if (!s_->playing) s_->playing = b.size() >= size_t(kFrame * 2);
  if (!s_->playing) return;
  const size_t count = std::min(b.size(), size_t(kTick));
  for (size_t i = 0; i < count; ++i) mix[i] += b[i];
  b.erase(b.begin(), b.begin() + ptrdiff_t(count));
  if (b.empty()) s_->playing = false;
}

}  // namespace uno::voice
