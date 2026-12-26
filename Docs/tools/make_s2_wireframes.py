# -*- coding: utf-8 -*-
"""Draw the three S2 wireframes (16:9): startup entry, personal-world HUD, session panel."""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent
DOCS = ROOT.parent
ASSETS = DOCS / "assets"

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
SOFT = "#F8FAFD"

FONT_REG = "C:/Windows/Fonts/msyh.ttc"
FONT_BOLD = "C:/Windows/Fonts/msyhbd.ttc"


def font(size: int, bold: bool = False):
    return ImageFont.truetype(FONT_BOLD if bold else FONT_REG, size)


class Canvas:
    def __init__(self):
        self.img = Image.new("RGB", (W, H), BG)
        self.d = ImageDraw.Draw(self.img)

    def rr(self, box, radius, fill, outline=None, width=1):
        self.d.rounded_rectangle(box, radius=radius, fill=fill, outline=outline, width=width)

    def text(self, xy, value, size, color=INK, bold=False, anchor="la"):
        self.d.text(xy, value, font=font(size, bold), fill=color, anchor=anchor)

    def panel(self, x, y, w, h, title="", tag=None, tag_color=GRAY):
        self.rr((x, y, x + w, y + h), 10, PANEL, LINE, 2)
        if title:
            self.text((x + 16, y + 10), title, 22, NAVY, True)
        if tag:
            self.text((x + w - 16, y + 14), tag, 14, tag_color, False, "ra")

    def bar(self, x, y, w, h, ratio, color, label=None, label_size=13):
        self.rr((x, y, x + w, y + h), 5, "#DDE4ED")
        if ratio > 0:
            self.rr((x, y, x + max(8, int(w * ratio)), y + h), 5, color)
        if label:
            self.text((x + w - 8, y + h / 2), label, label_size, "#FFFFFF", True, "rm")

    def dashed_rect(self, box, color=LINE, dash=12, gap=8, width=2):
        x0, y0, x1, y1 = box
        for x in range(x0, x1, dash + gap):
            self.d.line((x, y0, min(x + dash, x1), y0), fill=color, width=width)
            self.d.line((x, y1, min(x + dash, x1), y1), fill=color, width=width)
        for y in range(y0, y1, dash + gap):
            self.d.line((x0, y, x0, min(y + dash, y1)), fill=color, width=width)
            self.d.line((x1, y, x1, min(y + dash, y1)), fill=color, width=width)

    def save(self, name: str):
        ASSETS.mkdir(parents=True, exist_ok=True)
        out = ASSETS / name
        self.img.save(out)
        print(f"Wrote {out}")


def save_all():
    pass


