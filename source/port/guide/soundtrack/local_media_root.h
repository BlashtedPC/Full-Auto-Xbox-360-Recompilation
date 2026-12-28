#pragma once
#include "wav_handle_windows.h"
namespace full_auto::local_media {
namespace fs=std::filesystem;
// Both supported Full Auto launch modes set <data>/full_auto.toml and
// <data>/user. The latter is in the cloud-save allowlist: never look under
// it for the player's music or mod files, and never migrate them silently.
inline std::optional<fs::path> DataRoot(const fs::path& config_file,const fs::path& save_root) {
  using namespace full_auto::custom_music;
  if(!WindowsLocalRoot(config_file)||!WindowsLocalRoot(save_root))return {};
  const auto profile=config_file.lexically_normal().make_preferred();
  const auto saves=save_root.lexically_normal().make_preferred();
  if(!EqualWin(profile.filename().native(),L"full_auto.toml")||
     !EqualWin(saves.filename().native(),L"user")||
     !EqualWin(profile.parent_path().native(),saves.parent_path().native()))return {};
  if(profile.parent_path()==profile.root_path())return {};
  return profile.parent_path();
}
}
