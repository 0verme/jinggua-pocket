#include <array>
#include <cstdint>

#include "test_framework.h"

#include "jinggua/domain/offline_hexagram_code.h"
#include "jinggua/palm/qr.h"

namespace {

using jinggua::palm::Qr;

bool blank(const Qr& qr) {
  for (int y = 0; y < Qr::kSize; ++y) {
    for (int x = 0; x < Qr::kSize; ++x) {
      if (qr.dark(x, y)) return false;
    }
  }
  return true;
}

}  // namespace

void runPalmQrTests(TestRunner& runner) {
  Qr qr;
  EXPECT(runner, blank(qr));
  EXPECT_EQ(runner, Qr::kSize, 25);
  EXPECT_EQ(runner, Qr::kQuietZone, 4);
  EXPECT(runner, qr.encode("0740"));

  // Web qrMatrix("https://jinggua.app/?code=0740", 2), leftmost bit first.
  constexpr std::array<std::uint32_t, 25> reference{
      0x1fc327fU, 0x104ab41U, 0x175455dU, 0x174b65dU, 0x174f25dU,
      0x1047a41U, 0x1fd557fU, 0x0011900U, 0x1df0fc4U, 0x08080c1U,
      0x14e5807U, 0x1bbee32U, 0x1144dcbU, 0x0bb45c9U, 0x12f08a7U,
      0x0c2ffd2U, 0x11fe9f8U, 0x001c91bU, 0x1fd4f5bU, 0x1053d1bU,
      0x175d9faU, 0x174513cU, 0x1759b11U, 0x1057f1aU, 0x1fd9ba3U};
  for (int y = -Qr::kQuietZone; y < Qr::kSize + Qr::kQuietZone; ++y) {
    for (int x = -Qr::kQuietZone; x < Qr::kSize + Qr::kQuietZone; ++x) {
      const bool inBounds = x >= 0 && y >= 0 && x < 25 && y < 25;
      EXPECT_EQ(runner, qr.dark(x, y),
                inBounds && (reference[y] & (1U << (24 - x))) != 0);
    }
  }

  const char* invalid[] = {nullptr, "", "1", "74", "740", "00000", "4096",
                           "9999", "00 1", "-001", "x001", "0a01", "00a1",
                           "000a", "0740&x"};
  for (const auto* value : invalid) {
    EXPECT(runner, qr.encode("0000"));
    EXPECT(runner, !qr.encode(value));
    EXPECT(runner, blank(qr));
  }

  // FNV-1a over all Web version 2-L matrices in numeric order. Each module
  // is one byte (dark = 1), row major without the margin. Reuse the instance
  // to catch stale modules from the previous symbol.
  std::uint32_t digest = 2166136261U;
  for (std::uint16_t value = 0; value < 4096; ++value) {
    char code[5]{};
    EXPECT(runner, jinggua::domain::formatOfflineHexagramCode(
                       value, code, sizeof(code)));
    EXPECT(runner, qr.encode(code));
    for (int y = 0; y < Qr::kSize; ++y) {
      for (int x = 0; x < Qr::kSize; ++x) {
        digest = (digest ^ (qr.dark(x, y) ? 1U : 0U)) * 16777619U;
      }
    }
  }
  EXPECT_EQ(runner, digest, 0x91959d3dU);
}
