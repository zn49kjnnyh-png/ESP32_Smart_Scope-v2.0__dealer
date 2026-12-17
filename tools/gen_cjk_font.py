#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""生成 16x16 中文点阵字库头文件（仅包含界面实际用到的汉字子集）。

用法：python tools/gen_cjk_font.py
产物：src/cjk_font.h  （const uint8_t CJK_GLYPHS[][32] + UTF-8 索引表）
新增中文文案后重跑本脚本即可。

字库取材：Windows SimHei 16px（黑体在小字号单色屏上笔画最清晰）。
"""
import os
from PIL import Image, ImageDraw, ImageFont

FONT_PATH = r"C:\Windows\Fonts\simhei.ttf"
FONT_SIZE = 16
GLYPH_W = 16
GLYPH_H = 16
THRESHOLD = 110

# 所有会显示在 OLED 上的中文文案（改文案时同步这里，或直接重跑脚本前把新文案加进来）
TEXTS = [
    # 主菜单 / 通用
    "主菜单", "确认退出", "是", "否", "退出", "退出?", "保存", "保存退出", "保存设置",
    "返回", "确定", "取消", "开", "关",
    # 各项设置页标题
    "准星设置", "弹道点设置", "传感器校准", "弹药计数", "预设管理", "测距仪",
    "弹道校准", "安装角度", "电子罗盘", "弹速设置", "风偏补偿", "子菜单模板",
    # 准星
    "类型:", "简单", "丁字", "双圈", "环点", "猪头", "指针",
    # 弹道点
    "弹道点", "显示模式:", "倾斜模式:", "实心", "闪烁", "关闭",
    # 传感器
    "陀螺仪", "采样中...", "校准完成", "请保持静止!", "校准中",
    # 弹药
    "容量:", "射击检测:", "正常", "待机", "检测中", "未知", "最大振动:",
    # 弹种
    "弹种设置", "弹种:", "水弹", "软弹", "弹重:",
    # 弹速
    "初速:",
    # 弹道校准
    "校准", "校准 %dm", "完成", "偏移",
    # 罗盘
    "罗盘设置", "航向:", "状态:", "微调", "归零",
    # 安装角度
    "安装角度偏移", "调整准星", "像素",
    # 预设
    "预设1", "预设2", "预设3", "预设",
    # 测距
    "测距", "距离:", "无信号", "模式:", "单次", "连续",
    # 风偏
    "风速:", "风向:",
    # 模板
    "参数1:", "参数2:", "上下:选择", "左右:调节",
    # 自检
    "系统自检", "设备:", "存储:", "通过", "失败",
    # 快速归零
    "快速归零",
    # 显示设置
    "显示设置", "对比度:",
    # 启动页
    "智能瞄具",
]

def collect_chars():
    chars = set()
    for t in TEXTS:
        for ch in t:
            if ord(ch) > 0x7F:
                chars.add(ch)
    return sorted(chars, key=ord)

def render_glyph(ch, font):
    img = Image.new("L", (GLYPH_W, GLYPH_H), 0)
    d = ImageDraw.Draw(img)
    d.text((0, 0), ch, font=font, fill=255)
    pixels = [[1 if img.getpixel((x, y)) >= THRESHOLD else 0 for x in range(GLYPH_W)]
              for y in range(GLYPH_H)]
    # 去掉右侧整列为空的 1px 位移噪声：若整列全空且字形偏左则左移
    return pixels

def pack(pixels):
    out = []
    for y in range(GLYPH_H):
        b0 = 0
        b1 = 0
        for x in range(GLYPH_W):
            if pixels[y][x]:
                if x < 8:
                    b0 |= 1 << (7 - x)
                else:
                    b1 |= 1 << (15 - x)
        out.extend([b0, b1])
    return out

def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    font = ImageFont.truetype(FONT_PATH, FONT_SIZE)
    chars = collect_chars()
    glyphs = [pack(render_glyph(c, font)) for c in chars]

    lines = []
    lines.append("// 由 tools/gen_cjk_font.py 自动生成，请勿手工编辑。")
    lines.append("// SimHei 16px 点阵，仅包含界面用到的 %d 个汉字。" % len(chars))
    lines.append("#ifndef CJK_FONT_H")
    lines.append("#define CJK_FONT_H")
    lines.append("")
    lines.append("#include <stdint.h>")
    lines.append("")
    lines.append("#define CJK_GLYPH_W %d" % GLYPH_W)
    lines.append("#define CJK_GLYPH_H %d" % GLYPH_H)
    lines.append("#define CJK_GLYPH_COUNT %d" % len(chars))
    lines.append("")
    # UTF-8 索引串：每个汉字固定 3 字节，按码点升序，便于二分查找
    utf8 = "".join(chars).encode("utf-8")
    hexbytes = ", ".join("0x%02X" % b for b in utf8)
    lines.append("// UTF-8 编码字符表（每个 3 字节，按码点升序）")
    lines.append("static const uint8_t CJK_CHARS[] = {")
    for i in range(0, len(utf8), 24):
        lines.append("  " + ", ".join("0x%02X" % b for b in utf8[i:i + 24]) + ",")
    lines.append("};")
    lines.append("")
    lines.append("// 字模：每字 %d 字节，逐行 2 字节（MSB 在左）" % (GLYPH_H * GLYPH_W // 8))
    lines.append("static const uint8_t CJK_GLYPHS[CJK_GLYPH_COUNT][%d] = {" % (GLYPH_H * GLYPH_W // 8))
    for ch, g in zip(chars, glyphs):
        body = ", ".join("0x%02X" % b for b in g)
        lines.append("  {%s},  // %s" % (body, ch))
    lines.append("};")
    lines.append("")
    lines.append("#endif  // CJK_FONT_H")

    out = os.path.join(root, "src", "cjk_font.h")
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")

    # 预览图：验证点阵效果
    prev = Image.new("1", (len(chars) * (GLYPH_W + 1), GLYPH_H), 0)
    px = prev.load()
    for i, g in enumerate(glyphs):
        for y in range(GLYPH_H):
            for x in range(GLYPH_W):
                byte = g[y * 2 + (0 if x < 8 else 1)]
                bit = (byte >> (7 - x)) & 0x01 if x < 8 else (byte >> (15 - x)) & 0x01
                if bit:
                    px[i * (GLYPH_W + 1) + x, y] = 1
    prev.resize((prev.width * 4, prev.height * 4), Image.NEAREST).save(
        os.path.join(root, "tools", "font_preview.png"))
    print("chars:", len(chars), "-> ", out)

if __name__ == "__main__":
    main()
