#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""直接从 src/cjk_font.h 解析字模并渲染 128x64 界面，验证实际烧进固件的点阵效果。

用法：python tools/preview_from_font.py
产物：tools/screen_*.png（4 倍放大）
"""
import os
import re
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, H = 128, 64


def load_font():
    text = open(os.path.join(ROOT, "src", "cjk_font.h"), encoding="utf-8").read()
    font = {}
    for m in re.finditer(r"\{([^}]*)\},\s*//\s*(\S)", text):
        data = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(1))]
        font[m.group(2)] = data
    return font


FONT = load_font()


class Screen:
    def __init__(self):
        self.img = Image.new("1", (W, H), 0)
        self.px = self.img.load()
        self.color = 1

    def rect(self, x, y, w, h, color):
        for yy in range(max(0, y), min(H, y + h)):
            for xx in range(max(0, x), min(W, x + w)):
                self.px[xx, yy] = color

    def text(self, x, y, s):
        """ASCII 用占位 6x7 实心块表示（固件用内置字体），汉字用真实字模。"""
        cx = x
        for ch in s:
            if ord(ch) < 0x80:
                if ch != " ":
                    self.rect(cx, y + 5, 5, 7, self.color)
                cx += 6
                continue
            data = FONT.get(ch)
            if not data:
                raise KeyError("字库缺少字符: %s" % ch)
            for row in range(16):
                hi, lo = data[row * 2], data[row * 2 + 1]
                for col in range(16):
                    bit = (hi >> (7 - col)) & 1 if col < 8 else (lo >> (15 - col)) & 1
                    if bit and 0 <= y + row < H and 0 <= cx + col < W:
                        self.px[cx + col, y + row] = self.color
            cx += 16
        return cx

    def width(self, s):
        return sum(6 if ord(c) < 0x80 else 16 for c in s)

    def save(self, name):
        self.img.resize((W * 4, H * 4), Image.NEAREST).save(os.path.join(ROOT, "tools", name))


def main_menu():
    m = Screen()
    m.rect(0, 0, W, 16, 1)
    m.color = 0
    m.text(5, 0, "主菜单")
    m.color = 1
    items = ["准星设置", "弹道点设置", "传感器校准"]
    for i, t in enumerate(items):
        y = 16 + i * 16
        if i == 1:
            m.rect(0, y, W, 16, 1)
            m.color = 0
        m.text(6, y, t)
        m.color = 1
    m.save("screen_main_menu.png")


def arc_points():
    m = Screen()
    m.rect(0, 0, W, 16, 1)
    m.color = 0
    m.text(5, 0, "弹道点")
    m.color = 1
    rows = [("显示模式:", "实心"), ("倾斜模式:", "关"), ("保存退出", None)]
    for i, (label, value) in enumerate(rows):
        y = 16 + i * 16
        if i == 2:
            m.rect(5, y, W - 10, 16, 1)
            m.color = 0
        m.text(8, y, label)
        if value:
            m.text(W - m.width(value) - 6, y, value)
        m.color = 1
    m.save("screen_arc_points.png")


def ammo():
    m = Screen()
    m.rect(0, 0, W, 16, 1)
    m.color = 0
    m.text(5, 0, "弹药计数")
    m.color = 1
    m.text(6, 16, "容量:")
    m.text(W - m.width("30") - 8, 16, "30")
    m.text(6, 32, "检测:")
    m.text(W - m.width("检测中") - 8, 32, "检测中")
    m.text(6, 48, "保存退出")
    m.save("screen_ammo.png")


def ammo_type():
    m = Screen()
    m.rect(0, 0, W, 16, 1)
    m.color = 0
    m.text(5, 0, "弹种设置")
    m.color = 1
    rows = [("弹种:", "软弹"), ("初速:", "35m/s"), ("弹重:", "1.0g")]
    for i, (label, value) in enumerate(rows):
        y = 16 + i * 16
        if i == 0:
            m.rect(0, y, W, 16, 1)
            m.color = 0
        m.text(6, y, label)
        m.text(W - m.width(value) - 8, y, value)
        m.color = 1
    m.text(W - 8, 48, "v")
    m.save("screen_ammo_type.png")


if __name__ == "__main__":
    main_menu()
    arc_points()
    ammo()
    ammo_type()
    print("ok, glyphs:", len(FONT))
