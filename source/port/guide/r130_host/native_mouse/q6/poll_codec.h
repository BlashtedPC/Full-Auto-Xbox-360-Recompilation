#pragma once
#include "social_gate.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <stdexcept>
#include <unordered_set>
#include <vector>

namespace full_auto::streamer {
using PollJson=nlohmann::json;

// Trust comes from a future provider adapter. This proof is captured out of
// band, never decoded from response JSON or built from names/lobby text.
struct LinkedPollSession {
  SocialGate::Provider provider{};
  std::uint64_t room{}, connection{};
  std::string account_id, live_chat_id;
  bool authorized_destination{};
  bool operator==(const LinkedPollSession&) const = default;
};
enum class PollOp { TwitchCreate, TwitchRead, YouTubeCreate, YouTubeClose };
struct ProviderFrame {
  SocialGate::Ticket ticket;
  PollOp op{};
  enum class Method { Get, Post } method{};
  std::string_view host;
  std::string route;
  std::string body;
};

// Off-line framing/state machine. No actual transport, credentials, TLS or SDK.
// Serialize with the SocialGate and current, independently attested provider
// session. The caller associates each response to its own outstanding frame.
class ScopedPollCodec final {
 public:
  using Provider=SocialGate::Provider;
  using Poll=SocialGate::Poll;
  using Ticket=SocialGate::Ticket;
  explicit ScopedPollCodec(SocialGate& gate):gate_(gate) {}
  ScopedPollCodec(const ScopedPollCodec&)=delete;
  ScopedPollCodec& operator=(const ScopedPollCodec&)=delete;

  std::optional<ProviderFrame> Create(const LinkedPollSession& session,Poll topic,
      std::span<const SocialGate::CatalogChoice> choices,bool host_confirmed,Clock::time_point now) {
    const auto k=Index(session.provider);
    if(!k)return {};
    ReconcileSession(session,now);
    if(!Valid(session)||choices.size()<2||choices.size()>4||pending_[*k])return {};
    auto t=gate_.BeginPoll(session.provider,topic,choices,host_confirmed,now);
    if(!t)return {};
    try {
      auto req=gate_.TakePoll(*t,now);
      if(!req || !Matches(*t,session)) { gate_.CancelPoll(*t);return {}; }
      PollJson options=PollJson::array();
      for(unsigned i=0;i<req->count;++i) {
        const auto& label=req->choices[i].public_label;
        // Use the common 25-character conservative limit on both platforms.
        if(label.size()>25){gate_.CancelPoll(*t);return {};}
        options.push_back(session.provider==Provider::Twitch?PollJson{{"title",label}}:
                                                             PollJson{{"optionText",label}});
      }
      ProviderFrame f{*t,PollOp::TwitchCreate,ProviderFrame::Method::Post,"api.twitch.tv","/helix/polls",{}};
      if(session.provider==Provider::Twitch) {
        f.body=PollJson{{"broadcaster_id",session.account_id},{"title",req->question},
            {"choices",options},{"duration",req->twitch_seconds},{"channel_points_voting_enabled",false}}.dump();
      } else {
        f.op=PollOp::YouTubeCreate; f.host="youtube.googleapis.com";
        f.route="/youtube/v3/liveChat/messages?part=snippet,id"
            "&fields=kind,id,snippet(liveChatId,type,pollDetails)";
        const PollJson details={{"metadata",{{"questionText",req->question},{"options",options}}}};
        f.body=PollJson{{"snippet",{{"liveChatId",session.live_chat_id},
                                  {"type","pollEvent"},{"pollDetails",details}}}}.dump();
      }
      Pending p{session,std::move(*req),f.op,Stage::Creating,now,now,{},{}}; pending_[*k]=std::move(p);
      return f;
    } catch (...) {gate_.CancelPoll(*t);return {};}
  }

