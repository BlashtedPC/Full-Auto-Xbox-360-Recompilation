#pragma once
#include "streamer_policy.h"
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace full_auto::streamer {
// The title submits these snapshots only from an authoritative native/session
// adapter. Never synthesize them from a display name, match count, or UI state.
// Calls and transport callbacks must be serialized on a single owner thread.
class SocialGate final {
 public:
  SocialGate()=default;
  SocialGate(const SocialGate&)=delete;
  SocialGate& operator=(const SocialGate&)=delete;
  using Provider=Policy::Provider;
  using Poll=Policy::Poll;
  struct RoomProof {
    Policy::Room room{};
    Clock::time_point observed{};
    bool waiting_lobby{};
  };
  struct ProviderProof {
    // A new generation is required after sign-out, reconnect or identity change.
    std::uint64_t generation{};
    bool transport{}, authorized{}, broadcaster_matches{}, live_destination{};
    bool operator==(const ProviderProof&) const = default;
  };
  struct DiscordProof {
    bool application_registered{}, runtime_connected{}, native_admission_ready{};
  };
  struct JoinOffer {
    // Local scope only. These values are never sent to Discord as a join secret.
    std::uint64_t room_generation{};
    Clock::time_point authorized_until{};
  };
  struct Ticket {
    Provider provider{};
    std::uint64_t room{}, connection{}, serial{};
    bool operator==(const Ticket&) const = default;
  };
  struct CatalogChoice {
    std::uint32_t local_id{};
    std::string_view public_label{};
  };
  struct PollChoice {
    std::uint32_t local_id{};
    std::string public_label;
  };
  struct PollRequest {
    Ticket ticket;
    Poll topic{};
    std::string_view question;
    std::uint16_t twitch_seconds{};
    std::array<PollChoice,5> choices;
    unsigned count{};
  };
  void Configure(Options values) {
    if (values.privacy!=options_.privacy || values.twitch!=options_.twitch ||
        values.youtube!=options_.youtube) {
      polls_={};
    }
    if (!values.discord || !values.discordJoin) share_join_=false;
    options_=values;
    baseline_.Configure(values);
  }
  bool Transition(std::uint64_t generation) {
    if (!baseline_.Transition(generation)) return false;
    generation_=generation;
    proof_.reset();
    polls_={};
    share_join_=false;
    return true;
  }
  bool ObserveRoom(RoomProof proof, Clock::time_point now) {
    if (!generation_ || proof.room.generation!=generation_ ||
        proof.observed==Clock::time_point{} || !Fresh(proof.observed,now) ||
        (proof_ && proof.observed<=proof_->observed)) return false;
    const bool expired=proof_ && !Fresh(proof_->observed, now);
    proof_=proof;
    if (expired || !proof.waiting_lobby || !SafeRoom(proof.room)) {
      polls_={};
      share_join_=false;
    }
    return true;
  }
  bool ObserveProvider(Provider p, ProviderProof proof) {
    const auto k=Index(p);
    if (!k || !proof.generation || proof.generation<provider_[*k].generation) return false;
    if (provider_[*k]!=proof) {
      // Never restore liveness/credentials in the old generation after revocation.
      if (proof.generation==provider_[*k].generation &&
          ((!provider_[*k].transport&&proof.transport) ||
           (!provider_[*k].authorized&&proof.authorized) ||
           (!provider_[*k].broadcaster_matches&&proof.broadcaster_matches) ||
           (!provider_[*k].live_destination&&proof.live_destination))) return false;
      polls_[*k].reset();
      provider_[*k]=proof;
    }
    return true;
  }
  void ObserveDiscord(DiscordProof proof) {
    if (!proof.runtime_connected || !proof.application_registered ||
        !proof.native_admission_ready) share_join_=false;
    discord_=proof;
  }
  std::string_view DesiredPresence() const {
    if (!discord_.application_registered || !discord_.runtime_connected) return {};
    // Never carry room or user metadata in the base presence payload.
    return baseline_.Presence();
  }
  bool EnableRoomJoin(std::uint64_t expected_room, bool host_confirmed, Clock::time_point now) {
    if (!host_confirmed || expected_room!=generation_ || !RoomFresh(now) ||
        !discord_.native_admission_ready || DesiredPresence().empty() ||
        !baseline_.AllowDiscordJoin(proof_->room,true)) return false;
    share_join_=true;
    return true;
  }
  void WithdrawRoomJoin() { share_join_=false; }
  std::optional<JoinOffer> DesiredJoin(Clock::time_point now) const {
    if (!share_join_ || !RoomFresh(now) || !discord_.native_admission_ready ||
        DesiredPresence().empty() || !baseline_.AllowDiscordJoin(proof_->room,true)) return {};
    return JoinOffer{generation_,proof_->observed+kMaxAge};
  }
  // One host confirmation creates one request. Options are bounded public
  // native catalog labels only; no lobby name, user text or provider metadata.
  std::optional<Ticket> BeginPoll(Provider provider, Poll question,
        std::span<const CatalogChoice> choices, bool host_confirmed, Clock::time_point now) {
    const auto k=Index(provider);
    if (k && polls_[*k] && !polls_[*k]->dispatched && !Fresh(polls_[*k]->queued,now))
      polls_[*k].reset();
    if (!host_confirmed || !k || polls_[*k] || serial_==UINT64_MAX ||
        !PollAllowed(*k,provider,question,now)) return {};
    if (choices.size()<2 || choices.size()>(provider==Provider::Twitch?5u:4u)) return {};
    const auto maxlen=provider==Provider::Twitch?25u:35u;
    for (unsigned i=0;i<choices.size();++i) {
      if (!choices[i].local_id || !PublicLabel(choices[i].public_label,maxlen)) return {};
      for (unsigned j=0;j<i;++j)
        if (choices[i].local_id==choices[j].local_id ||
            SameLabel(choices[i].public_label,choices[j].public_label)) return {};
    }
    PollRequest result{{provider,generation_,provider_[*k].generation,++serial_},
      question,question==Poll::NextTrack?"Which track should we race next?":"Which rules should we use next?",
      static_cast<std::uint16_t>(provider==Provider::Twitch?30:0),{},
      static_cast<unsigned>(choices.size())};
    for(unsigned i=0;i<choices.size();++i)
      result.choices[i]={choices[i].local_id,std::string(choices[i].public_label)};
    const auto ticket=result.ticket;
    polls_[*k]=Pending{std::move(result),now,std::nullopt,false};
    return ticket;
  }
  // Dispatch still does not send anything; adapter rechecks provider-side
  // account and destination immediately before beginning its one transport call.
  std::optional<PollRequest> TakePoll(Ticket ticket, Clock::time_point now) {
    auto* poll=Current(ticket,now);
    if (!poll || poll->dispatched || !Fresh(poll->queued,now)) return {};
    poll->dispatched=true;
    return poll->request;
  }
  // Provider adapter must independently match its response to the exact poll
  // created from this ticket. Unsolicited or ongoing tallies are not accepted.
  bool CompletePoll(Ticket ticket, unsigned winning_slot, bool provider_final_unique,
                    bool provider_poll_matches, Clock::time_point now) {
    auto* poll=Current(ticket,now);
    if (!poll || !poll->dispatched || poll->result || !provider_final_unique ||
        !provider_poll_matches || winning_slot>=poll->request.count) return false;
    poll->result=poll->request.choices[winning_slot].local_id;
    return true;
  }
  std::optional<std::uint32_t> ResultForHost(Ticket ticket,Clock::time_point now) {
    const auto* poll=Current(ticket,now);
    return poll?poll->result:std::nullopt;
  }
  // Only a new, explicit host action can consume a result. Caller must use
  // the ordinary native lobby settings validation, not send a console command.
  std::optional<std::uint32_t> HostConfirmWinner(Ticket ticket, bool confirmed,Clock::time_point now) {
    if (!confirmed) return {};
    const auto winner=ResultForHost(ticket,now);
    if (winner) CancelPoll(ticket);
    return winner;
  }
  bool HasDispatchedPoll(Ticket ticket,Clock::time_point now) {
    const auto* poll=Current(ticket,now);
    return poll&&poll->dispatched;
  }
  void CancelPoll(Ticket ticket) {
    const auto k=Index(ticket.provider);
    if (k && polls_[*k] && polls_[*k]->request.ticket==ticket) polls_[*k].reset();
  }
 private:
  static constexpr auto kMaxAge=std::chrono::milliseconds(1500);
  static bool Fresh(Clock::time_point then, Clock::time_point now) {
    return now>=then && now-then<=kMaxAge;
  }
  static std::optional<unsigned> Index(Provider provider) {
    switch(provider) {
      case Provider::Twitch:return 0;
      case Provider::YouTube:return 1;
      default:return {};
    }
  }
  static bool SafeRoom(Policy::Room room) {
    return room.verified && room.localHost && room.privateRoom && room.casual && room.rankingExcluded;
  }
  bool RoomFresh(Clock::time_point now) const {
    return proof_ && Fresh(proof_->observed,now) && proof_->waiting_lobby && SafeRoom(proof_->room);
  }
  static bool PublicLabel(std::string_view label,unsigned limit) {
    if (label.empty() || label.size()>limit || label.front()==' ' || label.back()==' ') return false;
    // Conservative ASCII subset for the game's English stock catalog. Do not
    // forward markup, links, control characters or arbitrary player strings.
    for (const unsigned char c:label)
      if (!((c>='0'&&c<='9') || (c>='A'&&c<='Z') || (c>='a'&&c<='z') ||
            c==' ' || c=='-' || c=='\'' || c=='(' || c==')')) return false;
    return true;
  }
  static bool SameLabel(std::string_view a,std::string_view b) {
    if (a.size()!=b.size()) return false;
    auto fold=[](char c){return c>='A'&&c<='Z'?char(c+'a'-'A'):c;};
    for(unsigned i=0;i<a.size();++i) if(fold(a[i])!=fold(b[i])) return false;
    return true;
  }
  bool PollAllowed(unsigned k,Provider provider,Poll question,Clock::time_point now) const {
    const auto& a=provider_[k];
    return a.generation && a.transport && a.authorized && a.broadcaster_matches &&
        a.live_destination && RoomFresh(now) && baseline_.AllowPoll(provider,question,proof_->room);
  }
  struct Pending {
    PollRequest request;
    Clock::time_point queued;
    std::optional<std::uint32_t> result;
    bool dispatched;
  };
  Pending* Current(Ticket ticket, Clock::time_point now) {
    const auto k=Index(ticket.provider);
    if (!k || !polls_[*k] || polls_[*k]->request.ticket!=ticket ||
        provider_[*k].generation!=ticket.connection || generation_!=ticket.room) return nullptr;
    auto& p=*polls_[*k];
    if (!PollAllowed(*k,ticket.provider,p.request.topic,now)) {
      polls_[*k].reset(); return nullptr;
    }
    return &p;
  }
  Policy baseline_;
  Options options_{};
  std::uint64_t generation_{},serial_{};
  std::optional<RoomProof> proof_;
  std::array<ProviderProof,2> provider_{};
  std::array<std::optional<Pending>,2> polls_{};
  DiscordProof discord_{};
  bool share_join_{};
};
}

