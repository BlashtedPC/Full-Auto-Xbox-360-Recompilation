#pragma once

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace full_auto::settings_profile {
using Changes = std::map<std::string, std::string, std::less<>>;

inline std::string_view Trim(std::string_view s) {
  const auto a = s.find_first_not_of(" \t\r");
  return a == s.npos ? std::string_view{} : s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
}
inline bool Name(std::string_view s, bool nested) {
  if (s.empty() || s.front() == '.' || s.back() == '.' || s.find("..") != s.npos) return false;
  for (const char c : s) {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
        c == '_' || c == '-' || (nested && c == '.')) continue;
    return false;
  }
  return true;
}

// Launcher and the standalone panel write bare TOML fields. Preserve unrelated
// values and comments, and refuse ambiguous forms instead of guessing or truncating them.
inline bool Merge(std::string_view input, const Changes& changes, std::string& out) {
  using Map = std::map<std::string, Changes, std::less<>>;
  Map todo;
  for (const auto& [key, literal] : changes) {
    const auto split = key.rfind('.');
    if (split == key.npos || !Name(key.substr(0, split), true) ||
        !Name(key.substr(split + 1), false) || literal.empty() ||
        literal.find_first_of("\r\n") != literal.npos) return false;
    todo[key.substr(0, split)][key.substr(split + 1)] = literal;
  }
  const auto newline = input.find("\r\n") != input.npos ? "\r\n" : "\n";
  std::string section;
  std::set<std::string, std::less<>> tables, written;
  out.clear();
  auto flush = [&] {
    auto t = todo.find(section);
    if (t == todo.end()) return;
    for (const auto& [key, literal] : t->second)
      out += key + " = " + literal + newline;
    todo.erase(t);
  };
  while (!input.empty()) {
    const auto end = input.find('\n');
    auto line = input.substr(0, end);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    input = end == input.npos ? std::string_view{} : input.substr(end + 1);
    const auto trimmed = Trim(line);
    if (!trimmed.empty() && trimmed.front() != '#') {
      if (trimmed.find("\"\"\"") != trimmed.npos || trimmed.find("'''") != trimmed.npos)
        return false;
      if (trimmed.front() == '[') {
        const auto close = trimmed.find(']');
        if (close == trimmed.npos) return false;
        const auto name = Trim(trimmed.substr(1, close - 1));
        const auto tail = Trim(trimmed.substr(close + 1));
        if (!Name(name, true) || (!tail.empty() && tail.front() != '#') ||
            !tables.emplace(name).second) return false;
        flush();
        section = name;
      } else {
        const auto equals = trimmed.find('=');
        if (equals == trimmed.npos) return false;
        const auto key = Trim(trimmed.substr(0, equals));
        if (!Name(key, true)) return false;
        const auto full = section.empty() ? std::string(key) : section + "." + std::string(key);
        if (changes.contains(full)) {
          if (key.find('.') != key.npos || !written.insert(full).second) return false;
          auto group = todo.find(section);
          if (group == todo.end()) return false;
          auto edit = group->second.find(key);
          if (edit == group->second.end()) return false;
          auto literal = Trim(trimmed.substr(equals + 1));
          bool single = false, dual = false, escape = false;
          size_t comment = literal.npos;
          for (size_t i = 0; i < literal.size(); ++i) {
            const auto c = literal[i];
            if (escape) { escape = false; continue; }
            if (dual && c == '\\') { escape = true; continue; }
            if (!dual && c == '\'') single = !single;
            else if (!single && c == '"') dual = !dual;
            else if (!single && !dual && c == '#') { comment = i; break; }
          }
          if (single || dual || escape || Trim(literal.substr(0, comment)).empty()) return false;
          out += std::string(key) + " = " + edit->second;
          if (comment != literal.npos) {
            out += ' ';
            out += literal.substr(comment);
          }
          out += newline;
          group->second.erase(edit);
          continue;
        }
        // Don't create a table below an existing scalar or inline table.
        for (const auto& [edited, unused] : changes)
          if (edited.starts_with(full + ".") || full.starts_with(edited + ".")) return false;
      }
    }
    out += line;
    out += newline;
  }
  flush();
  for (const auto& [table, fields] : todo) {
    if (fields.empty()) continue;
    out += std::string(newline) + "[" + table + "]" + newline;
    for (const auto& [key, literal] : fields) out += key + " = " + literal + newline;
  }
  return true;
}

inline bool Save(const std::filesystem::path& path, const Changes& changes) {
#ifdef _WIN32
  if (changes.empty() || path.empty() || !path.is_absolute() || path.extension() != L".toml")
    return false;
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  if (ec) return false;
  auto lock_path = path.parent_path() / L"settings.lock";
  const auto lock = CreateFileW(lock_path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (lock == INVALID_HANDLE_VALUE) return false;
  struct Lock { HANDLE h; ~Lock() { CloseHandle(h); } } guard{lock};
  const bool exists = std::filesystem::exists(path, ec);
  if (ec) return false;
  std::string text;
  if (exists) {
    const auto bytes = std::filesystem::file_size(path, ec);
    if (ec || bytes > 1024 * 1024) return false;
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    text.resize(static_cast<size_t>(bytes));
    if (!text.empty() && !file.read(text.data(), text.size())) return false;
  }
  const bool bom = text.starts_with("\xEF\xBB\xBF");
  std::string output;
  if (!Merge(std::string_view(text).substr(bom ? 3 : 0), changes, output)) return false;
  auto temporary = path;
  temporary += L".guide-" + std::to_wstring(GetCurrentProcessId()) + L".tmp";
  const auto file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  if (bom) output.insert(0, "\xEF\xBB\xBF");
  DWORD written{};
  const bool wrote = WriteFile(file, output.data(), static_cast<DWORD>(output.size()), &written,
                               nullptr) && written == output.size() && FlushFileBuffers(file);
  const bool closed = CloseHandle(file);
  if (wrote && closed &&
      MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    return true;
  DeleteFileW(temporary.c_str());
#endif
  return false;
}
}  // namespace full_auto::settings_profile

