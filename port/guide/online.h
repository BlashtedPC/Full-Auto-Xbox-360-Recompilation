#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "backend.h"
#include "http.h"

namespace full_auto {
inline constexpr char kFullAutoTitleId[] = "534507D5";

struct ListedLobby {
  std::string id;
  std::string host;
  uint64_t host_xuid = 0;
  std::optional<uint32_t> players;
  bool ranked = false;
  bool in_progress = false;
};

struct ScoreRow {
  uint32_t rank = 0;
  std::string gamertag;
  double rating = 0;
};

// All requests run on the RexLiveless worker and publish results on the UI thread.
class OnlineView {
 public:
  void Update(const rexglue_guide::LiveSnapshot& account, double now);
  void RequestScores(uint32_t board, bool friends_only);
  void RefreshLobbies() { next_lobby_update_ = 0; }

  const std::vector<ListedLobby>& Lobbies() const { return lobbies_; }
  std::optional<size_t> MatchCount() const { return count_; }
  const std::vector<ScoreRow>& Scores() const { return scores_; }
  const std::string& ScoreError() const { return score_error_; }
  bool LoadingScores() const { return loading_scores_; }

 private:
  void RequestLobbies();
  rexglue_guide::http::Endpoint Endpoint() const;

  rexglue_guide::LiveSnapshot account_;
  uint64_t session_generation_ = 0;
  uint64_t score_request_ = 0;
  double next_lobby_update_ = 0;
  bool loading_lobbies_ = false;
  bool loading_scores_ = false;
  std::optional<size_t> count_;
  std::vector<ListedLobby> lobbies_;
  std::vector<ScoreRow> scores_;
  std::string score_error_;
  rexglue_guide::http::Worker worker_;
};
}  // namespace full_auto
