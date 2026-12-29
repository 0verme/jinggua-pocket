#include "jinggua/palm/qr.h"

#include <algorithm>
#include <cstdlib>

#include "jinggua/domain/offline_hexagram_code.h"

namespace jinggua::palm {
namespace {

// Match the Web encoder: QR version 2-L, byte mode, one block, mask 0.
constexpr char kPrefix[] = "https://jinggua.app/?code=";
constexpr int kPrefixLength = sizeof(kPrefix) - 1;
constexpr int kLength = kPrefixLength + 4;
constexpr int kData = 34;
constexpr int kParity = 10;
static_assert(kLength + 2 <= kData, "Result URL exceeds QR version 2-L");
using Codewords = std::array<std::uint8_t, kData + kParity>;

bool validCode(const char* code) noexcept {
  if (!code) return false;
  int value = 0;
  for (int i = 0; i < 4; ++i) {
    if (code[i] < '0' || code[i] > '9') return false;
    value = value * 10 + (code[i] - '0');
  }
  return code[4] == '\0' && value <= domain::kOfflineHexagramCodeMaximum;
}

std::uint8_t multiply(int left, int right) noexcept {
  int product = 0;
  while (right) {
    if (right & 1) product ^= left;
    left <<= 1;
    if (left & 0x100) left ^= 0x11d;
    right >>= 1;
  }
  return static_cast<std::uint8_t>(product);
}

Codewords encodeBytes(const char* code) noexcept {
  Codewords words{};
  // A four-bit byte-mode marker, eight length bits and the URL. The low
  // nibble of the final byte is the zero terminator.
  words[0] = 0x40 | (kLength >> 4);
  words[1] = static_cast<std::uint8_t>(kLength << 4);
  for (int i = 0; i < kLength; ++i) {
    const char ch = i < kPrefixLength ? kPrefix[i] : code[i - kPrefixLength];
    words[i + 1] |= static_cast<std::uint8_t>(ch >> 4);
    words[i + 2] = static_cast<std::uint8_t>(ch << 4);
  }
  for (int i = kLength + 2; i < kData; ++i) {
    words[i] = (i - kLength) % 2 == 0 ? 0xec : 0x11;
  }

  // Reed-Solomon generator for ten parity bytes, highest term omitted.
  constexpr std::uint8_t divisor[kParity] = {
      216, 194, 159, 111, 199, 94, 95, 113, 157, 193};
  auto* parity = words.data() + kData;
  for (int i = 0; i < kData; ++i) {
    const int factor = words[i] ^ parity[0];
    for (int j = 0; j < kParity; ++j) {
      const int next = j + 1 < kParity ? parity[j + 1] : 0;
      parity[j] = static_cast<std::uint8_t>(next ^ multiply(divisor[j], factor));
    }
  }
  return words;
}

}  // namespace

bool Qr::dark(int x, int y) const noexcept {
  return x >= 0 && x < kSize && y >= 0 && y < kSize &&
         (rows_[y] & (1U << x)) != 0;
}

bool Qr::encode(const char* code) noexcept {
  rows_.fill(0);
  if (!validCode(code)) return false;

  Rows reserved{};
  const auto fixed = [&](int x, int y, bool ink) {
    if (x < 0 || x >= kSize || y < 0 || y >= kSize) return;
    reserved[y] |= 1U << x;
    if (ink) rows_[y] |= 1U << x;
  };
  const auto target = [&](int cx, int cy, int radius) {
    for (int y = -radius; y <= radius; ++y) {
      for (int x = -radius; x <= radius; ++x) {
        const int d = std::max(std::abs(x), std::abs(y));
        // Finders include a white separator ring, alignment does not.
        fixed(cx + x, cy + y, radius == 4 ? d != 4 && d != 2 : d != 1);
      }
    }
  };
  target(3, 3, 4);
  target(kSize - 4, 3, 4);
  target(3, kSize - 4, 4);
  target(kSize - 7, kSize - 7, 2);
  for (int i = 8; i < kSize - 8; ++i) {
    fixed(i, 6, i % 2 == 0);
    fixed(6, i, i % 2 == 0);
  }

  // Both copies of the format field (level L, mask 0, BCH and XOR applied).
  constexpr unsigned kFormat = 0x77c4;
  for (int i = 0; i < 15; ++i) {
    const bool ink = (kFormat & (1U << i)) != 0;
    if (i <= 7) fixed(8, i < 6 ? i : i + 1, ink);
    else fixed(i == 8 ? 7 : 14 - i, 8, ink);
    if (i < 8) fixed(kSize - 1 - i, 8, ink);
    else fixed(8, kSize - 15 + i, ink);
  }
  fixed(8, kSize - 8, true);

  const auto words = encodeBytes(code);
  int index = 0;
  bool upward = true;
  for (int right = kSize - 1; right > 0; right -= 2) {
    if (right == 6) --right;  // Skip the vertical timing pattern.
    for (int row = 0; row < kSize; ++row) {
      const int y = upward ? kSize - 1 - row : row;
      for (int x = right; x >= right - 1; --x) {
        if (reserved[y] & (1U << x)) continue;
        // Version 2 has seven zero remainder bits after the parity block.
        const bool bit = index < (kData + kParity) * 8 &&
                         (words[index / 8] & (0x80U >> (index % 8))) != 0;
        const bool mask = (x + y) % 2 == 0;
        if (bit != mask) rows_[y] |= 1U << x;
        ++index;
      }
    }
    upward = !upward;
  }
  return true;
}

}  // namespace jinggua::palm