# ---------------------------------------------------------------- Figure 1: startup
def build_startup():
    c = Canvas()
    c.d.rounded_rectangle((40, 30, 1560, 870), radius=16, fill="#F1F5FA", outline=LINE, width=3)
    c.text((80, 58), "启动 / 档案与加入入口（图 1）", 22, NAVY, True)
    c.text((1520, 64), "S2 最小 Slate 界面 · 16:9 · 非最终美术", 14, GRAY, False, "ra")

    # Central card
    c.rr((320, 100, 1280, 850), 16, PANEL, LINE, 2)
    c.text((370, 126), "TRAIN ARPG", 38, NAVY, True)
    c.text((370, 176), "求职 Demo · S2 数据与会话骨架", 17, GRAY)
    c.rr((1110, 130, 1240, 168), 19, "#FFF4EC", ORANGE, 1)
    c.text((1175, 149), "v0.1.0", 15, ORANGE, True, "mm")

    # A. Profile
    c.rr((360, 212, 1240, 348), 10, SOFT, LINE, 1)
    c.text((378, 222), "A 档案（每客户端独立）", 18, ORANGE, True)
    c.text((378, 260), "当前档案：", 16, INK)
    c.rr((478, 252, 640, 288), 8, NAVY)
    c.text((559, 270), "PIE-0", 16, "#FFFFFF", True, "mm")
    c.text((656, 260), "（PIE 槽位 0 自动分配；独立进程未指定时在此选择或新建）", 14, GRAY)
    c.text((378, 302), "新建 / 选择档案：", 16, INK)
    c.rr((545, 294, 900, 332), 8, PANEL, LINE, 2)
    c.text((558, 313), "输入 1–32 位：A-Z a-z 0-9 _ -", 14, "#9AA7B8", False, "lm")
    c.rr((914, 294, 1090, 332), 8, "#E9EEF5", LINE, 1)
    c.text((1002, 313), "创建并选中", 14, NAVY, True, "mm")
    c.text((1110, 313), "非法名称：就地提示", 13, GRAY, False, "lm")

    # B. Enter personal world
    c.rr((360, 368, 1240, 446), 10, NAVY)
    c.text((800, 393), "进入个人世界", 24, "#FFFFFF", True, "mm")
    c.text((800, 427), "单人实例 · 使用当前档案 · 进入灰盒测试场 L_CombatGym", 13, "#C9D4E1", False, "mm")
    c.text((378, 458), "B 主操作：冷启动后默认停在本界面；PIE / 无头测试可用启动参数跳过。", 14, GRAY)

    # C. Join host world
    c.rr((360, 486, 1240, 618), 10, SOFT, LINE, 1)
    c.text((378, 496), "C 加入房主世界（Listen Server）", 18, ORANGE, True)
    c.text((1222, 500), "默认 127.0.0.1:7777", 14, GRAY, False, "ra")
    c.rr((378, 536, 1000, 584), 8, PANEL, LINE, 2)
    c.text((398, 560), "127.0.0.1:7777", 20, INK, False, "lm")
    c.rr((1018, 536, 1222, 584), 8, ORANGE)
    c.text((1120, 560), "加入", 20, "#FFFFFF", True, "mm")
    c.text((378, 592), "PIE 自动填本机地址；也可用控制台 open 127.0.0.1:7777；失败时在 E 区显示可读原因。", 13, GRAY)

    # D. Settings
    c.rr((360, 634, 1240, 734), 10, SOFT, LINE, 1)
    c.text((378, 644), "D 设置", 18, ORANGE, True)
    c.text((378, 682), "画质档：", 16, INK)
    for i, (label, selected) in enumerate((("低", True), ("中", False), ("高", False))):
        x = 462 + i * 74
        if selected:
            c.rr((x, 674, x + 60, 712), 8, NAVY)
            c.text((x + 30, 693), label, 15, "#FFFFFF", True, "mm")
        else:
            c.rr((x, 674, x + 60, 712), 8, PANEL, LINE, 2)
            c.text((x + 30, 693), label, 15, INK, False, "mm")
    c.text((706, 683), "默认低档（设置保存到当前档案）", 13, GRAY)
    c.text((960, 683), "鼠标灵敏度", 14, GRAY)
    c.rr((1050, 678, 1134, 708), 6, PANEL, LINE, 2)
    c.text((1092, 693), "1.0", 14, INK, True, "mm")
    c.text((1150, 683), "低档关闭光追 / Lumen / VSM / Substrate", 12, GRAY)

    # E. Exit + readable messages
    c.text((378, 744), "E 退出与可读提示", 16, ORANGE, True)
    c.rr((378, 770, 560, 816), 8, PANEL, LINE, 2)
    c.text((469, 793), "退出游戏", 15, INK, True, "mm")
    c.rr((580, 770, 1222, 816), 8, "#FFF4EC", ORANGE, 1)
    c.text((596, 793), "状态提示示例：连接失败：无法连接 127.0.0.1:7777，请确认房主已创建队伍", 14, "#B84A0C", False, "lm")

    c.text((1520, 848), "线框仅表示布局与信息层级，不代表最终美术；所有队伍会话与存档规则见正文 §4。", 13, GRAY, False, "ra")
    c.save("s2_startup_wireframe.png")


