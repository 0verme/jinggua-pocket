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
  struct Vector {
    float x{0}, y{0}, z{0};

    Vector operator-(Vector v) const noexcept { return {x - v.x, y - v.y, z - v.z}; }
    float dot(Vector v) const noexcept { return x * v.x + y * v.y + z * v.z; }
  };
  struct Swing {
    Vector last{};
    std::uint32_t at{0};
    unsigned count{0};

    bool active(std::uint32_t now) const noexcept { return count && now - at <= 360U; }
    bool update(Vector value, float length, float threshold,
                std::uint32_t now) noexcept;
  };
  Swing linear_{};
  Swing angular_{};
  Vector baseline_{};
  Vector startGravity_{};
  bool armed_{false};
  bool lightSwing_{false};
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
