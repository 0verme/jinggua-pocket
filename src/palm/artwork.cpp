#include "jinggua/palm/artwork.h"

#include <cstring>

// The assembler reads project-relative paths when invoked by PlatformIO.
// Keep the data in flash: a boot must not copy the decks into DRAM.
#define JG_ASSET(label, file)                                  \
  ".balign 4\n"                                                \
  ".global " #label "\n"                                      \
  #label ":\n"                                                 \
  ".incbin \"assets/palm/" file "\"\n"                        \
  ".global " #label "_end\n"                                  \
  #label "_end:\n"

asm(".pushsection .rodata.jg_palm,\"a\"\n"
    JG_ASSET(jg_art_1, "art-1.bin")
    JG_ASSET(jg_art_17, "art-17.bin")
    JG_ASSET(jg_art_33, "art-33.bin")
    JG_ASSET(jg_art_49, "art-49.bin")
    JG_ASSET(jg_light_1, "light-1.bin")
    JG_ASSET(jg_light_17, "light-17.bin")
    JG_ASSET(jg_light_33, "light-33.bin")
    JG_ASSET(jg_light_49, "light-49.bin")
    JG_ASSET(jg_sky, "sky.jpg")
    JG_ASSET(jg_sprites, "sprites.bin")
    ".popsection\n");
#undef JG_ASSET

extern "C" {
extern const std::uint8_t jg_art_1[], jg_art_1_end[];
extern const std::uint8_t jg_art_17[], jg_art_17_end[];
extern const std::uint8_t jg_art_33[], jg_art_33_end[];
extern const std::uint8_t jg_art_49[], jg_art_49_end[];
extern const std::uint8_t jg_light_1[], jg_light_1_end[];
extern const std::uint8_t jg_light_17[], jg_light_17_end[];
extern const std::uint8_t jg_light_33[], jg_light_33_end[];
extern const std::uint8_t jg_light_49[], jg_light_49_end[];
extern const std::uint8_t jg_sky[], jg_sky_end[];
extern const std::uint16_t jg_sprites[];
}

namespace jinggua::palm {
namespace {

struct Pack {
  const std::uint8_t* data;
  const std::uint8_t* end;

  std::size_t size() const noexcept {
    return reinterpret_cast<std::uintptr_t>(end) -
           reinterpret_cast<std::uintptr_t>(data);
  }
};

constexpr Pack kDecks[] = {
    {jg_art_1, jg_art_1_end},       {jg_art_17, jg_art_17_end},
    {jg_art_33, jg_art_33_end},     {jg_art_49, jg_art_49_end},
    {jg_light_1, jg_light_1_end},   {jg_light_17, jg_light_17_end},
    {jg_light_33, jg_light_33_end}, {jg_light_49, jg_light_49_end},
};

}  // namespace

Jpeg card(std::uint8_t number, bool light) noexcept {
  if (number == 0 || number > 64) return {};
  const unsigned index = number - 1;
  const Pack& pack = kDecks[(light ? 4 : 0) + index / 16];
  // Each 16-card pack starts with 17 little-endian byte offsets.
  constexpr std::size_t kHeader = 17 * sizeof(std::uint32_t);
  if (pack.size() < kHeader) return {};
  std::uint32_t bounds[2];
  std::memcpy(bounds, pack.data + (index % 16) * 4, sizeof(bounds));
  if (bounds[0] < kHeader || bounds[0] >= bounds[1] || bounds[1] > pack.size()) {
    return {};
  }
  return {pack.data + bounds[0], bounds[1] - bounds[0]};
}

Jpeg sky() noexcept {
  return {jg_sky, Pack{jg_sky, jg_sky_end}.size()};
}

Sprite sprite(bool block, bool face) noexcept {
  constexpr std::uint8_t kWidth = 52;
  constexpr std::uint8_t kCoinHeight = 52;
  constexpr std::uint8_t kBlockHeight = 86;
  const auto height = block ? kBlockHeight : kCoinHeight;
  const auto row = (block ? 2 * kCoinHeight : 0) + (face ? height : 0);
  return {jg_sprites + row * kWidth, kWidth, height, 0xF81F};
}

}  // namespace jinggua::palm
