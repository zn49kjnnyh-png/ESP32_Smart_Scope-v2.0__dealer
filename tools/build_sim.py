#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""从固件源码中提取字模/位图，生成网页模拟器用的 sim/assets.js。

数据来源（与固件完全一致）：
  src/cjk_font.h                                    16x16 汉字点阵
  .pio/libdeps/*/Adafruit GFX Library*/glcdfont.c   内置 5x7 ASCII 字模
  src/crosshair_settings.cpp                        猪头 / 表情指针位图

用法：python tools/build_sim.py
"""
import glob
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def find_glcdfont():
    pattern = os.path.join(ROOT, ".pio", "libdeps", "*", "Adafruit GFX Library*", "glcdfont.c")
    hits = sorted(glob.glob(pattern))
    if not hits:
        raise SystemExit("找不到 glcdfont.c，请先 pio run 一次以下载依赖")
    return hits[0]


def parse_cjk():
    text = open(os.path.join(ROOT, "src", "cjk_font.h"), encoding="utf-8").read()
    glyphs = {}
    for m in re.finditer(r"\{([^}]*)\},\s*//\s*(\S)", text):
        data = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(1))]
        glyphs[m.group(2)] = bytes(data).hex().upper()
    return glyphs


def parse_ascii():
    src = open(find_glcdfont(), encoding="utf-8").read()
    body = src.split("font[] PROGMEM = {", 1)[1].split("};", 1)[0]
    values = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", body)]
    if len(values) < 256 * 5:
        raise SystemExit("glcdfont 数据不足：%d" % len(values))
    out = []
    for code in range(256):
        out.append(bytes(values[code * 5:code * 5 + 5]).hex().upper())
    return out


def parse_bitmap(name):
    src = open(os.path.join(ROOT, "src", "crosshair_settings.cpp"), encoding="utf-8").read()
    start = src.index(name)
    body = src[src.index("{", start) + 1: src.index("}", start)]
    values = []
    for token in body.split(","):
        token = token.strip()
        if not token:
            continue
        values.append(int(token, 0))
    return bytes(values).hex().upper()


def main():
    cjk = parse_cjk()
    ascii_font = parse_ascii()
    pig = parse_bitmap("pig_head_bitmap_p1")
    meme = parse_bitmap("meme_bitmap_p1")

    out_dir = os.path.join(ROOT, "sim")
    os.makedirs(out_dir, exist_ok=True)

    lines = [
        "// 由 tools/build_sim.py 自动生成，请勿手工编辑。",
        "// ASCII 字模：Adafruit GFX glcdfont.c（每字符 5 字节）；汉字：src/cjk_font.h（每字 32 字节）。",
        "window.SIM_DATA = {",
        "  ascii: [%s]," % ", ".join('"%s"' % v for v in ascii_font),
        "  cjk: {%s}," % ", ".join('"%s": "%s"' % (k, v) for k, v in sorted(cjk.items())),
        '  pig: "%s",' % pig,
        '  meme: "%s",' % meme,
        "};",
        "",
    ]
    path = os.path.join(out_dir, "assets.js")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    print("assets.js:", len(cjk), "个汉字,", os.path.getsize(path), "字节")


if __name__ == "__main__":
    main()