# ---------------------------------------------------------------- Figure 2: personal world HUD
def build_personal_hud():
    c = Canvas()
    c.d.rounded_rectangle((40, 40, 1560, 860), radius=16, fill=VIEW, outline=LINE, width=3)
    c.dashed_rect((120, 80, 1480, 820), "#C4CEDB")
    c.text((134, 86), "安全区 5%", 14, "#9AA7B8")
    c.text((800, 160), "背景：灰盒测试场（个人世界，单人实例）· S2 数据与会话骨架", 19, "#97A4B6", False, "ma")

    # floor grid
    horizon_y = 430
    for y in (480, 540, 610, 690, 780):
        c.d.line((70, y, 1530, y), fill="#D6DFEA", width=2)
    for x in range(120, 1500, 120):
        c.d.line((800 + (x - 800) * 0.35, horizon_y, x, 850), fill="#D6DFEA", width=1)
    c.d.line((40, horizon_y, 1560, horizon_y), fill="#C9D4E1", width=2)

    # Dummy far away (same as S1).
    c.d.ellipse((920, 520, 1000, 548), fill="#C7D1DE")
    c.d.rounded_rectangle((938, 395, 982, 526), radius=14, fill="#B7C3D2", outline=NAVY, width=2)
    c.d.ellipse((942, 352, 978, 388), fill="#B7C3D2", outline=NAVY, width=2)
    c.d.line((906, 370, 934, 408), fill=ORANGE, width=3)
    c.d.line((1014, 370, 986, 408), fill=ORANGE, width=3)
    c.text((960, 565), "训练假人", 17, NAVY, True, "ma")

    # Dungeon entrance placeholder in scene.
    c.rr((610, 300, 700, 480), 14, "#B7C3D2", NAVY, 2)
    c.rr((630, 340, 680, 480), 8, "#8FA1B8", NAVY, 2)
    c.d.ellipse((600, 470, 710, 500), outline=ORANGE, width=3)
    c.text((655, 512), "副本入口（占位）", 16, ORANGE, True, "ma")
    c.dashed_rect((556, 250, 754, 492), ORANGE, dash=10, gap=8, width=1)

    # A. Target panel.
    c.panel(520, 56, 560, 92, "A 目标 · 训练假人", "服务器权威 · 各客户端一致")
    c.bar(540, 100, 520, 24, 1.0, ENEMY, "10000 / 10000", 15)

    # Build stamp.
    c.panel(56, 56, 380, 72)
    c.text((72, 65), "构建 demo-s2 · L_CombatGym", 21, NAVY, True)
    c.text((72, 94), "FPS 60 · 帧时间 4.0 ms · 每客户端一份 HUD", 15, GRAY)

    # E. Debug toggles.
    c.panel(1160, 56, 384, 72, "E 调试开关")
    c.text((1176, 99), "F1 日志 · F2 伤害数字 · F3 无敌帧", 16, ORANGE, True)

    # F. Party panel (S2 added, personal world / ungrouped state).
    c.dashed_rect((56, 200, 396, 340), ORANGE, dash=10, gap=8, width=2)
    c.panel(56, 200, 340, 140, "F 队伍（个人世界 · 未组队）")
    c.text((72, 248), "按 F：创建队伍并开启 Listen Server", 13, INK)
    c.text((72, 276), "T：打开会话 / 队伍面板（加入 / 设置）", 13, GRAY)
    c.text((72, 304), "加入后此处显示最多 3 名队友", 12, GRAY)
    c.text((72, 324), "S2 新增", 12, ORANGE, True)

    # Interaction prompt above hero panel.
    c.dashed_rect((520, 636, 1084, 704), ORANGE, dash=10, gap=8, width=2)
    c.rr((534, 650, 1070, 696), 8, "#FFF4EC", ORANGE, 1)
    c.rr((548, 657, 594, 691), 6, NAVY)
    c.text((571, 674), "F", 18, "#FFFFFF", True, "mm")
    c.text((610, 674), "创建队伍并开启 Listen Server（端口 7777）", 16, "#B84A0C", True, "lm")
    c.text((1078, 644), "S2 新增 · 交互提示", 12, ORANGE, True, "ra")

    # D. Event log.
    c.panel(56, 536, 370, 216, "D 事件日志（F1）", "默认开")
    log_lines = [
        ("00:03.2", "普攻 命中 -100", "#4A5B70"),
        ("00:03.8", "闪避成功", "#2E8B57"),
        ("00:03.8", "闪避攻击已触发", ORANGE),
        ("00:04.2", "闪避攻击 命中 -130", "#4A5B70"),
        ("00:06.0", "训练假人重置 10000/10000", GRAY),
    ]
    for idx, (ts, msg, color) in enumerate(log_lines):
        y = 582 + idx * 28
        c.text((72, y), ts, 15, "#98A6B8")
        c.text((154, y), msg, 16, color, idx in (1, 2))

    # B. Hero status.
    c.panel(420, 724, 600, 110, "B 自身 · 测试英雄", "闪避攻击 2.8s", ORANGE)
    c.bar(440, 768, 560, 20, 1.0, HP, "1000 / 1000", 14)
    c.bar(440, 795, 560, 14, 1.0, STAMINA, "耐力 100 / 100 · 闪避消耗 25", 12)

    # C. Skills and dodge.
    c.panel(1040, 724, 504, 110, "C 技能与闪避", "仅 LMB / Q / Shift")
    slots = [
        ("LMB", "闪避攻击", "130"),
        ("Q", "技能一（6s）", "3.2"),
        ("Shift", "闪避（-25 耐力）", "25"),
    ]
    for idx, (key, name, cd) in enumerate(slots):
        x = 1068 + idx * 132
        y = 766
        c.rr((x, y, x + 120, y + 56), 8, NAVY)
        if cd and idx == 1:
            c.rr((x + 2, y + 2, x + 118, y + 54), 7, "#5A6B82")
        c.text((x + 10, y + 4), key, 14, ORANGE, True)
        c.text((x + 60, y + 28), cd or "—", 22, "#FFFFFF", True, "mm")
        c.text((x + 60, y + 49), name, 11, "#C9D4E1", False, "mm")

    c.text((1504, 846), "线框仅表示布局与信息层级，不代表最终美术；S1 的 A–E 保持，新增 F 队伍与 F 交互提示。", 13, GRAY, False, "ra")
    c.save("s2_personal_hud_wireframe.png")


