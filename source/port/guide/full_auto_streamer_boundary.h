#pragma once
namespace full_auto::streamer_boundary {
// One gate for capture, dispatch, toast rendering and full Guide rendering.
// Applies only to this title's Guide and its presentation; not desktop capture.
constexpr bool Withhold(bool streaming) noexcept { return streaming; }
static_assert(!Withhold(false)&&Withhold(true));
}
