#include "cjk_text.h"
#include "cjk_font.h"

// 内置字体 5x7，字宽 6px；行高按 16px 布局，ASCII 下移 5px 与汉字底部对齐
#define ASCII_WIDTH 6
#define ASCII_OFFSET_Y 5

namespace {

// Adafruit_GFX 1.13 起把 textcolor 改为 protected 且没有读取接口。
// 探针类不新增成员，与基类布局一致，仅用于只读当前文本颜色（不改任何状态）。
struct GfxColorProbe : public Adafruit_GFX {
  using Adafruit_GFX::textcolor;
  GfxColorProbe() : Adafruit_GFX(1, 1) {}
};

uint16_t currentTextColor(Adafruit_GFX* display) {
  return reinterpret_cast<GfxColorProbe*>(display)->textcolor;
}

// UTF-8 三字节字符 -> 字模指针；ASCII 或其他字符返回 nullptr
const uint8_t* findGlyph(uint32_t codepoint) {
  int lo = 0;
  int hi = CJK_GLYPH_COUNT - 1;
  const uint8_t target[3] = {
      static_cast<uint8_t>(0xE0 | (codepoint >> 12)),
      static_cast<uint8_t>(0x80 | ((codepoint >> 6) & 0x3F)),
      static_cast<uint8_t>(0x80 | (codepoint & 0x3F)),
  };

  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    const uint8_t* entry = &CJK_CHARS[mid * 3];
    int cmp = 0;
    for (int i = 0; i < 3; i++) {
      if (entry[i] != target[i]) {
        cmp = (entry[i] < target[i]) ? -1 : 1;
        break;
      }
    }
    if (cmp == 0) {
      return CJK_GLYPHS[mid];
    }
    if (cmp < 0) {
      lo = mid + 1;
    } else {
      hi = mid - 1;
    }
  }
  return nullptr;
}

// 返回绘制消耗的宽度
int16_t drawAt(Adafruit_GFX* display, int16_t x, int16_t y, const char* text) {
  int16_t cursorX = x;
  const uint8_t* p = reinterpret_cast<const uint8_t*>(text);

  while (*p) {
    if (*p < 0x80) {
      display->setCursor(cursorX, y + ASCII_OFFSET_Y);
      display->write(*p++);
      cursorX += ASCII_WIDTH;
      continue;
    }

    uint32_t codepoint = 0;
    int extra = 0;
    if ((*p & 0xE0) == 0xC0) {
      codepoint = *p & 0x1F;
      extra = 1;
    } else if ((*p & 0xF0) == 0xE0) {
      codepoint = *p & 0x0F;
      extra = 2;
    } else if ((*p & 0xF8) == 0xF0 && *p <= 0xF4) {
      codepoint = *p & 0x07;
      extra = 3;
    } else {  // 非法/单字节高位字符（如 0xF7 度符号），交给内置字体
      display->setCursor(cursorX, y + ASCII_OFFSET_Y);
      display->write(*p++);
      cursorX += ASCII_WIDTH;
      continue;
    }
    for (int i = 1; i <= extra; i++) {
      codepoint = (codepoint << 6) | (p[i] & 0x3F);
    }
    p += extra + 1;

    const uint8_t* glyph = findGlyph(codepoint);
    if (glyph) {
      display->drawBitmap(cursorX, y, glyph, CJK_GLYPH_W, CJK_GLYPH_H, currentTextColor(display));
    }
    cursorX += CJK_GLYPH_W;
  }

  return cursorX - x;
}

}  // namespace

void drawCN(Adafruit_GFX* display, const char* text) {
  if (!display || !text) {
    return;
  }
  int16_t x = display->getCursorX();
  int16_t y = display->getCursorY();
  int16_t width = drawAt(display, x, y, text);
  display->setCursor(x + width, y);
}

void drawCN(Adafruit_GFX* display, int16_t x, int16_t y, const char* text) {
  if (!display || !text) {
    return;
  }
  drawAt(display, x, y, text);
}

int16_t textWidthCN(const char* text) {
  if (!text) {
    return 0;
  }
  int16_t width = 0;
  const uint8_t* p = reinterpret_cast<const uint8_t*>(text);
  while (*p) {
    if (*p < 0x80) {
      width += ASCII_WIDTH;
      p++;
    } else if ((*p & 0xF0) == 0xE0) {
      width += CJK_GLYPH_W;
      p += 3;
    } else if ((*p & 0xE0) == 0xC0) {
      width += CJK_GLYPH_W;
      p += 2;
    } else if ((*p & 0xF8) == 0xF0 && *p <= 0xF4) {
      width += CJK_GLYPH_W;
      p += 4;
    } else {  // 单字节高位字符（度符号等）按内置字体宽度计算
      width += ASCII_WIDTH;
      p++;
    }
  }
  return width;
}
