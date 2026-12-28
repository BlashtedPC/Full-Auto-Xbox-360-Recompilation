#pragma once
#include <cstdint>
#include <mutex>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
namespace full_auto::music_guide {
enum class Kind { track, playlist, shuffle, off };
enum class Phase { unavailable, off, preparing, music_quiet_requested, playing, restoring, failed };
struct Selection {Kind kind{};unsigned index{};friend bool operator==(Selection,Selection)=default;};
struct Library {
  std::uint64_t revision{};
  std::vector<std::string> tracks, playlists;
};
struct Snapshot {
  Phase phase=Phase::unavailable;
  std::uint64_t owner{},session{},sequence{};
  std::shared_ptr<const Library> library;
  std::optional<Selection> current;
  std::string current_label;
  std::uint64_t binding_serial{}; // assigned by the visible Guide port only
};
struct Command { std::uint64_t owner{},session{},revision{},sequence{}; Selection selection; };
class Mailbox {
 public:
  // Producer is the title's authorized owning-profile cache on its audio lane.
  bool PublishLibrary(std::uint64_t owner,std::uint64_t session,Library library){
    std::lock_guard lock(m_);
    if(!owner||!session||!library.revision||!Okay(library.tracks,256)||!Okay(library.playlists,64))return false;
    if(session<last_session_||(session==last_session_&&
       (!view_.library||owner!=view_.owner||library.revision<=view_.library->revision)))return false;
    last_session_=session;
    if(view_.session!=session){
      command_.reset();view_={};view_.owner=owner;view_.session=session;view_.phase=Phase::off;
    }
    command_.reset();
    view_.library=std::make_shared<const Library>(std::move(library));
    return true;
  }
  void Revoke(){
    std::lock_guard lock(m_);
    command_.reset();
    view_={}; // Last session remains fenced, even with no published view.
  }
  bool Submit(std::uint64_t owner,std::uint64_t session,std::uint64_t revision,Selection selection){
    std::lock_guard lock(m_);
    if(!Same(owner,session)||revision!=view_.library->revision)return false;
    // Only opaque selected-list indices cross threads. Never accept a UI-supplied path.
    const auto valid=selection.kind==Kind::off?selection.index==0:
      selection.kind==Kind::track?selection.index<view_.library->tracks.size():
      selection.kind==Kind::playlist?selection.index<view_.library->playlists.size():
      selection.kind==Kind::shuffle?selection.index==0&&!view_.library->tracks.empty():false;
    if(!valid||sequence_==UINT64_MAX)return false;
    command_=Command{owner,session,revision,++sequence_,selection};
    return true;
  }
  std::optional<Command> Read(std::uint64_t owner,std::uint64_t session){
    std::lock_guard lock(m_);
    if(!Same(owner,session)||!command_||command_->revision!=view_.library->revision)return {};
    return std::exchange(command_,std::nullopt);
  }
  bool Report(const Command& command,Phase phase,std::optional<Selection> playing={}){
    std::lock_guard lock(m_);
    if(!Same(command.owner,command.session)||command.sequence!=sequence_||command.revision!=view_.library->revision||
       (phase==Phase::playing&&!playing))return false;
    if(playing&&*playing!=command.selection)return false;
    view_.sequence=command.sequence;
    view_.current=playing;
    view_.current_label=playing?Label(*playing):std::string{};
    view_.phase=phase;
    return true;
  }
  Snapshot ReadForViewer(std::uint64_t owner,std::uint64_t session)const{
    std::lock_guard lock(m_);
    return Same(owner,session)?view_:Snapshot{};
  }
 private:
  mutable std::mutex m_;
  Snapshot view_{};
  std::optional<Command> command_;
  std::uint64_t sequence_{},last_session_{};
  bool Same(std::uint64_t o,std::uint64_t e) const {return view_.library&&o&&e&&o==view_.owner&&e==view_.session;}
  std::string Label(Selection s) const {
    if(s.kind==Kind::shuffle)return "Shuffle";
    const auto& list=s.kind==Kind::track?view_.library->tracks:view_.library->playlists;
    return s.kind==Kind::off||s.index>=list.size()?std::string{}:list[s.index];
  }
  static bool Okay(const std::vector<std::string>& list,std::size_t max){
    if(list.size()>max)return false;
    for(const auto& label:list){
      if(label.empty()||label.size()>144)return false;
      for(auto ch:label)if(static_cast<unsigned char>(ch)<32||ch=='/'||ch=='\\'||ch==':')return false;
    }
    return true;
  }
};
}
