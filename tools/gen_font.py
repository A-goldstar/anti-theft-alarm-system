#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
中文字模生成脚本
================
用 PIL 渲染 Windows 字体，生成 BSP/bsp_font.c / bsp_font.h（SSD1306 OLED 用）。

生成内容：
  1. 6x8  ASCII 字模（95 个可打印字符）   - 8 字节/字符，每字节 = 一行 6 位（MSB 左）
  2. 8x16 ASCII 字模（95 个可打印字符）   - 16 字节/字符，每字节 = 一行 8 位（MSB 左）
  3. 16x16 中文子集字模（逐行式）          - 32 字节/字：第 2r/2r+1 字节 = 第 r 行的
                                            左 8 位 / 右 8 位（MSB 左），共 16 行

【重要】中文不用源码字符串字面量（规避 Keil/ARMCC 对 UTF-8/GB2312 编码的混乱），
而是给每个汉字一个 ASCII 枚举名（CH_XXX），代码里用枚举 ID 拼显示串。
取模方向（逐行式/阴码/顺向）与 bsp_oled.c 的显示函数严格一致，请勿手改生成文件。

用法：
    pip install pillow
    python tools/gen_font.py
依赖：Windows 系统字体 simsun.ttc（宋体）、consola.ttf / consolab.ttf（等宽）
"""
import os

from PIL import Image, ImageDraw, ImageFont

# ---------------------------------------------------------------------------
# 配置：按使用场景分组的 (枚举名, 汉字) 列表。新增汉字时在此追加一行，重新生成即可。
# 枚举名必须为合法 C 标识符且不重复；顺序即枚举值顺序。
# ---------------------------------------------------------------------------
CN_CHARS = [
    # 待机标题 / 状态
    ("CH_ZHI", "智"), ("CH_NENG", "能"), ("CH_FANG", "防"), ("CH_THEFT", "盗"),
    ("CH_ALARM", "报"), ("CH_WARN", "警"), ("CH_SYSTEM", "系"), ("CH_TONG", "统"),
    ("CH_ARM", "布"), ("CH_MID", "中"), ("CH_STATE", "状"), ("CH_TAI", "态"),
    ("CH_RECOVER", "恢"), ("CH_FU", "复"),
    # 待机提示
    ("CH_HOLD", "长"), ("CH_PRESS", "按"), ("CH_KEY", "键"), ("CH_VIEW", "看"),
    ("CH_RECORD", "记"), ("CH_LOG", "录"),
    # 触发 / 倒计时
    ("CH_CHECK", "检"), ("CH_MEASURE", "测"), ("CH_ARRIVE", "到"), ("CH_SHIFT", "移"),
    ("CH_MOTION", "动"), ("CH_OPEN", "开"), ("CH_DOOR", "门"), ("CH_SEC", "秒"),
    ("CH_LATER", "后"),
    # 报警 / 密码
    ("CH_DOING", "正"), ("CH_ING", "在"),
    ("CH_INPUT", "输"), ("CH_ENTER", "入"), ("CH_SECRET", "密"), ("CH_PASSWD", "码"),
    ("CH_SOLVE", "解"), ("CH_DISARM", "除"),
    ("CH_CONFIRM", "确"), ("CH_REN", "认"),
    # 记录翻看
    ("CH_PREV", "下"), ("CH_ONE", "一"), ("CH_ITEM", "条"), ("CH_QUIT", "退"),
    ("CH_LEAVE", "出"),
    ("CH_TIME", "时"), ("CH_CLOCK", "间"), ("CH_UNSET", "未"), ("CH_SET", "设"),
    ("CH_DEV", "置"),
    ("CH_NONE", "无"), ("CH_WRONG", "错"), ("CH_ERROR", "误"),
]

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BSP_DIR = os.path.join(REPO_ROOT, "BSP")
FONT_CN_PATH = os.path.join("C:", os.sep, "Windows", "Fonts", "simsun.ttc")   # 宋体
FONT_6x8_PATH = os.path.join("C:", os.sep, "Windows", "Fonts", "consola.ttf")
FONT_8x16_PATH = os.path.join("C:", os.sep, "Windows", "Fonts", "consolab.ttf")


def char_bitmap(text, font, cell_w, cell_h):
    """渲染单个字符，裁边后按最小比例缩放到 cell 内居中，返回 (cell_w x cell_h) 二值图。"""
    img = Image.new("L", (cell_w * 2, cell_h * 2), 0)
    d = ImageDraw.Draw(img)
    d.text((0, 0), text, fill=255, font=font)
    bbox = img.getbbox()
    if bbox is None:
        return None
    gw, gh = bbox[2] - bbox[0], bbox[3] - bbox[1]
    scale = min(cell_w / gw, cell_h / gh)
    w, h = max(1, int(round(gw * scale))), max(1, int(round(gh * scale)))
    glyph = img.crop(bbox).resize((w, h), Image.LANCZOS)
    canvas = Image.new("L", (cell_w, cell_h), 0)
    canvas.paste(glyph, ((cell_w - w) // 2, (cell_h - h) // 2))
    return canvas


def row_bytes(img, width_bits):
    """逐行取位：每行 width_bits 位，MSB 在左，返回每行 1 个字节（width_bits<=8）"""
    if img is None:
        return bytes(8)
    px = img.load()
    out = bytearray()
    w, h = img.size
    for r in range(h):
        b = 0
        for c in range(w):
            if px[c, r] > 127:
                b |= 1 << (width_bits - 1 - c)
        out.append(b)
    return bytes(out)


def cn_glyph(img):
    """16x16 中文取模：逐行式，第 2r/2r+1 字节 = 第 r 行左 8 位/右 8 位，MSB 左。"""
    if img is None:
        return bytes(32)
    px = img.load()
    out = bytearray()
    for r in range(16):
        b0 = b1 = 0
        for c in range(8):
            if px[c, r] > 127:
                b0 |= 1 << (7 - c)
        for c in range(8, 16):
            if px[c, r] > 127:
                b1 |= 1 << (15 - c)
        out += bytes((b0, b1))
    return bytes(out)


def build_ascii(font_path, size, cell_w, cell_h):
    font = ImageFont.truetype(font_path, size)
    return {code: row_bytes(char_bitmap(chr(code), font, cell_w, cell_h), cell_w)
            for code in range(0x20, 0x7F)}


# ---------------------------------------------------------------------------
# 手绘修正：PIL 的"裁边后放大填满字格"会把标点放大得过于粗大
# （冒号变成两个几乎占满字格的大色块），这里用紧凑的冒号字模覆盖。
# ---------------------------------------------------------------------------
OVERRIDE_6x8 = {
    ':': [0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x00],
}

OVERRIDE_8x16 = {
    ':': [0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x18, 0x00,
          0x00, 0x00, 0x18, 0x18, 0x18, 0x00, 0x00, 0x00],
}


def apply_overrides(table, overrides):
    for ch, rows in overrides.items():
        table[ord(ch)] = bytes(rows)
    return table


def build_cn():
    font = ImageFont.truetype(FONT_CN_PATH, 32)
    return [(name, ch, cn_glyph(char_bitmap(ch, font, 16, 16))) for name, ch in CN_CHARS]


def main():
    os.makedirs(BSP_DIR, exist_ok=True)

    t6 = build_ascii(FONT_6x8_PATH, 16, 6, 8)
    t8 = build_ascii(FONT_8x16_PATH, 16, 8, 16)
    apply_overrides(t6, OVERRIDE_6x8)
    apply_overrides(t8, OVERRIDE_8x16)
    cn = build_cn()

    # 去重（按汉字）
    seen = set()
    cn = [e for e in cn if not (e[1] in seen or seen.add(e[1]))]

    lines = [
        "/*",
        " * bsp_font.c -- 字模数据，由 tools/gen_font.py 自动生成，请勿手改！",
        " * 6x8 ASCII: 95 字符, 每字 8 字节(每行6位, MSB左)",
        " * 8x16 ASCII: 95 字符, 每字 16 字节(每行8位, MSB左)",
        " * 16x16 中文: 逐行式/阴码/顺向, 每字 32 字节",
        " *   glyph[2r]   = 第 r 行左 8 位 (col0..7,  MSB=col0)",
        " *   glyph[2r+1] = 第 r 行右 8 位 (col8..15, MSB=col8)",
        " */",
        '#include "bsp_font.h"',
        "",
    ]

    # ---- 6x8 ASCII ----
    lines.append("/* 6x8 ASCII 字模，下标 = 字符码 - 0x20 */")
    lines.append("const uint8_t g_font6x8[95][8] = {")
    for code in range(0x20, 0x7F):
        g = t6[code]
        lines.append("    /* %c */ { %s }," % (chr(code), ", ".join("0x%02X" % b for b in g)))
    lines.append("};")
    lines.append("")

    # ---- 8x16 ASCII ----
    lines.append("/* 8x16 ASCII 字模，下标 = 字符码 - 0x20 */")
    lines.append("const uint8_t g_font8x16[95][16] = {")
    for code in range(0x20, 0x7F):
        g = t8[code]
        lines.append("    /* %c */ { %s }," % (chr(code), ", ".join("0x%02X" % b for b in g)))
    lines.append("};")
    lines.append("")

    # ---- 16x16 中文（按枚举名顺序） ----
    lines.append("/* 16x16 中文子集，顺序与 bsp_font.h 中枚举一一对应 */")
    lines.append("const uint8_t cn_font16x16[CN_FONT_COUNT][32] = {")
    for name, ch, g in cn:
        lines.append("    /* %s = %s */ { %s }," % (name, ch,
                      ", ".join("0x%02X" % b for b in g)))
    lines.append("};")

    with open(os.path.join(BSP_DIR, "bsp_font.c"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")

    # ---- 头文件 ----
    enum_lines = ["    " + name + " = 0," if i == 0 else "    " + name + ","
                  for i, (name, ch, _g) in enumerate(cn)]
    hdr = """/* bsp_font.h -- 字模声明，由 tools/gen_font.py 自动生成，请勿手改 */
#ifndef __BSP_FONT_H
#define __BSP_FONT_H

#include <stdint.h>

#define FONT_ASCII_OFFSET  0x20    /* ASCII 表下标偏移 */

/* 16x16 中文子集：枚举 ID（显示串用 ID 拼，规避源码编码问题） */
typedef enum {
%s
} CN_ID_t;

#define CN_FONT_COUNT (%d)

extern const uint8_t g_font6x8[95][8];        /* 6x8  ASCII，下标 = 字符码 - 0x20 */
extern const uint8_t g_font8x16[95][16];      /* 8x16 ASCII，下标 = 字符码 - 0x20 */
extern const uint8_t cn_font16x16[CN_FONT_COUNT][32]; /* 16x16 中文，下标 = CN_ID_t */

#endif /* __BSP_FONT_H */
""" % ("\n".join(enum_lines), len(cn))
    with open(os.path.join(BSP_DIR, "bsp_font.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write(hdr)

    print("OK: %d 中文(16x16) + 95 ASCII 6x8 + 95 ASCII 8x16" % len(cn))
    bad = [e[0] for e in cn if all(b == 0 for b in e[2])]
    if bad:
        print("警告: 以下字模全 0: %s" % bad)


if __name__ == "__main__":
    main()
