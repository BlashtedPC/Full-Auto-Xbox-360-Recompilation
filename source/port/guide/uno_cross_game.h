#pragma once
// Cross-game invites between recomps on one computer. Each game records where it
// is installed. Accepting another game's invite leaves a note for that game and
// starts it; it joins once signed in and at its main menu. Desktop only: on
// Android every function here does nothing. Copy this file to other recomps.

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#elif !defined(__ANDROID__)
#include <spawn.h>
#include <unistd.h>
extern char** environ;
#endif

namespace rexglue_guide::cross_game {

struct Game {
  std::string name, exe, cwd;          // UTF-8
  std::vector<std::string> args;       // without the program itself
  std::vector<std::string> variables;  // "NAME=value" the game was started with
};

struct Invite {
  std::string session;  // hex
  uint64_t inviter = 0;
};

namespace detail {

namespace fs = std::filesystem;
using json = nlohmann::json;
inline constexpr int64_t kLifetime = 10 * 60;  // seconds a note stays good

inline std::string Utf8(const fs::path& path) {
  const auto text = path.u8string();
  return std::string(text.begin(), text.end());
}
inline fs::path FromUtf8(const std::string& text) { return fs::path(std::u8string(text.begin(), text.end())); }

inline fs::path Home() {
#if defined(_WIN32)
  const wchar_t* local = _wgetenv(L"LOCALAPPDATA");
  return local && *local ? fs::path(local) / "RexLiveless" : fs::path();
#elif !defined(__ANDROID__)
  if (const char* data = std::getenv("XDG_DATA_HOME"); data && *data) return fs::path(data) / "rexliveless";
  const char* home = std::getenv("HOME");
  return home && *home ? fs::path(home) / ".local/share/rexliveless" : fs::path();
#else
  return {};
#endif
}

// A title id or session id: hex only, so it can never name a path.
inline bool IsHex(const std::string& text) {
  return !text.empty() && text.size() <= 32 && text.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
}

inline fs::path File(const char* folder, const std::string& title) {
  const auto home = Home();
  return home.empty() || !IsHex(title) ? fs::path() : home / folder / (title + ".json");
}

inline bool Save(const fs::path& path, const json& value) {
  if (path.empty()) return false;
  std::error_code ec;
  fs::create_directories(path.parent_path(), ec);
  const auto temp = fs::path(path).concat(".tmp");
  {
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out << value.dump(2, ' ', false, json::error_handler_t::replace);
    if (!out) return false;
  }
  fs::rename(temp, path, ec);
  return !ec;
}

inline json Load(const fs::path& path) {
  std::error_code ec;
  if (path.empty() || !fs::is_regular_file(path, ec) || fs::file_size(path, ec) > 64 * 1024) return {};
  std::ifstream in(path, std::ios::binary);
  auto value = json::parse(in, nullptr, false);
  return value.is_object() ? value : json();
}

inline int64_t Now() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

inline bool Carried(const std::string& variable) {
  return variable.starts_with("FULL_AUTO_") || variable.starts_with("UNO_") || variable.starts_with("REXLIVELESS_") || variable.starts_with("REXGLUE_");
}

}  // namespace detail

// Call once at startup: how to start this game again.
inline void RecordThisGame(const std::string& title, const std::string& name) {
#if !defined(__ANDROID__)
  using namespace detail;
  Game game{.name = name};
  std::error_code ec;
  game.cwd = Utf8(fs::current_path(ec));
#if defined(_WIN32)
  std::wstring exe(32768, L'\0');
  const auto length = GetModuleFileNameW(nullptr, exe.data(), DWORD(exe.size()));
  if (!length || length >= exe.size()) return;
  exe.resize(length);
  game.exe = Utf8(fs::path(exe));
  int count = 0;
  if (wchar_t** all = CommandLineToArgvW(GetCommandLineW(), &count)) {
    for (int i = 1; i < count; ++i) game.args.push_back(Utf8(fs::path(all[i])));
    LocalFree(all);
  }
  if (wchar_t* block = GetEnvironmentStringsW()) {
    for (const wchar_t* at = block; *at; at += wcslen(at) + 1) {
      const auto variable = Utf8(fs::path(at));
      if (Carried(variable)) game.variables.push_back(variable);
    }
    FreeEnvironmentStringsW(block);
  }
#else
  game.exe = Utf8(fs::read_symlink("/proc/self/exe", ec));
  std::ifstream line("/proc/self/cmdline", std::ios::binary);
  std::string part;
  for (bool program = true; std::getline(line, part, '\0'); program = false)
    if (!program) game.args.push_back(part);
  for (char** at = environ; *at; ++at)
    if (Carried(*at)) game.variables.push_back(*at);
#endif
  if (game.exe.empty()) return;
  Save(File("games", title), {{"name", game.name}, {"exe", game.exe}, {"cwd", game.cwd},
                               {"args", game.args}, {"variables", game.variables}});
#endif
}

// The installed game with this title id, if its program is still there.
inline std::optional<Game> Find(const std::string& title) {
  using namespace detail;
  try {
    const auto saved = Load(File("games", title));
    if (!saved.is_object()) return std::nullopt;
    Game game{saved.value("name", ""), saved.value("exe", ""), saved.value("cwd", ""),
              saved.value("args", std::vector<std::string>()), saved.value("variables", std::vector<std::string>())};
    std::error_code ec;
    if (game.exe.empty() || !fs::is_regular_file(FromUtf8(game.exe), ec)) return std::nullopt;
    return game;
  } catch (...) {
    return std::nullopt;
  }
}

inline bool Leave(const std::string& title, const Invite& invite, uint64_t account) {
  using namespace detail;
  if (!IsHex(invite.session)) return false;
  return Save(File("invites", title), {{"session", invite.session}, {"inviter", invite.inviter},
                                        {"account", account}, {"expires", Now() + kLifetime}});
}

// The note left for this game, once: only for the account that accepted it.
inline std::optional<Invite> Take(const std::string& title, uint64_t account) {
  using namespace detail;
  try {
    const auto path = File("invites", title);
    const auto saved = Load(path);
    if (!saved.is_object()) return std::nullopt;
    std::error_code ec;
    const bool stale = saved.value("expires", int64_t(0)) < Now();
    if (!stale && saved.value("account", uint64_t(0)) != account) return std::nullopt;
    fs::remove(path, ec);
    Invite invite{saved.value("session", ""), saved.value("inviter", uint64_t(0))};
    if (stale || !IsHex(invite.session)) return std::nullopt;
    return invite;
  } catch (...) {
    return std::nullopt;
  }
}

inline bool Start(const Game& game) {
#if defined(_WIN32)
  using namespace detail;
  // Quoting as CommandLineToArgvW reads it back.
  const auto quote = [](const std::wstring& arg, std::wstring& out) {
    out += L'"';
    size_t slashes = 0;
    for (const wchar_t c : arg) {
      if (c == L'\\') { ++slashes; continue; }
      out.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
      slashes = 0;
      out += c;
    }
    out.append(slashes * 2, L'\\');
    out += L'"';
  };
  const auto exe = FromUtf8(game.exe).wstring();
  std::wstring command;
  quote(exe, command);
  for (const auto& arg : game.args) command += L' ', quote(FromUtf8(arg).wstring(), command);
  for (const auto& variable : game.variables) {
    const auto text = FromUtf8(variable).wstring();
    const auto equals = text.find(L'=');
    if (equals != std::wstring::npos && Carried(variable))
      SetEnvironmentVariableW(text.substr(0, equals).c_str(), text.substr(equals + 1).c_str());
  }
  STARTUPINFOW startup{sizeof(startup)};
  PROCESS_INFORMATION process{};
  const auto cwd = FromUtf8(game.cwd).wstring();
  if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr,
                      cwd.empty() ? nullptr : cwd.c_str(), &startup, &process))
    return false;
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  return true;
#elif !defined(__ANDROID__)
  std::vector<std::string> args{game.exe}, variables = game.variables;
  args.insert(args.end(), game.args.begin(), game.args.end());
  for (char** at = environ; *at; ++at)
    if (!detail::Carried(*at)) variables.push_back(*at);
  std::vector<char*> argv, envp;
  for (auto& arg : args) argv.push_back(arg.data());
  for (auto& variable : variables) envp.push_back(variable.data());
  argv.push_back(nullptr), envp.push_back(nullptr);
  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  if (!game.cwd.empty()) posix_spawn_file_actions_addchdir_np(&actions, game.cwd.c_str());
  pid_t child = 0;
  const int result = posix_spawn(&child, game.exe.c_str(), &actions, nullptr, argv.data(), envp.data());
  posix_spawn_file_actions_destroy(&actions);
  return result == 0;
#else
  (void)game;
  return false;
#endif
}

}  // namespace rexglue_guide::cross_game
