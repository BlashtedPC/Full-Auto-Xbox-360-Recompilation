#pragma once
#include "full_auto_pretyped_draw.h"
namespace full_auto_pretyped_phase {
enum class Phase {none,prepare,binding};
inline thread_local Phase phase=Phase::none;
struct Guard {~Guard(){phase=Phase::none;}};
}
