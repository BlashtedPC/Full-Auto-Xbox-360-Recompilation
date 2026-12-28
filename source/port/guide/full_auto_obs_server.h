#pragma once
#include "full_auto_obs_state.h"
#include <memory>

namespace full_auto::streamer_obs {
inline constexpr unsigned kOverlayPort=19463;
inline constexpr const char* kOverlayURL="http://127.0.0.1:19463/";
class BrowserSource {
 public:
    explicit BrowserSource(State& state);
    ~BrowserSource();
    BrowserSource(const BrowserSource&)=delete;
    BrowserSource& operator=(const BrowserSource&)=delete;
    bool Start();
    void Stop();
    bool Listening() const;
 private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
