#include "jinggua/application/ring_history_store.h"
#include "jinggua/domain/offline_hexagram_code.h"
#include "jinggua/palm/pocket.h"
#include "test_framework.h"
#include "test_support.h"

namespace {
using namespace jinggua::palm;
using E = jinggua::application::InputEvent;
using Side = jinggua::domain::CoinSide;
constexpr E a = E::PrimaryClick, b = E::SecondaryClick, hold = E::PrimaryLongPress;

std::vector<Side> sequence(unsigned code) {
  std::vector<Side> result;
  for (unsigned i = 0; i < 6; ++i) {
    const auto coins = coinsForTotal(static_cast<uint8_t>(6 + (code & 3))).coins;
    result.insert(result.end(), coins.begin(), coins.end());
    code >>= 2;
  }
  return result;
}

struct Trial {
  InMemorySlotStorage slots{4};
  jinggua::application::RingHistoryStore history{slots};
  SequenceRandomProvider random{sequence(740)};
  Pocket model{random, history};
  uint32_t now{0xfffffe00U};

  Trial() {
    history.begin();
    model.begin({});
  }
  void key(E event) { model.input(event, now); }
  void step(uint32_t ms) { model.tick(now += ms); }
  void finish() {
    for (int guard = 0; model.busy() && guard < 24; ++guard) {
      key(a);
      key(b);
      key(hold);
      model.gesture(true, true, now);
      step(1000);
    }
  }
  void menu(Choice item) {
    key(E::LongPress);
    for (int i = 0; i < static_cast<int>(item); ++i) key(b);
    key(a);
  }
};

void checkBlocks(TestRunner& runner) {
  for (int rule = 0; rule < 2; ++rule) {
    for (unsigned pattern = 0; pattern < 64; ++pattern) {
      Blocks blocks;
      blocks.triple = rule != 0;
      unsigned count = 0;
      bool ended = false;
      for (unsigned i = 0; i < 3; ++i) {
        const auto pair = (pattern >> (2 * i)) & 3;
        blocks.toss(pair & 2, pair & 1);
        if (!ended) {
          ++count;
          const bool yes = pair == 1 || pair == 2;
          ended = count == 3 || (rule ? !yes : pair != 3);
          EXPECT_EQ(runner, blocks.last(), yes ? Answer::Yes :
                    pair == 3 ? Answer::Smile : Answer::No);
        }
        EXPECT_EQ(runner, blocks.done, ended);
        EXPECT_EQ(runner, blocks.count, count);
      }
      EXPECT(runner, blocks.done);
      blocks.reset();
      EXPECT_EQ(runner, blocks.triple, rule != 0);
      EXPECT_EQ(runner, blocks.count, 0);
      EXPECT(runner, !blocks.done);
    }
  }
}

}  // namespace

