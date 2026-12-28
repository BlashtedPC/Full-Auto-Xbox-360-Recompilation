#pragma once
#include "poll_codec.h"
#include <functional>
#include <vector>

namespace full_auto::streamer {
enum class PollUiPhase { Unavailable, Ready, Posting, Active, WaitingResult, Suggestion, Rejected };
struct PollUiView {
  PollUiPhase phase=PollUiPhase::Unavailable;
  std::string public_suggestion; // approved public catalog label only
};
struct PollCatalogItem {
  std::uint32_t local_id{};
  SocialGate::Poll topic{};
  std::string label;
  bool operator==(const PollCatalogItem&) const=default;
};
struct PollLinkFact {
  LinkedPollSession scope;
  SocialGate::ProviderProof link;
};
struct PollReplyEnvelope {
  // These fields come from the trusted transport ledger, not remote JSON.
  SocialGate::Ticket ticket;
  PollOp op{};
  LinkedPollSession captured;
  unsigned http_status{};
  std::string_view body;
};

class PollTransport {
 public:
  virtual ~PollTransport()=default;
  // No implementation in the product/default configuration. Approved future
  // transports must revalidate the out-of-band scope before sending *anything*.
  // True means queued, not that the service accepted; the response is separate.
  virtual bool Queue(const ProviderFrame&,const LinkedPollSession&) noexcept=0;
};

class PollHostAdapter final {
 public:
  using P=SocialGate::Provider;
  using Q=SocialGate::Poll;
  using At=Clock::time_point;
  explicit PollHostAdapter(PollTransport* approved=nullptr):codec_(gate_),transport_(approved) {}
  PollHostAdapter(const PollHostAdapter&)=delete;
  PollHostAdapter& operator=(const PollHostAdapter&)=delete;

