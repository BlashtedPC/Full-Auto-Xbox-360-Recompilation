#pragma once
// Starts the optional VR screen helper, which shows this game's window on a
// virtual screen in a Windows OpenXR headset.
#include <windows.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>

#include <rex/logging/log_category.h>

namespace full_auto::vr {

inline std::wstring Arguments(DWORD pid, std::string_view mode, int dwell_ms) {
  std::wstring args = L"--pid " + std::to_wstring(pid);
  if (mode == "hands") args += L" --hands";
  if (mode == "gaze") args += L" --gaze " + std::to_wstring(std::clamp(dwell_ms, 750, 5000));
  return args;
}

inline void Launch(std::string_view mode, int dwell_ms) {
  std::wstring self(32768, L'\0');
  self.resize(GetModuleFileNameW(nullptr, self.data(), static_cast<DWORD>(self.size())));
  const auto helper = std::filesystem::path(self).parent_path() / L"vr" / L"FullAutoVrScreen.exe";
  auto command = L"\"" + helper.native() + L"\" " + Arguments(GetCurrentProcessId(), mode, dwell_ms);
  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  if (!CreateProcessW(helper.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                      helper.parent_path().c_str(), &startup, &process)) {
    REXSYS_WARN("Full Auto VR screen could not start (Windows error {})", GetLastError());
    return;
  }
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  REXSYS_INFO("Full Auto VR screen: started ({})", mode);
}

}  // namespace full_auto::vr
