#include "oled_partial.h"

#include <Wire.h>
#include <string.h>

#include "config.h"

#define OLED_PAGES (SCREEN_HEIGHT / 8)

namespace {

uint8_t sPrev[SCREEN_WIDTH * OLED_PAGES];   // 上一帧（页式布局）
bool sPrevValid = false;
// 默认关闭增量差分刷新：始终“页寻址模式整屏发送”，彻底避免新旧帧缓存不同步造成的
// 叠影/残影/只刷局部把旧画面留在屏上。需要省 I2C 带宽时再开启。
bool sEnabled = false;

// 发送一页内 [colStart, colStart+len) 的列数据
void writePageRange(uint8_t page, uint8_t colStart, const uint8_t* data, uint8_t len) {
  if (len == 0) return;

  // 命令包：页寻址模式 + 页地址 + 列起始（低4位/高4位）
  Wire.beginTransmission(SCREEN_ADDRESS);
  Wire.write((uint8_t)0x00);                                  // Co=0, D/C#=0 → 后续为命令
  Wire.write((uint8_t)0x20); Wire.write((uint8_t)0x02);       // 页寻址模式
  Wire.write((uint8_t)(0xB0 | (page & 0x07)));                // 页地址
  Wire.write((uint8_t)(colStart & 0x0F));                     // 列地址低 4 位
  Wire.write((uint8_t)(0x10 | (colStart >> 4)));              // 列地址高 4 位
  Wire.endTransmission();

  // 数据包：分块发送（ESP32 Wire 默认缓冲 128 B；控制字节 0x40 + 120 数据 = 121 B 安全）
  const uint8_t kChunk = 120;
  for (uint8_t off = 0; off < len; off += kChunk) {
    const uint8_t n = (len - off > kChunk) ? kChunk : (uint8_t)(len - off);
    Wire.beginTransmission(SCREEN_ADDRESS);
    Wire.write((uint8_t)0x40);                                // Co=0, D/C#=1 → 后续为显存数据
    Wire.write(data + off, n);
    Wire.endTransmission();
  }
}

void fullFlush(Adafruit_SSD1306* d, uint8_t* cur) {
  for (int p = 0; p < OLED_PAGES; p++) {
    writePageRange((uint8_t)p, 0, cur + p * SCREEN_WIDTH, (uint8_t)SCREEN_WIDTH);
  }
  memcpy(sPrev, cur, sizeof(sPrev));
  sPrevValid = true;
}

}  // namespace

void oledPartialInvalidate() { sPrevValid = false; }

void oledPartialSetEnabled(bool on) {
  sEnabled = on;
  sPrevValid = false;
}

bool oledPartialEnabled() { return sEnabled; }

void oledPartialFlush(Adafruit_SSD1306* d) {
  if (!d) return;
  uint8_t* cur = d->getBuffer();
  if (!cur) return;

  const bool usePartial = sEnabled && sPrevValid &&
                          d->width() == SCREEN_WIDTH && d->height() == SCREEN_HEIGHT;

  if (!usePartial) {
    fullFlush(d, cur);
    return;
  }

  for (int p = 0; p < OLED_PAGES; p++) {
    const uint8_t* c = cur + p * SCREEN_WIDTH;
    const uint8_t* v = sPrev + p * SCREEN_WIDTH;

    int c0 = -1, c1 = -1;
    for (int x = 0; x < SCREEN_WIDTH; x++) {
      if (c[x] != v[x]) {
        if (c0 < 0) c0 = x;
        c1 = x;
      }
    }
    if (c0 < 0) continue;   // 本页无变化
    writePageRange((uint8_t)p, (uint8_t)c0, c + c0, (uint8_t)(c1 - c0 + 1));
  }
  memcpy(sPrev, cur, sizeof(sPrev));
}
