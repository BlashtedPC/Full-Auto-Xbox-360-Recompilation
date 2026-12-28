#pragma once
#include <cstdint>

namespace full_auto::apu_lease {
// All calls are under the existing APU mutex. One stock audio worker; a
// reserved dispatch may finish after UnregisterClient returns, exactly as
// before, but its argument is not freed/reused until it finishes.
struct Dispatch { std::uint32_t callback=0, wrapped=0; };

template<class Client> constexpr bool CanRegister(const Client& c) noexcept {
  return !c.in_use && !c.callback_in_flight;
}
template<class Client> constexpr Dispatch Begin(Client& c) noexcept {
  if (!c.in_use || !c.callback || !c.wrapped_callback_arg || c.callback_in_flight)
    return {};
  c.callback_in_flight=true;
  return {c.callback,c.wrapped_callback_arg};
}
template<class Client> constexpr std::uint32_t Complete(Client& c, Dispatch d) noexcept {
  // The same slot cannot be assigned while retired/in flight. Reject stale
  // duplicate or malformed completion rather than free another argument.
  if (!d.callback || !d.wrapped || !c.callback_in_flight ||
      c.wrapped_callback_arg!=d.wrapped || (c.in_use && c.callback!=d.callback))
    return 0;
  c.callback_in_flight=false;
  if (c.in_use) return 0;
  const auto wrapped=c.wrapped_callback_arg;
  c={};
  return wrapped;
}
template<class Client> constexpr std::uint32_t Retire(Client& c) noexcept {
  if (!c.in_use) return 0;
  c.in_use=false;
  if (c.callback_in_flight) {
    c.callback=0; // no new reservations; existing stack snapshot remains valid.
    return 0;
  }
  const auto wrapped=c.wrapped_callback_arg;
  c={};
  return wrapped;
}
template<class Client> constexpr std::uint32_t ShutdownAfterJoin(Client& c) noexcept {
  // Only after the existing StopWorker wait has returned. The host stream
  // is closed by caller iff still in use (retired stream already closed).
  const auto wrapped=c.wrapped_callback_arg;
  c={};
  return wrapped;
}
} // namespace full_auto::apu_lease