  bool AcceptCreate(Ticket t,PollOp sent,const LinkedPollSession& current,unsigned status,
                    std::string_view body,Clock::time_point now) {
    auto* p=Get(t,current,now);
    if(!p||p->stage!=Stage::Creating||p->op!=sent)return false;
    if(status!=200)return Fail(t);
    auto rsp=Decode(*p,body,false);
    if(!rsp)return Fail(t);
    p->remote_id=std::move(rsp->id);
    p->choice_ids=std::move(rsp->choice_ids);
    p->stage=Stage::Active;p->at=now;
    return true;
  }
  std::optional<ProviderFrame> Followup(Ticket t,const LinkedPollSession& current,
                                       bool host_confirmed,Clock::time_point now) {
    auto* p=Get(t,current,now);
    if(!host_confirmed||!p||p->stage!=Stage::Active)return {};
    ProviderFrame f{t,PollOp::TwitchRead,ProviderFrame::Method::Get,"api.twitch.tv",{},{}};
    if (t.provider==Provider::Twitch) {
      if(now<p->at+std::chrono::seconds(p->request.twitch_seconds))return {};
      f.route="/helix/polls?broadcaster_id="+current.account_id+"&id="+p->remote_id;
    } else {
      f.op=PollOp::YouTubeClose; f.host="youtube.googleapis.com";
      f.method=ProviderFrame::Method::Post;
      f.route="/youtube/v3/liveChat/messages/transition?id="+p->remote_id+
          "&status=closed&part=snippet,id&fields=kind,id,snippet(liveChatId,type,pollDetails)";
    }
    p->op=f.op;p->at=now;p->stage=Stage::Reading;
    return f;
  }
  bool AcceptFinal(Ticket t,PollOp sent,const LinkedPollSession& current,unsigned status,
                    std::string_view body,Clock::time_point now) {
    auto* p=Get(t,current,now);
    if(!p||p->stage!=Stage::Reading||p->op!=sent)return false;
    if(status!=200)return Fail(t);
    const auto result=Decode(*p,body,true);
    if(!result||result->id!=p->remote_id||result->choice_ids!=p->choice_ids)return Fail(t);
    const auto end=result->votes.begin()+p->request.count;
    const auto best=std::max_element(result->votes.begin(),end);
    if(*best==0||std::count(result->votes.begin(),end,*best)!=1)return Fail(t);
    if(!gate_.CompletePoll(t,static_cast<unsigned>(best-result->votes.begin()),true,true,now))return Fail(t);
    p->stage=Stage::Review;p->at=now;
    return true;
  }
  std::optional<std::uint32_t> CandidateForHost(Ticket t,const LinkedPollSession& current,
                                                Clock::time_point now) {
    const auto* p=Get(t,current,now);
    return p&&p->stage==Stage::Review?gate_.ResultForHost(t,now):std::nullopt;
  }
  std::optional<std::uint32_t> HostConfirm(Ticket t,const LinkedPollSession& current,
                                          bool confirmed,Clock::time_point now) {
    if(!confirmed||!CandidateForHost(t,current,now))return {};
    const auto winner=gate_.HostConfirmWinner(t,true,now);
    if(winner)pending_[*Index(t.provider)].reset();
    return winner;
  }
  // Feed provider sign-out/live-broadcast changes as well as user actions.
  // The snapshot supplied here (or to Get) must be the current local link
  // authority, not an old reply's identity or a payload-provided ID.
  void ReconcileSession(const LinkedPollSession& current,Clock::time_point now) {
    const auto k=Index(current.provider);
    if(!k)return;
    Prune(*k,now);
    if(pending_[*k]&&(!Valid(current)||pending_[*k]->session!=current))
      Fail(pending_[*k]->request.ticket);
  }
  void Cancel(Ticket t) { (void)Fail(t); }

