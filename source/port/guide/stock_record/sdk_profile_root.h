#pragma once
#include <filesystem>
#include <optional>
#include <rex/path_settings.h>

namespace full_auto::progression_qa {
// Pinned 0.14.0 TitleState snapshots app.user_root; XAM ContentManager uses
// that root for retail saved games, not ResolveGameUserContentPath (mods).
inline std::optional<std::filesystem::path> ResolveSdkProfileRoot() {
  auto raw=REX_PATHS().user_root.Get();
  if(raw.empty()||raw.native().size()>1024)return {};
  for(const auto& part:raw.relative_path())
    if(part==".."||part==".")return {};
  std::error_code ec;
  auto root=std::filesystem::absolute(raw,ec);
  if(ec||!root.is_absolute()||root.native().size()>1024)return {};
  return root;
}
}

