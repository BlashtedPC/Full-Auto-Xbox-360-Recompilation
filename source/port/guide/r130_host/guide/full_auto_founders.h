// Founder cosmetics and the cosmetics a player has equipped, kept beside the other Guide files.
// Anyone who plays before 1 February 2027 gets the founder items and keeps them.
#pragma once
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>

namespace full_auto::founders {

// Local time, as the player sees the date.
inline bool BeforeCutoff(std::time_t now) {
  std::tm local{};
#if defined(_WIN32)
  if (localtime_s(&local, &now)) return false;
#else
  if (!localtime_r(&now, &local)) return false;
#endif
  const int year = local.tm_year + 1900;
  return year < 2027 || (year == 2027 && local.tm_mon < 1);
}

class Garage {
 public:
  // Call once at start, so playing counts even if Cosmetics is never opened.
  void Load(const std::filesystem::path& directory, std::time_t now = std::time(nullptr)) {
    directory_ = directory;
    std::error_code ignored;
    founder_ = std::filesystem::exists(directory_ / "founder.txt", ignored);
    if (!founder_ && BeforeCutoff(now)) {
      std::filesystem::create_directories(directory_, ignored);
      std::ofstream(directory_ / "founder.txt") << "Full Auto founder\n";
      founder_ = true;  // Earned by playing now, even if the file could not be written.
    }
    equipped_.clear();
    std::ifstream in(directory_ / "equipped-cosmetics.txt");
    for (std::string line; std::getline(in, line);) {
      const auto at = line.find('=');
      if (at != std::string::npos) equipped_[line.substr(0, at)] = line.substr(at + 1);
    }
  }

  bool Earned(std::string_view id) const { return founder_ && id.starts_with("founders-"); }

  // The item equipped in a group ("plates", "nameplates", ...), or empty.
  std::string Equipped(std::string_view group) const {
    const auto found = equipped_.find(std::string(group));
    return found == equipped_.end() ? std::string{} : found->second;
  }

  // An empty id takes the group's item off.
  void Equip(std::string_view group, std::string_view id) {
    if (id.empty()) equipped_.erase(std::string(group));
    else equipped_[std::string(group)] = id;
    std::error_code ignored;
    std::filesystem::create_directories(directory_, ignored);
    std::ofstream out(directory_ / "equipped-cosmetics.txt", std::ios::trunc);
    for (const auto& [slot, item] : equipped_) out << slot << '=' << item << '\n';
  }

 private:
  std::filesystem::path directory_;
  std::map<std::string, std::string> equipped_;
  bool founder_ = false;
};

}  // namespace full_auto::founders
