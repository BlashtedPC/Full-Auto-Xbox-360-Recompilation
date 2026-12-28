#include "online.h"
#include "active_match_directory.h"

#include <format>

#include <nlohmann/json.hpp>
#include <rex/logging/log_category.h>

namespace full_auto {
namespace {
using nlohmann::json;
using rexglue_guide::http::Response;

}  // namespace

rexglue_guide::http::Endpoint OnlineView::Endpoint() const {
  return {account_.server_host, account_.server_port, account_.server_tls};
}

void OnlineView::Update(const rexglue_guide::LiveSnapshot& account, double now) {
  if (account.me.xuid != account_.me.xuid || account.token != account_.token ||
      account.server_host != account_.server_host || account.server_port != account_.server_port ||
      account.server_tls != account_.server_tls || account.signed_in != account_.signed_in ||
      account.connected != account_.connected) {
    ++session_generation_;
    next_lobby_update_ = 0;
    loading_lobbies_ = false;
    loading_scores_ = false;
    count_.reset();
    lobbies_.clear();
    scores_.clear();
    score_error_.clear();
  }
  account_ = account;
  worker_.Pump();
  if (!loading_lobbies_ && now >= next_lobby_update_ && account_.signed_in &&
      account_.connected && !account_.token.empty()) {
    next_lobby_update_ = now + 10.0;
    RequestLobbies();
  }
}

void OnlineView::RequestLobbies() {
  loading_lobbies_ = true;
  worker_.Post(Endpoint(), "GET", std::string("/api/sessions?title_id=") + kFullAutoTitleId,
               "", account_.token, [this, generation = session_generation_](const Response& response) {
    if (generation != session_generation_) {
      return;
    }
    loading_lobbies_ = false;
    const auto previous_count = count_;
    count_.reset();
    lobbies_.clear();
    if (response.status != 200) {
      return;
    }
    const auto snapshot=lobby_directory::ParseScopedResponse(response.body);
    if (!snapshot) return;
    count_=snapshot->active;
    for (const auto& row:snapshot->list) {
      lobbies_.push_back({row.id,row.host,row.host_xuid,row.players,row.ranked,row.in_progress});
    }
    if (count_!=previous_count) {
      REXSYS_INFO("RexLiveless Full Auto active matches: {}",*count_);
    }
  });
}

void OnlineView::RequestScores(uint32_t board, bool friends_only) {
  const auto request = ++score_request_;
  loading_scores_ = false;
  scores_.clear();
  score_error_.clear();
  if (!account_.signed_in || !account_.connected || account_.token.empty()) {
    score_error_ = "Connect to RexLiveless to read scores.";
    return;
  }
  loading_scores_ = true;
  json query = {{"title_id", kFullAutoTitleId}, {"views", json::array({board})}};
  if (friends_only) {
    auto xuids = json::array({std::format("{:016X}", account_.me.xuid)});
    for (const auto& entry : account_.friends) {
      if (entry.profile.xuid) {
        xuids.push_back(std::format("{:016X}", entry.profile.xuid));
      }
    }
    query["by"] = "players";
    query["xuids"] = std::move(xuids);
  } else {
    query["by"] = "rank";
    query["start"] = 1;
    query["count"] = 100;
  }
  worker_.Post(Endpoint(), "POST", "/api/leaderboards/read", query.dump(), account_.token,
               [this, generation = session_generation_, request](
                   const Response& response) {
    if (generation != session_generation_ || request != score_request_) {
      return;
    }
    loading_scores_ = false;
    if (response.status != 200) {
      score_error_ = "RexLiveless could not load this leaderboard.";
      return;
    }
    try {
      const auto views = json::parse(response.body).at("views");
      if (!views.is_array() || views.empty() || !views.front().at("rows").is_array()) {
        score_error_ = "This leaderboard is unavailable.";
        return;
      }
      for (const auto& row : views.front().at("rows")) {
        scores_.push_back({row.value("rank", 0u), row.value("gamertag", std::string{}),
                           row.value("rating", 0.0)});
      }
    } catch (const json::exception&) {
      scores_.clear();
      score_error_ = "RexLiveless returned an invalid leaderboard.";
    }
  });
}
}  // namespace full_auto