void runPalmPocketTests(TestRunner& runner) {
  checkBlocks(runner);
  for (int start = 0; start < 6; ++start) {
    Trial t;
    auto& m = t.model;
    for (int i = 0; i < start; ++i) {
      t.key(a);
      t.step(640);
      EXPECT_EQ(runner, m.phase(), Phase::Falling);
      EXPECT_EQ(runner, m.visibleLines(), i);
      t.finish();
      EXPECT_EQ(runner, m.visibleLines(), i + 1);
      EXPECT_EQ(runner, t.history.count(), 0U);
    }
    t.key(hold);
    EXPECT(runner, m.automatic());
    t.finish();
    EXPECT(runner, !m.busy() && !m.automatic() && !m.canShake());
    EXPECT_EQ(runner, m.page(), Page::Card);
    EXPECT_EQ(runner, t.random.consumed(), 18U);
    EXPECT_EQ(runner, t.history.count(), 1U);
    EXPECT_EQ(runner, m.record().originalNumber, 40);
    EXPECT_EQ(runner, m.record().changedNumber, 41);
    EXPECT_EQ(runner, jinggua::domain::encodeOfflineHexagramCode(m.record().lineTotals), 740);
    EXPECT(runner, m.settings().has(40) && m.settings().has(41));
    t.key(hold);
    EXPECT(runner, m.flipped());
    m.releaseA();
    EXPECT(runner, !m.flipped());
    t.key(a);
    EXPECT_EQ(runner, m.page(), Page::Details);
    t.key(b);
    EXPECT_EQ(runner, m.page(), Page::Code);
    t.key(hold);
    EXPECT(runner, !m.flipped());
    t.key(b);
    EXPECT_EQ(runner, m.page(), Page::Card);
    t.menu(Choice::Switch);
    EXPECT_EQ(runner, m.page(), Page::Blocks);
    t.key(b);
    EXPECT_EQ(runner, m.page(), Page::Card);
    t.menu(Choice::Reset);
    EXPECT_EQ(runner, m.visibleLines(), 0);
    t.menu(Choice::History);
    EXPECT_EQ(runner, m.record().originalNumber, 40);
    t.key(b);
    EXPECT_EQ(runner, m.page(), Page::Past);
    t.key(b);
    EXPECT_EQ(runner, m.page(), Page::PastCode);
    t.menu(Choice::Resume);
    EXPECT_EQ(runner, m.page(), Page::Coins);
    EXPECT_EQ(runner, t.history.count(), 1U);
    Pocket rebooted(t.random, t.history);
    rebooted.begin({});
    EXPECT(runner, rebooted.settings().has(40));
    EXPECT(runner, rebooted.settings().has(41));
  }
  {
    Trial t;
    auto& m = t.model;
    m.gesture(true, false, t.now);
    t.step(5000);
    EXPECT_EQ(runner, m.phase(), Phase::Moving);
    m.gesture(false, false, t.now);
    EXPECT_EQ(runner, t.random.consumed(), 0U);
    EXPECT_EQ(runner, m.phase(), Phase::Ready);
    m.gesture(true, false, t.now);
    m.gesture(false, true, t.now);
    t.finish();
    EXPECT_EQ(runner, m.visibleLines(), 1);
    t.menu(Choice::Reset);
    EXPECT_EQ(runner, m.page(), Page::Confirm);
    t.key(b);
    EXPECT_EQ(runner, m.visibleLines(), 1);
    t.key(b);
    t.key(hold);
    EXPECT(runner, m.blocks().triple);
    t.key(a);
    t.finish();
    EXPECT(runner, m.ruleLocked() && !m.blocks().done);
    t.key(hold);
    EXPECT(runner, m.blocks().triple);
    t.menu(Choice::Rule);
    EXPECT_EQ(runner, m.page(), Page::Menu);
    t.key(E::LongPress);
    t.key(b);
    EXPECT_EQ(runner, m.visibleLines(), 1);
    t.menu(Choice::Reset);
    t.key(a);
    EXPECT_EQ(runner, m.visibleLines(), 0);
    t.key(b);
    EXPECT_EQ(runner, m.blocks().count, 1);
    t.key(a);
    t.finish();
    EXPECT_EQ(runner, m.blocks().count, 2);
    EXPECT(runner, m.canShake());
    t.key(a);
    t.finish();
    EXPECT_EQ(runner, m.blocks().last(), Answer::Yes);
    EXPECT(runner, m.blocks().done && !m.canShake());
    t.key(a);
    EXPECT_EQ(runner, m.blocks().count, 0);
    EXPECT_EQ(runner, t.random.consumed(), 9U);
  }
  {
    Trial t;
    auto& m = t.model;
    t.menu(Choice::Gallery);
    t.key(b);
    EXPECT_EQ(runner, m.album(), 64);
    t.key(a);
    EXPECT_EQ(runner, m.album(), 1);
    t.key(hold);
    EXPECT(runner, m.settings().light && !m.settings().seen);
    t.menu(Choice::Sound);
    EXPECT(runner, !m.settings().sound);
    t.key(E::LongPress);
    EXPECT_EQ(runner, m.page(), Page::Gallery);
    t.menu(Choice::Resume);
    EXPECT_EQ(runner, m.page(), Page::Coins);
  }
}
