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
constexpr float kGravityMs = 160.0F;
constexpr float kSwingG = 0.23F;
constexpr float kMinFollowThroughG = 0.12F;
constexpr float kSwingDps = 92.0F;

float magnitude(float x, float y, float z) noexcept {
  return std::sqrt(x * x + y * y + z * z);
}

}  // namespace

// A light shake must reverse direction twice. A single lift and stop
// usually has just one reversal. Keep the original path for strong shakes.
bool Motion::Swing::update(Vector value, float length, float threshold,
                           std::uint32_t now) noexcept {
  if (!active(now)) count = 0;
  if (length < threshold) return false;
  const Vector unit{value.x / length, value.y / length, value.z / length};
  if (count && (now - at < 80U || unit.dot(last) > -0.5F)) return false;
  last = unit;
  at = now;
  return ++count >= 3;
}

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
  // Estimate slowly changing gravity so horizontal strokes count even
  // when total acceleration stays near 1 g.
  const Vector a{sample->accelerationX, sample->accelerationY,
                 sample->accelerationZ};
  if (!haveSample_) baseline_ = a;
  const bool continuing = linear_.active(at);
  if (!continuing) startGravity_ = baseline_;
  const Vector delta = a - baseline_;
  const float swing = magnitude(delta.x, delta.y, delta.z);
  const float gain = static_cast<float>(dt) / (kGravityMs + static_cast<float>(dt));
  baseline_.x += gain * delta.x;
  baseline_.y += gain * delta.y;
  baseline_.z += gain * delta.z;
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
    if (acceleration <= kQuietG && dps <= kQuietDps) armed_ = true;
    if (armed_ && !shaking_) {
      const Vector spin{sample->angularVelocityX, sample->angularVelocityY,
                        sample->angularVelocityZ};
      // A single lift can leave the filter lagging after braking. Count the
      // third stroke only if acceleration relative to the initial gravity
      // estimate also projects onto the new direction.
      const bool followThrough =
          !continuing || linear_.count != 2 ||
          (a - startGravity_).dot(delta) >= kMinFollowThroughG * swing;
      lightSwing_ = (followThrough && linear_.update(delta, swing, kSwingG, at)) ||
                    angular_.update(spin, dps, kSwingDps, at);
      shaking_ = lightSwing_;
    }
    if (!shaking_) return {};
  }

  // A horizontal shake may stay near 1 g while the user is still moving.
  // Keep the original settling rule for gestures from the strong-peak path.
  const float movement = lightSwing_ ? std::max(acceleration, swing) : acceleration;
  const bool still = movement <= kQuietG && dps <= kQuietDps;
  if (still && !settling_) quietSince_ = at;
  settling_ = still;
  if (settling_ && at - quietSince_ >= kSettleMs) {
    reset();
    return {false, true, 0.0F};
  }

  // Fast attack, time-based release across the troughs of a real shake.
  const float intensity =
      still ? 0.0F : std::max(movement / 0.72F, dps / 250.0F);
  const float decay = static_cast<float>(dt) / kDecayMs;
  power_ = std::clamp(std::max(intensity, power_ - decay), 0.0F, 1.0F);
  return {true, false, power_};
}

}  // namespace jinggua::palm
