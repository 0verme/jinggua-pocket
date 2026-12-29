#pragma once

#include <array>
#include <cstdint>

namespace jinggua::palm {

// Offline result links only. Draw one square per module, including a white
// margin of kQuietZone modules on each side (33 x 33 including the margin).
class Qr {
 public:
  static constexpr int kSize = 25;
  static constexpr int kQuietZone = 4;

  // Accepts a NUL-terminated V1 code, "0000" through "4095". A failed
  // encode clears the previous symbol so it cannot be shown by mistake.
  bool encode(const char* code) noexcept;
  // The origin is the top-left finder. Outside the symbol is always light.
  bool dark(int x, int y) const noexcept;

 private:
  using Rows = std::array<std::uint32_t, kSize>;
  Rows rows_{};
};

}  // namespace jinggua::palm
