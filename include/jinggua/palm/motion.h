#pragma once

#include <cstdint>

#include "jinggua/hardware/imu.h"

namespace jinggua::palm {

struct MotionFrame {
  bool shaking{false};  // Includes the brief settling period.
  bool landed{false};   // A one-update pulse, mutually exclusive with shaking.
  float power{0.0F};    // Smoothed motion, 0..1. Never used as entropy.
};

class Motion final {
 public:
  // Poll even if the IMU produced no new sample. A gap cancels the gesture.
  MotionFrame update(std::uint32_t nowMs, bool enabled,
                     const hardware::ImuSample* sample) noexcept;
  void reset() noexcept;

  static constexpr std::uint32_t kSettleMs = 400;
  static constexpr std::uint32_t kMaxGapMs = 150;

 private:
  bool haveSample_{false};
  bool candidate_{false};
  bool released_{false};
  bool shaking_{false};
  bool settling_{false};
  std::uint32_t sampledAt_{0};
  std::uint32_t peakAt_{0};
  std::uint32_t quietSince_{0};
  float power_{0.0F};
};

}  // namespace jinggua::palm
