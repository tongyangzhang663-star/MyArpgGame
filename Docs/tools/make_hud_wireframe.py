# -*- coding: utf-8 -*-
"""Draw the S1 debug HUD wireframe (16:9) used in the content/UI spec."""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent
DOCS = ROOT.parent
OUT = DOCS / "assets" / "hud_s1_v02_wireframe.png"

W, H = 1600, 900
BG = "#F7F9FC"
VIEW = "#E9EEF5"
NAVY = "#1F3A5F"
ORANGE = "#F26B21"
INK = "#253246"
GRAY = "#6B7A8F"
LINE = "#CFD8E3"
HP = "#4CAF50"
STAMINA = "#F2B234"
ENEMY = "#D9534F"
PANEL = "#FFFFFF"

FONT_REG = "C:/Windows/Fonts/msyh.ttc"
FONT_BOLD = "C:/Windows/Fonts/msyhbd.ttc"


def font(size: int, bold: bool = False):
    return ImageFont.truetype(FONT_BOLD if bold else FONT_REG, size)


img = Image.new("RGB", (W, H), BG)
d = ImageDraw.Draw(img)


def rr(box, radius, fill, outline=None, width=1):
    d.rounded_rectangle(box, radius=radius, fill=fill, outline=outline, width=width)


def text(xy, value, size, color=INK, bold=False, anchor="la"):
    d.text(xy, value, font=font(size, bold), fill=color, anchor=anchor)


def panel(x, y, w, h, title="", tag=None, tag_color=GRAY):
    rr((x, y, x + w, y + h), 10, PANEL, LINE, 2)
    if title:
        text((x + 16, y + 10), title, 24, NAVY, True)
    if tag:
        text((x + w - 16, y + 14), tag, 15, tag_color, False, "ra")


def bar(x, y, w, h, ratio, color, label=None, label_size=13):
    rr((x, y, x + w, y + h), 5, "#DDE4ED")
    if ratio > 0:
        rr((x, y, x + max(8, int(w * ratio)), y + h), 5, color)
    if label:
        text((x + w - 10, y + h / 2), label, label_size, "#FFFFFF", True, "rm")


def dashed_rect(box, color=LINE, dash=12, gap=8, width=2):
    x0, y0, x1, y1 = box
    for x in range(x0, x1, dash + gap):
        d.line((x, y0, min(x + dash, x1), y0), fill=color, width=width)
        d.line((x, y1, min(x + dash, x1), y1), fill=color, width=width)
    for y in range(y0, y1, dash + gap):
        d.line((x0, y, x0, min(y + dash, y1)), fill=color, width=width)
        d.line((x1, y, x1, min(y + dash, y1)), fill=color, width=width)


# Game viewport and safe area.
d.rounded_rectangle((40, 40, 1560, 860), radius=16, fill=VIEW, outline=LINE, width=3)
dashed_rect((120, 80, 1480, 820), "#C4CEDB")
text((134, 86), "安全区 5%", 14, "#9AA7B8")
text((800, 170), "背景：灰盒测试场（第三人称越肩视角）· S1 Q1-B · 2–4 人 Listen Server PIE", 20, "#97A4B6", False, "ma")

# Floor perspective grid.
horizon_y = 445
for y in (495, 555, 625, 705, 795):
    d.line((70, y, 1530, y), fill="#D6DFEA", width=2)
for x in range(120, 1500, 120):
    d.line((800 + (x - 800) * 0.35, horizon_y, x, 850), fill="#D6DFEA", width=1)
d.line((40, horizon_y, 1560, horizon_y), fill="#C9D4E1", width=2)

# Simple training dummy in the arena.
d.ellipse((760, 520, 840, 548), fill="#C7D1DE")
d.rounded_rectangle((778, 395, 822, 526), radius=14, fill="#B7C3D2", outline=NAVY, width=2)
d.ellipse((782, 352, 818, 388), fill="#B7C3D2", outline=NAVY, width=2)
d.line((746, 370, 774, 408), fill=ORANGE, width=3)
d.line((854, 370, 826, 408), fill=ORANGE, width=3)
text((800, 565), "训练假人", 18, NAVY, True, "ma")

# A. Target panel.
panel(520, 56, 560, 92, "A 目标 · 训练假人", "服务器权威 · 各客户端一致")
bar(540, 100, 520, 24, 1.0, ENEMY, "10000 / 10000", 15)

# Build stamp.
panel(56, 56, 380, 72)
text((72, 65), "构建 demo-s1b · L_CombatGym", 21, NAVY, True)
text((72, 94), "FPS 60 · 帧时间 4.0 ms · 每客户端一份 HUD", 15, GRAY)

# E. Debug toggles.
panel(1160, 56, 384, 72, "E 调试开关")
text((1176, 99), "F1 日志 · F2 伤害数字 · F3 无敌帧", 16, ORANGE, True)

# D. Event log.
panel(56, 536, 370, 216, "D 事件日志（F1）", "默认开")
log_lines = [
    ("00:03.2", "普攻 命中 -100", "#4A5B70"),
    ("00:03.8", "闪避成功", "#2E8B57"),
    ("00:03.8", "闪避攻击已触发", ORANGE),
    ("00:04.2", "闪避攻击 命中 -130", "#4A5B70"),
    ("00:06.0", "训练假人重置 10000/10000", GRAY),
]
for idx, (ts, msg, color) in enumerate(log_lines):
    y = 582 + idx * 28
    text((72, y), ts, 15, "#98A6B8")
    text((154, y), msg, 16, color, idx in (1, 2))

# B. Hero status.
panel(442, 724, 578, 110, "B 自身 · 测试英雄", "闪避攻击 2.8s", ORANGE)
bar(462, 768, 538, 20, 1.0, HP, "1000 / 1000", 14)
bar(462, 795, 538, 14, 1.0, STAMINA, "耐力 100 / 100 · 闪避消耗 25", 12)

# C. Skills and dodge.
panel(1040, 724, 504, 110, "C 技能与闪避", "仅 LMB / Q / Shift")
slots = [
    ("LMB", "闪避攻击", "130"),
    ("Q", "技能一（6s）", "3.2"),
    ("Shift", "闪避（-25 耐力）", "25"),
]
for idx, (key, name, cd) in enumerate(slots):
    x = 1068 + idx * 132
    y = 766
    rr((x, y, x + 120, y + 56), 8, NAVY)
    if cd and idx == 1:
        rr((x + 2, y + 2, x + 118, y + 54), 7, "#5A6B82")
    text((x + 10, y + 4), key, 14, ORANGE, True)
    text((x + 60, y + 28), cd or "—", 22, "#FFFFFF", True, "mm")
    text((x + 60, y + 49), name, 11, "#C9D4E1", False, "mm")

# Footer hint.
text((1504, 846), "线框仅为布局与信息层级示意，不代表最终美术；每客户端显示自机状态与共享假人状态", 14, "#8C99AA", False, "ra")

OUT.parent.mkdir(parents=True, exist_ok=True)
img.save(OUT)
print(f"Wrote {OUT}")
