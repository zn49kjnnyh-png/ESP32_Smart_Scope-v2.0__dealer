#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""用生成好的点阵字模渲染 128x64 屏预览，用于验证中文排版效果。

用法：python tools/preview_mock.py
产物：tools/mock_main_menu.png / tools/mock_arc_points.png
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_cjk_font import collect_chars, render_glyph, FONT_PATH, FONT_SIZE, GLYPH_W, GLYPH_H
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, H = 128, 64

_ascii_font = ImageFont.truetype(FONT_PATH, 11)


class Mock:
    def __init__(self):
        self.img = Image.new("1", (W, H), 0)
        self.px = self.img.load()
        self.color = 1

    def fill_rect(self, x, y, w, h, color):
        for yy in range(max(0, y), min(H, y + h)):
            for xx in range(max(0, x), min(W, x + w)):
                self.px[xx, yy] = color

    def text(self, x, y, s):
        font = ImageFont.truetype(FONT_PATH, FONT_SIZE)
        cx = x
        for ch in s:
            if ord(ch) < 0x7F:
                # ASCII 用 6x7 近似（与 Adafruit GFX 默认字体同宽）
                tmp = Image.new("1", (6, 8), 0)
                ImageDraw.Draw(tmp).text((0, 0), ch, font=_ascii_font, fill=1)
                for yy in range(8):
                    for xx in range(6):
                        if tmp.getpixel((xx, yy)) and 0 <= cy_ok(y + 4 + yy) < H:
                            self.px[cx + xx, y + 4 + yy] = self.color
                cx += 6
            else:
                g = render_glyph(ch, font)
                for yy in range(GLYPH_H):
                    for xx in range(GLYPH_W):
                        if g[yy][xx] and 0 <= y + yy < H and 0 <= cx + xx < W:
                            self.px[cx + xx, y + yy] = self.color
                cx += GLYPH_W
        return cx

    def save(self, name):
        self.img.resize((W * 4, H * 4), Image.NEAREST).save(os.path.join(ROOT, "tools", name))


def cy_ok(v):
    return v


def header(m, title):
    m.fill_rect(0, 0, W, 16, 1)
    m.color = 0
    m.text(5, 0, title)
    m.color = 1


def main_menu():
    m = Mock()
    header(m, "主菜单")
    items = ["准星设置", "弹道点设置", "传感器校准"]
    for i, t in enumerate(items):
        y = 16 + i * 16
        if i == 1:
            m.fill_rect(2, y, W - 4, 16, 1)
            m.color = 0
        m.text(6, y, t)
        m.color = 1
    m.fill_rect(W - 10, 0, 8, 16, 0)
    m.color = 0
    m.text(W - 14, 56, "v")
    m.save("mock_main_menu.png")


def arc_points():
    m = Mock()
    header(m, "弹道点")
    rows = [("显示模式:", "实心"), ("倾斜模式:", "关"), ("保存退出", None)]
    for i, (label, value) in enumerate(rows):
        y = 16 + i * 16
        if i == 2:
            m.fill_rect(5, y, W - 10, 16, 1)
            m.color = 0
        m.text(8, y, label)
        if value:
            m.text(W - 8 - len(value) * 16, y, value)
        m.color = 1
    m.save("mock_arc_points.png")


if __name__ == "__main__":
    main_menu()
    arc_points()
    print("preview written:", os.path.join(ROOT, "tools"))
