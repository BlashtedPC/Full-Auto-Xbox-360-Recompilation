#pragma once
// Private QA policy: only straight-line shader control flow, exactly one
// unconditional end and nothing executable following it.
namespace fa_linear_cf {
enum class Op { Nop, Exec, Alloc, End, Unsupported };
struct State {
  bool valid = true;
  bool ended = false;
  constexpr void Step(Op op) noexcept {
    if (!valid) return;
    if (ended) { valid = op == Op::Nop; return; }
    switch (op) {
      case Op::Nop: case Op::Exec: case Op::Alloc: break;
      case Op::End: ended = true; break;
      default: valid = false; break;
    }
  }
  constexpr bool Eligible() const noexcept { return valid && ended; }
};
}