# ---------------------------------------------------------------- Figure 3: session panel
def build_session_panel():
    c = Canvas()
    c.rr((40, 40, 1560, 860), 16, "#DCE3EC", LINE, 3)
    c.rr((320, 50, 1280, 822), 16, PANEL, LINE, 2)
    c.text((350, 66), "会话 / 队伍面板（房主视角 · 图 3）", 24, NAVY, True)
    c.text((1250, 76), "T 打开 · F4 关闭 · Esc 不再响应", 14, GRAY, False, "ra")
    c.text((350, 100), "个人世界：输入房主地址加入；加入后：查看队友、离开队伍、设置。", 14, GRAY)

    # A. Party members
    c.rr((350, 130, 1250, 412), 10, SOFT, LINE, 1)
    c.text((366, 140), "A 队伍（2 / 4）· Listen Server 端口 7777", 18, ORANGE, True)
    c.text((1234, 144), "房主：Host", 14, GRAY, False, "ra")
    rows = [
        ("房主", "Host（你）", "Hero01", "强攻", "1000 / 1000", None, True),
        ("成员", "Alice", "Hero02", "对抗", "1000 / 1000", "移出", True),
        ("空位", "等待加入…", "", "", "", None, False),
        ("空位", "等待加入…", "", "", "", None, False),
    ]
    for i, (role, name, hero, role_name, hp, action, filled) in enumerate(rows):
        y = 176 + i * 52
        if filled:
            c.rr((366, y, 1234, y + 42), 8, "#EEF3FA" if i == 0 else PANEL, LINE, 1)
        else:
            c.dashed_rect((366, y, 1234, y + 42), LINE, dash=10, gap=8, width=1)
        c.text((380, y + 21), role, 14, ORANGE if i == 0 else GRAY, True, "lm")
        if filled:
            c.text((450, y + 21), name, 16, NAVY, True, "lm")
            c.text((620 + (0 if i == 0 else 0), y + 21), f"英雄 {hero}  ·  定位 {role_name}  ·  生命 {hp}", 14, INK, False, "lm")
            if i == 0:
                c.text((1216, y + 21), "自己", 13, GRAY, False, "rm")
            if action:
                c.rr((1120, y + 7, 1210, y + 35), 6, "#FFF4EC", ORANGE, 1)
                c.text((1165, y + 21), action, 13, "#B84A0C", True, "mm")
        else:
            c.text((450, y + 21), "空位（等待加入）", 14, "#9AA7B8", False, "lm")
    c.text((366, 386), "规则：最多 4 人；第 5 人连接被拒绝并提示“队伍已满（4/4）”；房主仅可在副本外移出成员；队员可自行离开。", 13, GRAY)

    # B. Host operations
    c.rr((350, 426, 786, 566), 10, SOFT, LINE, 1)
    c.text((366, 436), "B 房主操作", 18, ORANGE, True)
    c.rr((366, 472, 766, 518), 8, NAVY)
    c.text((566, 495), "结束队伍并关闭 Listen Server", 16, "#FFFFFF", True, "mm")
    c.text((366, 534), "其余客户端收到“房主已离开”提示后自动返回个人世界。", 13, GRAY)

    # C. Join host world
    c.rr((800, 426, 1250, 566), 10, SOFT, LINE, 1)
    c.text((816, 436), "C 加入房主世界（未组队时可用）", 17, ORANGE, True)
    c.rr((816, 480, 1058, 526), 8, PANEL, LINE, 2)
    c.text((830, 503), "127.0.0.1:7777", 17, INK, False, "lm")
    c.rr((1070, 480, 1234, 526), 8, ORANGE)
    c.text((1152, 503), "加入", 17, "#FFFFFF", True, "mm")
    c.text((816, 540), "PIE 自动填本机地址；已作为房主时本区禁用并显示当前连接。", 12, GRAY)

    # D. Settings
    c.rr((350, 580, 1250, 696), 10, SOFT, LINE, 1)
    c.text((366, 590), "D 设置（保存到当前档案 Host）", 18, ORANGE, True)
    c.text((366, 630), "画质档：", 15, INK)
    for i, (label, selected) in enumerate((("低", True), ("中", False), ("高", False))):
        x = 448 + i * 70
        if selected:
            c.rr((x, 622, x + 58, 660), 8, NAVY)
            c.text((x + 29, 641), label, 14, "#FFFFFF", True, "mm")
        else:
            c.rr((x, 622, x + 58, 660), 8, PANEL, LINE, 2)
            c.text((x + 29, 641), label, 14, INK, False, "mm")
    c.text((680, 632), "默认低档；低档关闭光追 / Lumen / VSM / Substrate", 13, GRAY)
    c.text((366, 674), "鼠标灵敏度：1.0（可调范围 0.2–3.0） · 设置即时保存，显示“已保存到档案 Host”。", 13, GRAY)
    c.text((1234, 630), "已保存", 13, "#2E8B57", True, "ra")

    # E. Readable messages
    c.rr((350, 710, 1250, 800), 10, SOFT, LINE, 1)
    c.text((366, 720), "E 可读提示（示例）", 18, ORANGE, True)
    c.rr((366, 748, 1234, 788), 8, "#FFF4EC", ORANGE, 1)
    c.text((382, 768), "队伍已满（4/4）：第 5 名玩家连接被拒绝，原 4 人会话不受影响。", 14, "#B84A0C", False, "lm")

    c.text((1520, 846), "线框仅表示布局与信息层级，不代表最终美术；队伍面板由 C++ Slate 临时实现，后续可整体替换。", 13, GRAY, False, "ra")
    c.save("s2_session_panel_wireframe.png")


if __name__ == "__main__":
    build_startup()
    build_personal_hud()
    build_session_panel()
    print("Done.")
