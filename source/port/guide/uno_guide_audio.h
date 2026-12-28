#pragma once

namespace full_auto::guide_audio {
enum class Sound { kPageLeft, kPageRight, kSelect, kOpen, kNotify, kMove, kBack, kClose, kCount };
void Play(Sound sound);
void SetEnabled(bool enabled);
void Shutdown();
bool HasClips();
}
