#include "jinggua/palm/motion.h"

#include <algorithm>
#include <cmath>

namespace jinggua::palm {
namespace {

// Keep v0.3's two-peak thresholds. After arming, ignore further peaks until
// there is a continuous, measured interval close to 1 g and near zero spin.
constexpr hardware::ShakeDetectorConfig kThresholds{};
constexpr float kQuietG = 0.16F;
constexpr float kQuietDps = 40.0F;
constexpr float kDecayMs = 240.0F;

float magnitude(float x, float y, float z) noexcept {
  return std::sqrt(x * x + y * y + z * z);
}

}  // namespace

void Motion::reset() noexcept {
  *this = Motion{};
}

MotionFrame Motion::update(std::uint32_t nowMs, bool enabled,
                           const hardware::ImuSample* sample) noexcept {
  if (!enabled) {
    reset();
    return {};
  }

  // StickS3Imu timestamps after the read. A sample may be a few ms ahead
  // of a loop's nowMs. All time deltas are wrap-safe unsigned differences.
  if (sample == nullptr) {
    const auto gap = nowMs - sampledAt_;
    if (haveSample_ && gap > kMaxGapMs && sampledAt_ - nowMs > kMaxGapMs) {
      reset();
    }
    return {shaking_, false, power_};
  }
  const auto at = sample->timestampMs;
  if (nowMs - at > kMaxGapMs && at - nowMs > kMaxGapMs) {
    reset();
    return {};
  }

  const auto dt = at - sampledAt_;
  if (haveSample_ && dt == 0) {
    return {shaking_, false, power_};
  }
  if (haveSample_ && dt > kMaxGapMs) {
    reset();
  }

  const float g = magnitude(sample->accelerationX, sample->accelerationY,
                            sample->accelerationZ);
  const float dps = magnitude(sample->angularVelocityX,
                              sample->angularVelocityY,
                              sample->angularVelocityZ);
  if (!std::isfinite(g) || !std::isfinite(dps) || (g == 0 && dps == 0)) {
    reset();
    return {};
  }
  haveSample_ = true;
  sampledAt_ = at;
  const auto acceleration = std::abs(g - 1.0F);

  if (!shaking_) {
    if (candidate_ && at - peakAt_ > kThresholds.detectionWindowMs) {
      candidate_ = false;
    }
    // Arm on a quiet sample after entry or reset. Subsequent troughs may
    // dip below 1 g as the hand swings down between two upward peaks.
    if ((candidate_ || acceleration <= kQuietG) &&
        g <= kThresholds.releaseAccelerationMagnitudeThresholdG &&
        dps <= kThresholds.releaseAngularVelocityMagnitudeThresholdDps) {
      released_ = true;
    }
    if (released_ && (g >= kThresholds.accelerationMagnitudeThresholdG ||
                      dps >= kThresholds.angularVelocityMagnitudeThresholdDps)) {
      released_ = false;
      if (!candidate_) {
        candidate_ = true;
        peakAt_ = at;
      } else if (at - peakAt_ >= kThresholds.minimumPeakIntervalMs) {
        shaking_ = true;
      }
    }
    if (!shaking_) return {};
  }

  const bool still = acceleration <= kQuietG && dps <= kQuietDps;
  if (still && !settling_) quietSince_ = at;
  settling_ = still;
  if (settling_ && at - quietSince_ >= kSettleMs) {
    reset();
    return {false, true, 0.0F};
  }

  // Fast attack, time-based release across the troughs of a real shake.
  const float intensity =
      still ? 0.0F : std::max(acceleration / 1.5F, dps / 450.0F);
  const float decay = static_cast<float>(dt) / kDecayMs;
  power_ = std::clamp(std::max(intensity, power_ - decay), 0.0F, 1.0F);
  return {true, false, power_};
}

}  // namespace jinggua::palm
