#pragma once
#include "pause_actions_identity.h"

namespace full_auto::menu {
class PauseRows {
 public:
  using Row = pause_resume_qa::PauseRowBuild;
  using Action = pause_resume_qa::Action;

  template<class Word>
  bool Bind(Word word, std::uint32_t pc, std::uint32_t receiver,
            std::uint32_t root, std::uint32_t out, std::uint32_t result,
            std::uint32_t thread) {
    const auto action = pause_resume_qa::SelectableActionAt(pc);
    if (!action) return false;
    if (*action == Action::resume) {
      rows_ = {};
      if (generation_ == UINT64_MAX) return false;
      ++generation_;
    } else if (!rows_[0] || rows_[0]->proof.receiver != receiver ||
               rows_[0]->proof.root != root ||
               !pause_resume_qa::IsCurrentPauseSelectable(word, *rows_[0], thread, generation_)) {
      return false;
    }
    const auto index = static_cast<unsigned>(*action);
    const auto row = pause_resume_qa::BindPauseSelectable(word, pc, receiver, root, out, result, thread, generation_);
    if (!row || rows_[index]) { rows_ = {}; return false; }
    for (const auto& old : rows_) {
      if (old && (old->proof.child == row->proof.child || old->vector_offset == row->vector_offset)) {
        rows_ = {};
        return false;
      }
    }
    rows_[index] = row;
    return true;
  }

  template<class Word>
  std::optional<Row> Lookup(Word word, Action action, std::uint32_t receiver, std::uint32_t thread) const {
    const auto i = static_cast<unsigned>(action);
    if (i >= rows_.size() || !rows_[0] || !rows_[i] || rows_[i]->proof.receiver != receiver ||
        !pause_resume_qa::IsCurrentPauseSelectable(word, *rows_[0], thread, generation_) ||
        !pause_resume_qa::IsCurrentPauseSelectable(word, *rows_[i], thread, generation_)) return {};
    return rows_[i];
  }

  void Invalidate() { rows_ = {}; }

 private:
  std::array<std::optional<Row>,4> rows_{};
  std::uint64_t generation_ = 0;
};
}
