#include "uno_guide_audio.h"
#include <span>

#include <array>

#include <SDL3/SDL.h>

namespace full_auto::guide_audio {
namespace {

#if __has_include("sounds/page_left.wav.inc")
constexpr uint8_t kSoundPageLeft[] = {
#include "sounds/page_left.wav.inc"
};
#else
constexpr std::span<const uint8_t> kSoundPageLeft;
#endif
#if __has_include("sounds/page_right.wav.inc")
constexpr uint8_t kSoundPageRight[] = {
#include "sounds/page_right.wav.inc"
};
#else
constexpr std::span<const uint8_t> kSoundPageRight;
#endif
#if __has_include("sounds/select.wav.inc")
constexpr uint8_t kSoundSelect[] = {
#include "sounds/select.wav.inc"
};
#else
constexpr std::span<const uint8_t> kSoundSelect;
#endif
#if __has_include("sounds/open.wav.inc")
constexpr uint8_t kSoundOpen[] = {
#include "sounds/open.wav.inc"
};
#else
constexpr std::span<const uint8_t> kSoundOpen;
#endif
#if __has_include("sounds/notify.wav.inc")
constexpr uint8_t kSoundNotify[] = {
#include "sounds/notify.wav.inc"
};
#else
constexpr std::span<const uint8_t> kSoundNotify;
#endif
#if __has_include("sounds/move.wav.inc")
constexpr uint8_t kSoundMove[] = {
#include "sounds/move.wav.inc"
};
#else
constexpr std::span<const uint8_t> kSoundMove;
#endif
#if __has_include("sounds/back.wav.inc")
constexpr uint8_t kSoundBack[] = {
#include "sounds/back.wav.inc"
};
#else
constexpr std::span<const uint8_t> kSoundBack;
#endif
#if __has_include("sounds/close.wav.inc")
constexpr uint8_t kSoundClose[] = {
#include "sounds/close.wav.inc"
};
#else
constexpr std::span<const uint8_t> kSoundClose;
#endif

constexpr std::span<const uint8_t> kSounds[] = {
    kSoundPageLeft, kSoundPageRight, kSoundSelect, kSoundOpen,
    kSoundNotify,   kSoundMove,      kSoundBack,   kSoundClose,
};
static_assert(std::size(kSounds) == size_t(Sound::kCount));

std::span<const uint8_t> SoundWav(Sound sound) {
  return kSounds[size_t(sound)];
}

struct Clip {
  Uint8* data = nullptr;
  Uint32 size = 0;
};

struct State {
  bool tried = false;
  bool ready = false;
  bool owns_subsystem = false;
  bool enabled = true;
  SDL_AudioStream* ui = nullptr;
  SDL_AudioStream* notify = nullptr;
  std::array<Clip, size_t(Sound::kCount)> clips{};
};

State g_state;

bool HasEmbeddedClips() {
  for (size_t i = 0; i < size_t(Sound::kCount); ++i) {
    if (!SoundWav(Sound(i)).empty()) return true;
  }
  return false;
}

bool EnsureReady() {
  if (g_state.tried) return g_state.ready;
  g_state.tried = true;
  // Built without sounds (assets.h): nothing to play, so no audio device.
  if (!HasEmbeddedClips()) return false;
  // A reference of our own even when audio is already up: on Linux the runtime
  // shares this SDL, and its audio driver quits the subsystem when the title
  // shuts XAudio down (after the logo movie, for one). Without ours, that quit
  // would be the last one and SDL would destroy these streams with it.
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
  g_state.owns_subsystem = true;
  SDL_AudioSpec spec{};
  for (size_t i = 0; i < g_state.clips.size(); ++i) {
    const auto wav = SoundWav(Sound(i));
    if (wav.empty()) continue;  // this one plays nothing
    SDL_IOStream* io = SDL_IOFromConstMem(wav.data(), wav.size());
    SDL_LoadWAV_IO(io, true, &spec, &g_state.clips[i].data, &g_state.clips[i].size);
  }
  // Every clip is 48 kHz s16 stereo (assets.cpp).
  g_state.ui = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
  g_state.notify =
      SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
  for (SDL_AudioStream* stream : {g_state.ui, g_state.notify}) {
    if (!stream) continue;
    SDL_SetAudioStreamGain(stream, 0.7f);
    SDL_ResumeAudioStreamDevice(stream);
  }
  g_state.ready = g_state.ui != nullptr;
  return g_state.ready;
}

}  // namespace

void Play(Sound sound) {
  if (!g_state.enabled || !EnsureReady()) return;
  const Clip& clip = g_state.clips[size_t(sound)];
  if (!clip.data) return;
  SDL_AudioStream* stream =
      sound == Sound::kNotify && g_state.notify ? g_state.notify : g_state.ui;
  SDL_ClearAudioStream(stream);
  SDL_PutAudioStreamData(stream, clip.data, int(clip.size));
}

bool HasClips() { return HasEmbeddedClips(); }

void SetEnabled(bool enabled) {
  g_state.enabled = enabled;
}

void Shutdown() {
  for (SDL_AudioStream* stream : {g_state.ui, g_state.notify}) {
    if (stream) SDL_DestroyAudioStream(stream);
  }
  for (Clip& clip : g_state.clips) SDL_free(clip.data);
  if (g_state.owns_subsystem) SDL_QuitSubSystem(SDL_INIT_AUDIO);
  g_state = {};
}

}  // namespace full_auto::guide_audio