 private:
  enum class Stage { Creating, Active, Reading, Review };
  struct Pending {
    LinkedPollSession session;
    SocialGate::PollRequest request;
    PollOp op;
    Stage stage;
    Clock::time_point created,at;
    std::string remote_id;
    std::array<std::string,4> choice_ids;
  };
  struct Decoded {
    std::string id;
    std::array<std::string,4> choice_ids;
    std::array<std::uint64_t,4> votes{};
  };
  static std::optional<unsigned> Index(Provider p) {
    switch(p){case Provider::Twitch:return 0;case Provider::YouTube:return 1;default:return {};}
  }
  static bool Identifier(std::string_view s) {
    if(s.empty()||s.size()>128)return false;
    return std::all_of(s.begin(),s.end(),[](unsigned char c){
      return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';
    });
  }
  static bool Decimal(std::string_view s) {
    return !s.empty()&&(s.size()==1||s.front()!='0')&&
           std::all_of(s.begin(),s.end(),[](unsigned char c){return c>='0'&&c<='9';});
  }
  static bool Valid(const LinkedPollSession& s) {
    return s.room&&s.connection&&s.authorized_destination&&Identifier(s.account_id)&&
      (s.provider==Provider::Twitch?s.account_id.size()<=32&&s.account_id!="0"&&Decimal(s.account_id)&&s.live_chat_id.empty():
       s.provider==Provider::YouTube&&Identifier(s.live_chat_id));
  }
  static bool Matches(Ticket t,const LinkedPollSession& s) {
    return t.provider==s.provider&&t.room==s.room&&t.connection==s.connection;
  }
  void Prune(unsigned k,Clock::time_point now) {
    if(!pending_[k])return;
    const auto& p=*pending_[k];
    const bool needs_reply=p.stage==Stage::Creating||p.stage==Stage::Reading;
    if(now<p.at||now-p.created>std::chrono::minutes(5)||
       (needs_reply&&now-p.at>std::chrono::seconds(8))||
       (p.stage==Stage::Review&&now-p.at>std::chrono::seconds(45))||
       !gate_.HasDispatchedPoll(p.request.ticket,now)) {
      gate_.CancelPoll(p.request.ticket);pending_[k].reset();
    }
  }
  Pending* Get(Ticket t,const LinkedPollSession& session,Clock::time_point now) {
    const auto k=Index(t.provider);
    if(!k)return nullptr;
    Prune(*k,now);
    // A stale/foreign callback cannot cancel a newer request.
    if(!pending_[*k]||pending_[*k]->request.ticket!=t)return nullptr;
    // Reject requests and callbacks that no longer belong to this exact link
    // and destination, including account/Live Chat changes at the same epoch.
    if(!Valid(session)||!Matches(t,session)||pending_[*k]->session!=session){
      Fail(t); return nullptr;
    }
    return &*pending_[*k];
  }
  bool Fail(Ticket t) {
    const auto k=Index(t.provider);
    if(k&&pending_[*k]&&pending_[*k]->request.ticket==t) {
      gate_.CancelPoll(t);pending_[*k].reset();
    }
    return false;
  }
  static PollJson Parse(std::string_view body) {
    if(body.empty()||body.size()>24576)throw std::invalid_argument("poll size");
    using Event=PollJson::parse_event_t;
    std::vector<std::unordered_set<std::string>> objects;
    return PollJson::parse(body.begin(),body.end(),[&](int depth,Event event,PollJson& value) {
      if(depth>12)throw std::invalid_argument("poll nesting");
      if(event==Event::object_start)objects.emplace_back();
      else if(event==Event::key) {
        const auto& key=value.get_ref<const std::string&>();
        auto& seen=objects.back();
        if(key.size()>64||seen.size()>=96||!seen.insert(key).second)
          throw std::invalid_argument("poll duplicate or excessive keys");
      } else if(event==Event::object_end)objects.pop_back();
      return true;
    },true,false);
  }
  static const std::string& Field(const PollJson& o,const char* name) {
    return o.at(name).get_ref<const std::string&>();
  }
  static std::uint64_t Vote(const PollJson& j,bool youtube) {
    if(youtube) {
      const auto& s=j.get_ref<const std::string&>();
      std::uint64_t v{};
      if(!Decimal(s)||s.size()>19)throw std::invalid_argument("invalid tally");
      const auto e=std::from_chars(s.data(),s.data()+s.size(),v);
      if(e.ec!=std::errc{}||e.ptr!=s.data()+s.size()||v>INT64_MAX)throw std::invalid_argument("tally range");
      return v;
    }
    if(j.is_number_unsigned()) {
      const auto v=j.get<std::uint64_t>();
      if(v<=INT64_MAX)return v;
    } else if(j.is_number_integer()) {
      const auto v=j.get<std::int64_t>();
      if(v>=0)return static_cast<std::uint64_t>(v);
    }
    throw std::invalid_argument("invalid votes");
  }
  static std::optional<Decoded> Decode(const Pending& p,std::string_view body,bool final) {
    try {
      const auto root=Parse(body);
      const bool youtube=p.session.provider==Provider::YouTube;
      Decoded out;
      const PollJson* choices=nullptr;
      if(youtube) {
        if(Field(root,"kind")!="youtube#liveChatMessage")return {};
        out.id=Field(root,"id");
        const auto& snippet=root.at("snippet");
        if(Field(snippet,"liveChatId")!=p.session.live_chat_id||Field(snippet,"type")!="pollEvent")return {};
        const auto& detail=snippet.at("pollDetails");
        if(Field(detail,"status")!=(final?"closed":"active"))return {};
        const auto& metadata=detail.at("metadata");
        if(Field(metadata,"questionText")!=p.request.question)return {};
        choices=&metadata.at("options");
      } else {
        const auto& data=root.at("data");
        if(!data.is_array()||data.size()!=1)return {};
        const auto& poll=data.at(0);
        out.id=Field(poll,"id");
        if(Field(poll,"broadcaster_id")!=p.session.account_id||Field(poll,"title")!=p.request.question||
           Field(poll,"status")!=(final?"COMPLETED":"ACTIVE")||
           poll.at("channel_points_voting_enabled")!=false)return {};
        choices=&poll.at("choices");
      }
      if(!Identifier(out.id)||!choices->is_array()||choices->size()!=p.request.count)return {};
      for(unsigned i=0;i<p.request.count;++i) {
        const auto& choice=choices->at(i);
        if(Field(choice,youtube?"optionText":"title")!=p.request.choices[i].public_label)return {};
        if(!youtube) {
          out.choice_ids[i]=Field(choice,"id");
          if(!Identifier(out.choice_ids[i]))return {};
          for(unsigned j=0;j<i;++j)if(out.choice_ids[i]==out.choice_ids[j])return {};
          if(const auto extra=choice.find("channel_points_votes");
             extra!=choice.end()&&Vote(*extra,false)!=0)return {};
        }
        if(final)out.votes[i]=Vote(choice.at(youtube?"tally":"votes"),youtube);
      }
      return out;
    } catch (...) {return {};}
  }
  SocialGate& gate_;
  std::array<std::optional<Pending>,2> pending_{};
};
}

