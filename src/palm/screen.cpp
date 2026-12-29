#include "jinggua/palm/screen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "jinggua/data/hexagrams.h"
#include "jinggua/domain/offline_hexagram_code.h"
#include "jinggua/palm/artwork.h"
#include "jinggua/palm/qr.h"

extern "C" const uint8_t jg_titles[];
asm(".pushsection .rodata.jg_titles,\"a\"\n"
    ".balign 4\n"
    ".global jg_titles\n"
    "jg_titles:\n"
    ".incbin \"assets/palm/titles.vlw\"\n"
    ".popsection\n");

namespace jinggua::palm {
namespace {

M5Canvas landscape;
M5Canvas headings;
constexpr uint16_t paper = 0xffbc;
constexpr uint16_t gold = 0xe64f;
constexpr uint16_t jade = 0x11c7;
constexpr uint16_t seal = 0x99e6;
constexpr uint16_t shade = 0x08e4;
constexpr float pi = 3.14159265F;
constexpr const char* ordinal[] = {"", "一", "二", "三", "四", "五", "六"};

void text(M5Canvas& c, const char* s, int y, uint16_t color = paper,
          float size = 1, int x = 67) {
  c.setTextDatum(lgfx::textdatum_t::middle_center);
  c.setTextColor(color);
  c.setTextSize(size);
  c.drawString(s, x, y);
}

// Keep both VLW fonts loaded. Switching a canvas runtime font discards
// the previous font and would repeatedly allocate tables in the frame loop.
void heading(M5Canvas& c, const char* s, int y, bool cream = false) {
  if (cream) headings.fillScreen(paper);
  else landscape.pushSprite(&headings, 0, 14 - y);
  text(headings, s, 14, cream ? jade : paper);
  headings.pushSprite(&c, 0, y - 14);
}

void diamond(M5Canvas& c, int x, int y, bool filled) {
  if (filled) {
    c.fillTriangle(x - 3, y, x, y - 3, x + 3, y, gold);
    c.fillTriangle(x - 3, y, x, y + 3, x + 3, y, gold);
  } else {
    for (int s : {-1, 1}) {
      c.drawLine(x - 3, y, x, y + 3 * s, paper);
      c.drawLine(x, y + 3 * s, x + 3, y, paper);
    }
  }
}

void divider(M5Canvas& c, int y) {
  c.drawFastHLine(40, y, 21, gold);
  c.drawFastHLine(74, y, 21, gold);
  diamond(c, 67, y, true);
}

void glyph(M5Canvas& c, int y, uint8_t total, int width, int height) {
  const bool moving = total == 6 || total == 9;
  const auto ink = moving ? gold : paper;
  const int x = 67 - width / 2;
  if ((total & 1U) != 0) c.fillRect(x, y, width, height, ink);
  else {
    const int half = (width - 7) / 2;
    c.fillRect(x, y, half, height, ink);
    c.fillRect(x + width - half, y, half, height, ink);
  }
  if (moving) diamond(c, x + width + 6, y + height / 2, true);
}

struct Pose {
  float x, y, angle, tilt, z;
  bool mirror, face;
};

// Tilt around the coin's horizontal axis or the cup's long axis. The final
// face always comes from the same draw that is used to resolve the result.
Pose pose(const Pocket& m, int i, uint32_t now, float power) {
  const bool block = m.isBlock();
  const float x = block ? (i ? 97 : 38) : (i == 0 ? 67 : i == 1 ? 39 : 95);
  const float y = block ? (i ? 122 : 118) : (i == 0 ? 94 : i == 1 ? 141 : 139);
  const float turn = i == 1 ? -1 : 1;
  const float a = i * 2.14F;
  Pose p{x, y, block ? -0.15F * turn : (i ? -0.11F : -0.16F) * turn,
         block ? 0.08F : 0.27F, 0, block && !i, m.face(i)};
  if (m.phase() == Phase::Falling) {
    const float delay = block ? 0.9F : 0.8F;
    const float u = std::min(1.F, m.elapsed(now) / (m.fallMs() * (delay + i * 0.1F)));
    const float flight = std::min(1.F, u / 0.66F);
    const float v = 1 - flight;
    const float bounce = u < 0.66F ? 0 : u < 0.88F
        ? 4.1F * sinf(pi * (u - 0.66F) / 0.22F)
        : 1.25F * sinf(pi * (u - 0.88F) / 0.12F);
    p.z = 7 * v + 36 * flight * v + bounce;
    p.x += (67.5F - x) * v * 0.39F + sinf(a + 6 * u) * 4 * v;
    p.y += (120 - y) * v * 0.23F - p.z * (y < 100 ? 0.26F : 0.76F);
    p.angle += turn * (0.83F * v + 0.29F * sinf(pi * flight) + 0.025F * bounce);
    p.tilt += turn * ((block ? 1 : 1 + i % 2) * 2 * pi * v *
                     (1.35F - 0.35F * v) + 0.085F * bounce);
  } else if (m.phase() == Phase::Moving || m.phase() == Phase::Rolling) {
    const float u = (m.elapsed(now) % 60000U) * 0.001F * (9 + 3 * power);
    const float scale = 0.44F + 0.56F * power;
    p.x += (sinf(u + a) * 7 + cosf(1.84F * u + a) * 3) * scale;
    p.y += (sinf(u * 1.3F - a * 2) * 6 + cosf(2 * u + a) * 3) * scale;
    p.z = 2 + 10 * fabsf(cosf(0.5F * u + a));
    p.angle += scale * 0.43F * cosf(0.7F * u + a);
    p.tilt += turn * (u * (0.92F + 0.07F * i) + a);
  } else if (block ? !m.blocks().count : !m.visibleLines()) {
    const float breath = (now % 60000U) * 0.00142F + a;
    p.y += 1.24F * sinf(breath);
    p.tilt += 0.07F * cosf(breath);
  }
  if (cosf(p.tilt) < 0) p.face = !p.face;
  return p;
}

void objects(M5Canvas& c, const Pocket& m, uint32_t now, float power) {
  const bool block = m.isBlock();
  const int count = block ? 2 : 3;
  Pose parts[3];
  for (int i = 0; i < count; ++i) {
    const Pose p = pose(m, i, now, power);
    parts[i] = p;
    const float stretch = fabsf(cosf(p.tilt));
    c.fillEllipse(p.x + 2, p.y + 4 + p.z * 0.55F,
                  block ? 4 + 16 * stretch : 24, block ? 38 : 3 + 21 * stretch, shade);
  }
  for (int i = 0; i < count; ++i) {
    for (int j = i + 1; j < count; ++j)
      if (parts[j].z < parts[i].z) std::swap(parts[i], parts[j]);
    const auto& p = parts[i];
    const auto image = sprite(block, p.face);
    const float scale = std::max(0.05F, fabsf(cosf(p.tilt)));
    const float zx = (p.mirror ? -1 : 1) * (block ? scale : 1);
    const float zy = block ? 1 : scale;
    const float angle = p.angle * 180 / pi;
    const int depth = 1 + static_cast<int>((block ? 8 : 3) * fabsf(sinf(p.tilt)));
    for (int edge = depth; edge >= 0; edge -= edge > 2 ? 2 : 1) {
      c.pushImageRotateZoom(p.x + (block ? edge : 0), p.y + (block ? 0 : edge),
                           image.width / 2, image.height / 2, angle, zx, zy,
                           image.width, image.height, image.data, image.transparent);
    }
  }
}

void ritual(M5Canvas& c, const Pocket& m, uint32_t now, float power) {
  const auto& b = m.blocks();
  const auto n = m.visibleLines();
  const bool casting = m.busy() && m.phase() != Phase::Showing;
  char line[52]{};
  if (!m.isBlock() && n) {
    for (int i = 0; i < 6; ++i) {
      const int y = 54 - i * 8;
      if (i < n) {
        if (i == n - 1 && m.phase() == Phase::Showing)
          c.setClipRect(43, 0, std::min(54U, m.elapsed(now) * 54 / 310), 67);
        glyph(c, y, m.session().lines()[i].coins.total, 39, 3);
        c.clearClipRect();
      } else c.drawFastHLine(48, y + 1, 39, 0x5289);
    }
  } else if (m.isBlock() && b.count && !casting) {
    const bool yes = b.last() == Answer::Yes;
    const bool no = b.last() == Answer::No;
    heading(c, yes ? "圣 筊" : no ? "阴 筊" : "笑 筊", 27);
    const char* note = b.triple
        ? (!yes ? "三圣未达成" : b.done ? "三圣已成" : "同一事，再掷")
        : (yes ? "应允" : no ? "暂缓" : b.done ? "三笑，尚未明朗" : "所问尚待澄清");
    text(c, note, 52, gold);
  } else {
    heading(c, m.isBlock() ? "问 筊" : "静 心", 28);
    divider(c, 50);
  }
  objects(c, m, now, power);
  if (m.isBlock()) {
    text(c, casting ? "筊杯落定中" : b.done ? "本轮已毕" : b.count
        ? (b.triple ? "再掷一筊" : "澄清后再掷")
        : "心中默念，轻掷一筊", 185);
    if (b.triple) {
      if (!b.count) text(c, "连得三圣筊", 205, gold);
      else for (int i = 0; i < 3; ++i)
        diamond(c, 52 + 15 * i, 205, !casting && b.answers[i] == Answer::Yes);
    } else if (b.count && !casting) {
      for (int i = 0; i < b.count; ++i) {
        const auto value = b.answers[i];
        text(c, value == Answer::Yes ? "圣筊" : value == Answer::Smile ? "笑筊" : "阴筊",
             205, gold, 0.9F, 67 + 33 * i - 16 * (b.count - 1));
      }
    } else text(c, "一筊为定", 205, gold);
    text(c, b.done && !casting ? "A 重开   B 摇卦" : b.count || casting
        ? "本轮规则已锁定" : "长按 A 换规则", 226, gold, 0.9F);
  } else {
    if (casting) std::snprintf(line, sizeof line, "%s第%s爻",
        m.phase() == Phase::Moving ? "停稳落爻  " : m.automatic() ? "自动  " : "",
        ordinal[std::min<int>(n + 1, 6)]);
    else if (n && n < 6) std::snprintf(line, sizeof line, "第%s爻  %s", ordinal[n],
        domain::yaoTypeName(m.session().lines()[n - 1].type));
    text(c, n == 6 ? "六爻已成" : line[0] ? line : "心有所问，摇动起卦", 187);
    for (int i = 0; i < 6; ++i) diamond(c, 35 + 13 * i, 207, i < n);
    if (!m.busy()) text(c, "B 掷筊   长按 B 菜单", 227, gold, 0.9F);
  }
}

void showCard(M5Canvas& c, const Pocket& m) {
  const bool gallery = m.page() == Page::Gallery;
  const auto number = gallery ? m.album() :
      m.flipped() ? m.record().changedNumber : m.record().originalNumber;
  const auto jpeg = card(number, m.settings().light);
  if (!jpeg.data || !c.drawJpg(jpeg.data, jpeg.size, 0, 0)) {
    c.fillScreen(jade);
    text(c, "画笺读取失败", 115);
    return;
  }
  if (gallery && m.settings().has(number)) {
    c.fillRect(111, 9, 16, 19, seal);
    text(c, "藏", 18, paper, 1, 119);
  } else if (!gallery) {
    c.fillRect(7, 8, 29, 17, m.flipped() ? seal : jade);
    text(c, m.flipped() ? "之卦" : "本卦", 16, paper, 1, 21);
    if (!m.saved() && m.page() == Page::Card) text(c, "未存档", 224, seal);
  }
}

void result(M5Canvas& c, const Pocket& m) {
  const auto& r = m.record();
  const auto* name = data::findHexagramByNumber(r.originalNumber);
  if (!name) {
    text(c, m.historyCount() ? "记录不可读" : "暂无记录", 108);
    text(c, m.historyCount() ? "A 下一条" : "按 A 返回", 133, gold);
    return;
  }
  const auto code = domain::encodeOfflineHexagramCode(r.lineTotals);
  char digits[5] = "----";
  if (code) domain::formatOfflineHexagramCode(*code, digits, sizeof digits);
  if (m.page() == Page::Code || m.page() == Page::PastCode) {
    c.fillScreen(paper);
    text(c, "扫码读卦", 19, jade, 1.2F);
    text(c, name->name, 39, seal);
    c.fillRect(1, 50, 132, 132, 0xffff);
    Qr qr;
    if (qr.encode(digits)) {
      for (int y = 0; y < Qr::kSize; ++y)
        for (int x = 0; x < Qr::kSize; ++x)
          if (qr.dark(x, y)) c.fillRect(17 + 4 * x, 66 + 4 * y, 4, 4, 0);
    }
    heading(c, digits, 201, true);
    text(c, "jinggua.app", 223, seal);
    return;
  }
  char title[42]{};
  if (m.page() == Page::History)
    std::snprintf(title, sizeof title, "旧卦  %u / %u",
        unsigned(m.historyIndex() + 1), unsigned(m.historyCount()));
  else std::snprintf(title, sizeof title, "第 %u 卦", unsigned(r.originalNumber));
  text(c, title, 15, gold);
  heading(c, name->name, 39);
  divider(c, 57);
  for (int i = 0; i < 6; ++i) glyph(c, 127 - i * 12, r.lineTotals[i], 53, 5);
  const auto* changed = data::findHexagramByNumber(r.changedNumber);
  if (changed) {
    std::snprintf(title, sizeof title, "之卦  %s", changed->name);
    text(c, title, 153, gold);
  } else text(c, "静卦  无动爻", 153, gold);
  text(c, "卦象码", 177);
  heading(c, digits, 199);
  text(c, m.page() == Page::History ? "A 下一条  B 画笺" :
      changed ? "按住 A 看之卦" : "B 扫码读卦", 225, gold, 0.9F);
}

void menu(M5Canvas& c, const Pocket& m) {
  if (m.page() == Page::Confirm) {
    text(c, "本轮尚未结束", 72, gold);
    text(c, "清空本轮进度？", 106);
    divider(c, 132);
    text(c, "A 清空  B 继续", 162);
    return;
  }
  const char* choices[] = {"返回本轮", "重新开始", "六十四卦画册", "往日记录",
    m.settings().light ? "画笺  风与光" : "画笺  原作",
    m.settings().sound ? "声音  开" : "声音  关",
    m.ruleLocked() ? "筊规  已锁定" : m.blocks().triple ? "筊规  三圣筊" : "筊规  一筊",
    m.isBlock() ? "切换到摇卦" : "切换到掷筊"};
  static_assert(sizeof choices / sizeof *choices == static_cast<int>(Choice::Count));
  text(c, "静卦  V0.4", 17, gold);
  for (int i = 0; i < static_cast<int>(Choice::Count); ++i) {
    const bool active = static_cast<int>(m.choice()) == i;
    const int y = 40 + 22 * i;
    if (active) c.fillRoundRect(11, y - 10, 113, 21, 4, gold);
    text(c, choices[i], y, active ? jade : paper);
  }
  text(c, "B 下移   A 确认", 222, gold);
}

}  // namespace

bool prepareScreen() {
  landscape.setPsram(true);
  landscape.setColorDepth(16);
  if (!landscape.createSprite(135, 240)) return false;
  headings.setPsram(true);
  headings.setColorDepth(16);
  if (!headings.createSprite(135, 28) || !headings.loadFont(jg_titles)) return false;
  const auto jpeg = sky();
  return landscape.drawJpg(jpeg.data, jpeg.size, 0, 0);
}

void drawScreen(M5Canvas& target, const Pocket& model, uint32_t now, float power) {
  target.setSwapBytes(true);
  if (model.flipped() || model.page() == Page::Card || model.page() == Page::Past ||
      model.page() == Page::Gallery) {
    showCard(target, model);
    return;
  }
  landscape.pushSprite(&target, 0, 0);
  switch (model.page()) {
    case Page::Coins:
    case Page::Blocks: ritual(target, model, now, power); break;
    case Page::Menu:
    case Page::Confirm: menu(target, model); break;
    default: result(target, model); break;
  }
}

}  // namespace jinggua::palm
