# -*- coding: utf-8 -*-
"""生成转场用的两个位图 Logo：DSD（正向）与 Dealer（斜体加粗）。
数据源：Adafruit glcdfont.c 的 5x7 ASCII；输出 C 头文件与模拟器 JS。
"""
import glob, os, re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCALE = 2


def load_font():
    p = sorted(glob.glob(os.path.join(ROOT, ".pio", "libdeps", "*", "Adafruit GFX Library*", "glcdfont.c")))[0]
    body = open(p, encoding="utf-8").read().split("font[] PROGMEM = {", 1)[1].split("};", 1)[0]
    vals = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", body)]
    return {c: vals[c * 5:c * 5 + 5] for c in range(256)}


def raster(text, font, bold=False, italic=False):
    gw, gh = 5 * SCALE, 7 * SCALE
    adv = 6 * SCALE
    W, H = adv * len(text) + (3 if bold else 0), gh
    grid = [[0] * W for _ in range(H)]
    for i, ch in enumerate(text):
        g = font[ord(ch)]
        for col in range(5):
            byte = g[col]
            for row in range(7):
                if not (byte >> row) & 1:
                    continue
                for sy in range(SCALE):
                    for sx in range(SCALE):
                        x = i * adv + col * SCALE + sx
                        y = row * SCALE + sy
                        if x < W and y < H:
                            grid[y][x] = 1
    if bold:
        for y in range(H):
            for x in range(W - 2, -1, -1):
                if grid[y][x]:
                    grid[y][x + 1] = 1
    if italic:
        shear_rows = 10
        for y in range(H):
            dx = round((H - 1 - y) / (H - 1) * 3)
            if dx <= 0:
                continue
            row = grid[y]
            for x in range(W - 1, -1, -1):
                row[x] = row[x - dx] if x - dx >= 0 else 0
    stride = (W + 7) // 8
    data = bytearray(stride * H)
    for y in range(H):
        for x in range(W):
            if grid[y][x]:
                data[y * stride + (x >> 3)] |= 0x80 >> (x & 7)
    return W, H, bytes(data)


def main():
    font = load_font()
    dw, dh, dsd_bytes = raster("DSD", font)
    ew, eh, dealer_bytes = raster("Dealer", font, bold=True, italic=True)
    dsd = ", ".join("0x%02X" % b for b in dsd_bytes)
    dealer = ", ".join("0x%02X" % b for b in dealer_bytes)

    h = os.path.join(ROOT, "src", "logo_assets.h")
    with open(h, "w", encoding="utf-8", newline="\n") as f:
        f.write("// 由 tools/gen_logo.py 自动生成（5x7 ASCII 放大 %d 倍，Dealer 加粗+斜体）\n" % SCALE)
        f.write("#ifndef LOGO_ASSETS_H\n#define LOGO_ASSETS_H\n\n#include <Arduino.h>\n\n")
        f.write("#define DSD_LOGO_W %d\n#define DSD_LOGO_H %d\n" % (dw, dh))
        f.write("static const uint8_t DSD_LOGO[] PROGMEM = {\n  %s\n};\n\n" % dsd)
        f.write("#define DEALER_LOGO_W %d\n#define DEALER_LOGO_H %d\n" % (ew, eh))
        f.write("static const uint8_t DEALER_LOGO[] PROGMEM = {\n  %s\n};\n\n" % dealer)
        f.write("#endif\n")

    j = os.path.join(ROOT, "sim", "logo_assets.js")
    with open(j, "w", encoding="utf-8", newline="\n") as f:
        f.write("// 由 tools/gen_logo.py 自动生成\nwindow.LOGO = {\n")
        f.write('  dsd: { w: %d, h: %d, data: "%s" },\n' % (dw, dh, dsd_bytes.hex().upper()))
        f.write('  dealer: { w: %d, h: %d, data: "%s" },\n' % (ew, eh, dealer_bytes.hex().upper()))
        f.write("};\n")
    print("DSD %dx%d, Dealer %dx%d" % (dw, dh, ew, eh))


if __name__ == "__main__":
    main()
