#pragma once

#include <array>
#include <cstdint>

#include "jinggua/application/divination_session.h"
#include "jinggua/application/history_store.h"
#include "jinggua/application/input_event.h"

namespace jinggua::palm {

enum class Page {
  Coins, Blocks, Card, Details, Code, Gallery, History, Past, PastCode, Menu, Confirm
};
enum class Phase { Ready, Moving, Rolling, Falling, Showing };
enum class Choice { Resume, Reset, Gallery, History, Theme, Sound, Rule, Switch, Count };
enum class Answer { None, Yes, Smile, No };

struct Blocks {
  bool triple{false};
  bool done{false};
  uint8_t count{0};
  std::array<Answer, 3> answers{};
  std::array<bool, 2> flat{true, false};

  Answer last() const { return count ? answers[count - 1] : Answer::None; }
  void toss(bool left, bool right);
  void reset();
};

struct PreferencesData {
  bool light{false};
  bool sound{true};
  uint64_t seen{0};
  bool has(uint8_t id) const {
    return id && id <= 64 && (seen & (uint64_t{1} << (id - 1)));
  }
  void collect(uint8_t id) {
    if (id && id <= 64) seen |= uint64_t{1} << (id - 1);
  }
};

// The display observes this model. Rendering never consumes randomness or
// commits a roll. An IMU gesture or keypress can own only one roll at a time.
class Pocket {
 public:
  Pocket(application::RandomProvider& random, application::HistoryStore& history)
      : random_(random), history_(history), session_(random) {}

  void begin(PreferencesData initial);
  void input(application::InputEvent event, uint32_t now);
  void gesture(bool shaking, bool landed, uint32_t now);
  void tick(uint32_t now);
  void releaseA() { flipped_ = false; }

  Page page() const { return page_; }
  Phase phase() const { return phase_; }
  bool busy() const { return phase_ != Phase::Ready; }
  bool automatic() const { return automatic_; }
  bool canShake() const;
  bool flipped() const { return flipped_; }
  bool saved() const { return saved_; }
  uint32_t elapsed(uint32_t now) const { return now - started_; }
  uint32_t fallMs() const { return automatic_ ? 685U : 816U; }
  bool isBlock() const { return mode_ == Page::Blocks; }
  const Blocks& blocks() const { return blocks_; }
  const PreferencesData& settings() const { return settings_; }
  const application::DivinationSession& session() const { return session_; }
  const domain::HistoryRecord& record() const;
  std::size_t historyCount() const { return history_.count(); }
  std::size_t historyIndex() const { return historyIndex_; }
  Choice choice() const { return choice_; }
  uint8_t album() const { return album_; }
  bool face(unsigned i) const;
  uint8_t visibleLines() const;
  bool ruleLocked() const { return blocks_.count != 0; }

 private:
  void enter(Phase phase, uint32_t now);
  void launch(uint32_t now);
  void finish(uint32_t now);
  void choose();
  void readHistory(std::size_t index);
  void resume();
  void restart();

  application::RandomProvider& random_;
  application::HistoryStore& history_;
  application::DivinationSession session_;
  PreferencesData settings_{};
  Blocks blocks_{};
  Page page_{Page::Coins};
  Page mode_{Page::Coins};
  Page beforeMenu_{Page::Coins};
  Choice choice_{Choice::Resume};
  Phase phase_{Phase::Ready};
  bool automatic_{false};
  bool flipped_{false};
  bool saved_{true};
  uint32_t started_{0};
  uint8_t album_{1};
  std::size_t historyIndex_{0};
  domain::HistoryRecord current_{};
  domain::HistoryRecord past_{};
};

}  // namespace jinggua::palm