  void SetOptIn(bool privacy,bool twitch,bool youtube,At now) {
    privacy_=privacy;twitch_=twitch;youtube_=youtube;
    gate_.Configure(Options{privacy,false,false,twitch,youtube,false});
    Sync(now);
  }
  // Feed only an independently observed native title room generation;
  // never convert a public directory row or local UI status into authority.
  bool EnterNativeGeneration(std::uint64_t next,At now) {
    if(!gate_.Transition(next))return false;
    generation_=next;
    native_proof_.reset();
    links_={};
    Sync(now);
    return true;
  }
  bool ObserveNativeRoom(SocialGate::RoomProof proof,At now) {
    if(!gate_.ObserveRoom(proof,now))return false;
    native_proof_=proof;
    Sync(now);
    return true;
  }
  // Catalog is an independent title-supplied list. Host/UI supplies only IDs.
  bool InstallNativePublicCatalog(std::uint64_t revision,std::vector<PollCatalogItem> items) {
    if(!revision||revision<=catalog_revision_||items.empty()||items.size()>128)return false;
    for(std::size_t a=0;a<items.size();++a) {
      const auto& item=items[a];
      if(!item.local_id||item.label.empty()||item.label.size()>25||
         (item.topic!=Q::NextTrack&&item.topic!=Q::NextRules))return false;
      for(const unsigned char c:item.label)
        if(!((c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z')||
             c==' '||c=='-'||c=='\''||c=='('||c==')'))return false;
      for(std::size_t b=0;b<a;++b)
        if(items[b].local_id==item.local_id)return false;
    }
    for(unsigned k=0;k<rows_.size();++k)Reset(k);
    catalog_revision_=revision;
    catalog_=std::move(items);
    return true;
  }
  bool ObserveLinkedProvider(P provider,std::optional<PollLinkFact> proof,At now) {
    const auto k=Index(provider);if(!k)return false;
    auto& current=links_[*k];
    if(!proof) {
      blocked_[*k]=std::max(blocked_[*k],seen_link_epoch_[*k]);current.reset();
      Reset(*k);return true;
    }
    const auto& s=proof->scope;
    const auto& a=proof->link;
    if(s.provider!=provider||!a.generation||s.connection!=a.generation||
       s.room!=generation_||!s.room||a.generation<seen_link_epoch_[*k]||
       a.generation<=blocked_[*k])return false;
    seen_link_epoch_[*k]=a.generation;
    if(!s.authorized_destination||s.account_id.empty()||
       (provider==P::YouTube&&s.live_chat_id.empty())||
       !a.transport||!a.authorized||!a.broadcaster_matches||!a.live_destination) {
      blocked_[*k]=a.generation;current.reset();Reset(*k);return false;
    }
    if(current&&current->scope!=s&&current->scope.connection==s.connection) {
      blocked_[*k]=std::max(blocked_[*k],s.connection);
      current.reset();Reset(*k);return false;
    }
    if(!gate_.ObserveProvider(provider,a))return false;
    if(current&&current->scope!=s)Reset(*k);
    current=std::move(proof);
    Sync(now);
    return true;
  }
  PollUiView View(P provider,At now) {
    auto k=Index(provider);if(!k)return {};
    Sync(now);
    if(!Usable(*k,now))return {};
    const auto& row=rows_[*k];
    if(!row.ticket)return {row.rejected?PollUiPhase::Rejected:PollUiPhase::Ready,{}};
    if(row.phase==PollUiPhase::Suggestion) {
      const auto winner=codec_.CandidateForHost(*row.ticket,links_[*k]->scope,now);
      if(!winner) { Reset(*k);return {PollUiPhase::Ready,{}}; }
      const auto* permitted=Catalog(*winner,row.topic);
      if(!permitted){Reset(*k);return {PollUiPhase::Ready,{}};}
      return {PollUiPhase::Suggestion,permitted->label};
    }
    return {row.phase,{}};
  }
  // UI presses are confirmation-bound and cannot submit strings or provider IDs.
  bool HostStart(P provider,Q topic,std::span<const std::uint32_t> ids,
                 bool explicitly_confirmed,At now) {
    auto k=Index(provider);if(!k||!explicitly_confirmed||ids.size()<2||ids.size()>4)return false;
    Sync(now);
    if(!Usable(*k,now)||rows_[*k].ticket)return false;
    std::array<SocialGate::CatalogChoice,4> choices{};
    for(unsigned i=0;i<ids.size();++i) {
      const auto* item=Catalog(ids[i],topic);if(!item)return false;
      choices[i]={item->local_id,item->label};
    }
    const auto& scope=links_[*k]->scope;
    const auto frame=codec_.Create(scope,topic,std::span(choices).first(ids.size()),true,now);
    if(!frame)return false;
    if(!transport_->Queue(*frame,scope)){codec_.Cancel(frame->ticket);rows_[*k].rejected=true;return false;}
    rows_[*k]={frame->ticket,frame->op,topic,PollUiPhase::Posting,now,false};
    return true;
  }
  // A response callback for a foreign or expired request cannot influence the
  // current row, even if its JSON would otherwise describe a valid result.
  bool Receive(const PollReplyEnvelope& e,At now) {
    const auto k=Index(e.ticket.provider);if(!k)return false;
    Sync(now);
    auto& row=rows_[*k];
    if(!Usable(*k,now)||!row.ticket||*row.ticket!=e.ticket||row.op!=e.op||
       e.captured!=links_[*k]->scope)return false;
    const auto& current=links_[*k]->scope;
    if(row.phase==PollUiPhase::Posting) {
      if(!codec_.AcceptCreate(e.ticket,e.op,current,e.http_status,e.body,now)){Reject(*k);return false;}
      row.phase=PollUiPhase::Active;row.at=now;return true;
    }
    if(row.phase==PollUiPhase::WaitingResult) {
      if(!codec_.AcceptFinal(e.ticket,e.op,current,e.http_status,e.body,now)){Reject(*k);return false;}
      row.phase=PollUiPhase::Suggestion;row.at=now;return true;
    }
    return false;
  }
  bool HostGetFinal(P provider,bool explicitly_confirmed,At now) {
    const auto k=Index(provider);if(!k||!explicitly_confirmed)return false;
    Sync(now);
    auto& row=rows_[*k];
    if(!Usable(*k,now)||!row.ticket||row.phase!=PollUiPhase::Active)return false;
    const auto& scope=links_[*k]->scope;
    const auto frame=codec_.Followup(*row.ticket,scope,true,now);
    if(!frame)return false;
    if(!transport_->Queue(*frame,scope)){Reject(*k);return false;}
    row.phase=PollUiPhase::WaitingResult;row.at=now;row.op=frame->op;
    return true;
  }
  // Only this explicit action ever returns a native catalog ID. It still
  // cannot write any settings; normal native settings validate and apply it.
  std::optional<std::uint32_t> HostAccept(P provider,bool explicitly_confirmed,At now) {
    const auto k=Index(provider);if(!k||!explicitly_confirmed)return {};
    Sync(now);
    auto& row=rows_[*k];
    if(!Usable(*k,now)||!row.ticket||row.phase!=PollUiPhase::Suggestion)return {};
    const auto& scope=links_[*k]->scope;
    const auto id=codec_.CandidateForHost(*row.ticket,scope,now);
    if(!id||!Catalog(*id,row.topic)){Reset(*k);return {};}
    const auto approved=codec_.HostConfirm(*row.ticket,scope,true,now);
    Reset(*k);
    return approved;
  }
  // Cancel local state only; no automatic provider close or retry.
  void HostCancel(P provider) {
    if(const auto k=Index(provider))Reset(*k);
  }

 private:
  struct Row {
    std::optional<SocialGate::Ticket> ticket;
    PollOp op{};
    Q topic{};
    PollUiPhase phase=PollUiPhase::Ready;
    At at{};
    bool rejected{};
  };
  static std::optional<unsigned> Index(P p) {
    switch(p){case P::Twitch:return 0;case P::YouTube:return 1;default:return {};}
  }
  const PollCatalogItem* Catalog(std::uint32_t id,Q topic) const {
    for(const auto& x:catalog_)if(x.local_id==id&&x.topic==topic)return &x;
    return nullptr;
  }
  bool Usable(unsigned k,At now) const {
    if(!transport_||!catalog_revision_||!privacy_||!(k==0?twitch_:youtube_)||
       !links_[k]||!native_proof_||links_[k]->scope.room!=generation_||
       !native_proof_->waiting_lobby||now<native_proof_->observed||
       now-native_proof_->observed>std::chrono::milliseconds(1500))return false;
    const auto& p=native_proof_->room;
    return p.generation==generation_&&p.verified&&p.localHost&&p.privateRoom&&p.casual&&p.rankingExcluded;
  }
  void Reset(unsigned k) {
    if(rows_[k].ticket)codec_.Cancel(*rows_[k].ticket);
    rows_[k]={};
  }
  void Reject(unsigned k){Reset(k);rows_[k].rejected=true;}
  void Sync(At now) {
    for(unsigned k=0;k<rows_.size();++k) {
      if(!Usable(k,now)){Reset(k);continue;}
      codec_.ReconcileSession(links_[k]->scope,now);
      auto& r=rows_[k];
      if(r.ticket&&!gate_.HasDispatchedPoll(*r.ticket,now))Reject(k);
    }
  }
  SocialGate gate_;
  ScopedPollCodec codec_;
  PollTransport* const transport_;
  std::uint64_t generation_{},catalog_revision_{};
  std::optional<SocialGate::RoomProof> native_proof_;
  std::array<std::optional<PollLinkFact>,2> links_{};
  std::array<std::uint64_t,2> blocked_{},seen_link_epoch_{};
  std::array<Row,2> rows_{};
  std::vector<PollCatalogItem> catalog_;
  bool privacy_{},twitch_{},youtube_{};
};
}

