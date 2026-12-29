#pragma once

namespace jinggua::palm {

// One virtual speaker channel. true = wooden blocks, false = brass coins.
// All buffers stay in flash while the M5Unified speaker task consumes them.
class Feedback final {
 public:
  bool begin() noexcept;  // After M5.begin().
  void setEnabled(bool enabled) noexcept;
  void shake(bool isBlock, float power) noexcept;
  void hit(bool isBlock) noexcept;  // Pre-mixed group of 2 or 3 impacts.
  void stop() noexcept;

 private:
  bool ready_{false};
  bool enabled_{true};
  bool shaking_{false};
  bool lastBlock_{false};
};

}  // namespace jinggua::palm
