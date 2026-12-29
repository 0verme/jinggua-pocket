#include "jinggua/palm/feedback.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#if defined(ARDUINO) && \
    (!defined(JINGGUA_ENABLE_MIC_RESEARCH) || !JINGGUA_ENABLE_MIC_RESEARCH)
#define JG_PALM_SPEAKER
#include <M5Unified.h>

extern "C" const std::int16_t jinggua_palm_audio[];
asm(".pushsection .rodata.jinggua_palm_audio,\"a\"\n"
    ".balign 4\n"
    ".global jinggua_palm_audio\n"
    "jinggua_palm_audio:\n"
    ".incbin \"assets/palm_audio/clips.bin\"\n"
    ".popsection\n");
#endif

namespace jinggua::palm {
#if defined(JG_PALM_SPEAKER)
namespace {

struct Clip {
  std::uint32_t first;
  std::uint32_t samples;
};
#include "../../assets/palm_audio/clips.inc"

constexpr std::uint8_t kChannel = 0;
constexpr std::uint8_t kVolume = 64;

void play(const Clip& clip, std::uint32_t rate) noexcept {
  // A one-shot naturally ends if the main loop stops supplying samples.
  // Replace any prior sound instead of enqueueing behind it.
  M5.Speaker.playRaw(jinggua_palm_audio + clip.first, clip.samples, rate,
                     false, 1, kChannel, true);
}

}  // namespace
#endif

bool Feedback::begin() noexcept {
#if defined(JG_PALM_SPEAKER)
  ready_ = M5.Speaker.isEnabled();
  if (ready_) M5.Speaker.setVolume(enabled_ ? kVolume : 0);
#endif
  return ready_;
}

void Feedback::setEnabled(bool enabled) noexcept {
  if (enabled == enabled_) return;
  enabled_ = enabled;
  if (!enabled) stop();
#if defined(JG_PALM_SPEAKER)
  if (ready_) M5.Speaker.setVolume(enabled ? kVolume : 0);
#endif
}

void Feedback::shake(bool isBlock, float power) noexcept {
  if (!ready_ || !enabled_) return;
  if (!std::isfinite(power) || power <= 0.02F) {
    if (shaking_) stop();
    return;
  }
#if defined(JG_PALM_SPEAKER)
  const float strength = std::min(1.0F, power);
  M5.Speaker.setChannelVolume(kChannel,
                              static_cast<std::uint8_t>(96 + 159 * strength));
  if (!shaking_ || lastBlock_ != isBlock || !M5.Speaker.isPlaying(kChannel)) {
    const float rate = kSampleRate * (0.84F + 0.34F * strength);
    play(isBlock ? kBlockShake : kCoinShake, static_cast<std::uint32_t>(rate));
    shaking_ = true;
    lastBlock_ = isBlock;
  }
#else
  (void)isBlock;
#endif
}

void Feedback::hit(bool isBlock) noexcept {
  if (!ready_ || !enabled_) return;
  shaking_ = false;
#if defined(JG_PALM_SPEAKER)
  M5.Speaker.setChannelVolume(kChannel, 255);
  play(isBlock ? kBlockHit : kCoinHit, kSampleRate);
#else
  (void)isBlock;
#endif
}

void Feedback::stop() noexcept {
  shaking_ = false;
#if defined(JG_PALM_SPEAKER)
  if (ready_) M5.Speaker.stop(kChannel);
#endif
}

}  // namespace jinggua::palm
