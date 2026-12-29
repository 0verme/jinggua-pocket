#include "test_framework.h"

#include <cstdint>
#include <limits>

#include "jinggua/palm/feedback.h"
#include "jinggua/palm/motion.h"

namespace {
using jinggua::hardware::ImuSample;
using jinggua::palm::Motion;
using jinggua::palm::MotionFrame;

MotionFrame feed(Motion& motion, std::uint32_t at, float g = 1.0F,
                 float dps = 0.0F) {
  const ImuSample sample{0, 0, g, 0, dps, 0, at};
  return motion.update(at, true, &sample);
}

MotionFrame start(Motion& motion, std::uint32_t at) {
  feed(motion, at);
  feed(motion, at + 10, 1.75F);
  feed(motion, at + 55, 0.6F);
  return feed(motion, at + 100, 1.75F);
}

}  // namespace

void runPalmMotionTests(TestRunner& runner) {
  Motion motion;

  // No sample, button bump, stale peaks and a sustained single peak.
  EXPECT(runner, !motion.update(0, true, nullptr).shaking);
  feed(motion, 10);
  EXPECT(runner, !feed(motion, 20, 1.8F).shaking);
  feed(motion, 35);
  EXPECT(runner, !feed(motion, 55, 2.1F).shaking);
  for (unsigned t = 60; t <= 600; t += 30) {
    EXPECT(runner, !feed(motion, t).landed);
  }
  for (unsigned t = 610; t < 850; t += 20) {
    EXPECT(runner, !feed(motion, t, 2.3F).shaking);
  }
  feed(motion, 860);
  const auto spin = feed(motion, 880, 1, -195.0F);
  EXPECT(runner, spin.shaking && !spin.landed);
  EXPECT(runner, spin.power > 0.0F && spin.power < 1.0F);
  const auto peak = feed(motion, 890, 3.1F);
  EXPECT_EQ(runner, peak.power, 1.0F);
  EXPECT(runner, feed(motion, 925).power < peak.power);

  // Long continuous motion cannot cause extra throws, including across
  // v0.3's former 1200 ms cooldown and brief pauses between swings.
  for (unsigned t = 940; t <= 4000; t += 60) {
    const auto f = feed(motion, t, t % 120 == 40 ? 1.0F : 1.9F);
    EXPECT(runner, f.shaking && !f.landed);
  }
  feed(motion, 4030, 2.0F);
  for (unsigned t = 4100; t <= 4400; t += 100) {
    EXPECT(runner, !feed(motion, t).landed);
  }
  // A dip below 1 g during an almost-complete settle must cancel the timer.
  feed(motion, 4499, 0.58F);
  for (unsigned t = 4500; t <= 4800; t += 100) {
    EXPECT(runner, !feed(motion, t).landed);
  }
  EXPECT(runner, !feed(motion, 4899).landed);
  const auto landing = feed(motion, 4900);
  EXPECT(runner, landing.landed && !landing.shaking);
  EXPECT_EQ(runner, landing.power, 0.0F);
  for (unsigned t = 4910; t <= 5500; t += 30) {
    EXPECT(runner, !feed(motion, t).landed);
  }

  // Missing samples cannot finish a cast, even after some valid still data.
  EXPECT(runner, start(motion, 5600).shaking);
  feed(motion, 5710);
  feed(motion, 5810);
  feed(motion, 5910);
  feed(motion, 6010);
  const auto shortGap = motion.update(6110, true, nullptr);
  EXPECT(runner, shortGap.shaking && !shortGap.landed);
  EXPECT(runner, !motion.update(6161, true, nullptr).shaking);
  EXPECT(runner, !feed(motion, 6200).landed);
  EXPECT(runner, start(motion, 6250).shaking);
  feed(motion, 6360);
  const auto gap = feed(motion, 6870);
  EXPECT(runner, !gap.shaking && !gap.landed);
  EXPECT(runner, start(motion, 6900).shaking);
  EXPECT(runner, !feed(motion, 7010, std::numeric_limits<float>::quiet_NaN()).shaking);
  EXPECT(runner, start(motion, 7020).shaking);
  EXPECT(runner, !feed(motion, 7130, 0, 0).shaking);
  EXPECT(runner, start(motion, 7140).shaking);
  const ImuSample stale{0, 1, 0, 0, 0, 0, 7240};
  EXPECT(runner, !motion.update(7600, true, &stale).shaking);

  // Deactivation and resets discard both partial and armed gestures.
  EXPECT(runner, start(motion, 7700).shaking);
  EXPECT(runner, !motion.update(7810, false, nullptr).shaking);
  EXPECT(runner, !feed(motion, 7820, 2.1F).shaking);
  feed(motion, 7830);
  feed(motion, 7840, 2.1F);
  motion.reset();
  feed(motion, 7900);
  EXPECT(runner, !feed(motion, 7960, 2.2F).shaking);
  motion.reset();
  EXPECT(runner, start(motion, 8000).shaking);
  motion.reset();
  EXPECT(runner, !feed(motion, 8120).shaking);

  // Timestamp overflow during the still period. The driver may also
  // timestamp one tick after nowMs was sampled by the main loop.
  constexpr auto nearWrap = UINT32_MAX - 250U;
  motion.reset();
  EXPECT(runner, start(motion, nearWrap).shaking);
  const ImuSample fresh{0, 1, 0, 0, 0, 0, nearWrap + 120};
  EXPECT(runner, motion.update(nearWrap + 119, true, &fresh).shaking);
  for (unsigned ms = 220; ms <= 420; ms += 100) {
    EXPECT(runner, !feed(motion, nearWrap + ms).landed);
  }
  EXPECT(runner, feed(motion, nearWrap + 520).landed);

  // No speaker on the host: audio stays optional and calls are safe.
  jinggua::palm::Feedback fx;
  EXPECT(runner, !fx.begin());
  fx.setEnabled(false);
  fx.shake(false, 0.7F);
  fx.hit(true);
  fx.setEnabled(true);
  fx.stop();
}
