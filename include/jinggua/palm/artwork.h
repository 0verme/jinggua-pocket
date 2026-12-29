#pragma once

#include <cstddef>
#include <cstdint>

namespace jinggua::palm {

// Non-owning views into flash. No PSRAM allocation or filesystem mount.
struct Jpeg {
  const std::uint8_t* data;
  std::size_t size;
};

struct Sprite {
  const std::uint16_t* data;
  std::uint8_t width;
  std::uint8_t height;
  std::uint16_t transparent;
};

// 135 x 240 baseline JPEG. Invalid King Wen numbers return {nullptr, 0}.
Jpeg card(std::uint8_t number, bool light) noexcept;
Jpeg sky() noexcept;

// Native RGB565, row-major. The key is 0xF81F. The block curves to the
// right; mirror it for the left-hand cup. The face is flat / inscribed.
Sprite sprite(bool block, bool face) noexcept;

}  // namespace jinggua::palm
