#pragma once
#include <filesystem>
#include <string>
#include <system_error>

namespace full_auto::dx12 {
inline std::filesystem::path ShaderStorageRoot(std::filesystem::path path) {
#if defined(_WIN32)
  const auto &raw = path.native();
  if (raw.starts_with(LR"(\\?\)") || raw.starts_with(LR"(\\.\)")) return path;
  std::error_code ec;
  auto absolute = std::filesystem::absolute(path,ec);
  if (ec) return path;
  absolute=absolute.lexically_normal().make_preferred();
  const auto &native = absolute.native();
  // Leave margin for the backend's shareable/local subdirectories and names.
  if (native.size() < 216) return path;
  if (native.starts_with(LR"(\\)") && !absolute.relative_path().empty())
    return std::filesystem::path(std::wstring(LR"(\\?\UNC\)") + native.substr(2));
  if (native.size()>=3 && native[1]==L':' && native[2]==L'\\')
    return std::filesystem::path(std::wstring(LR"(\\?\)") + native);
#endif
  return path;
}
}

