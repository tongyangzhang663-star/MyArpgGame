# -*- coding: utf-8 -*-
"""Draw the S3 wireframes (16:9): party platform, ghost-visitor HUD, team panel with AI."""
from pathlib import Path

from make_s2_wireframes import (
    Canvas,
    NAVY,
    ORANGE,
    INK,
    GRAY,
    LINE,
    HP,
    STAMINA,
    ENEMY,
    PANEL,
    SOFT,
    BG,
    VIEW,
)

ASSETS = Path(__file__).resolve().parent.parent / "assets"
GHOST = "#4A90D9"
GHOST_FILL = "#C9DEF5"


def build_party_platform():
    c = Canvas()
    c.d.rounded_rectangle((40, 30, 1560, 870), radius=16, fill="#F1F5FA", outline=LINE, width=3)
    c.text((80, 54), "组队平台（图 1）", 22, NAVY, True)
    c.text((1520, 60), "S3 本地模拟 · 16:9 · 非最终美术", 14, GRAY, False, "ra")

    c.rr((180, 86, 1420, 846), 16, PANEL, LINE, 2)
    c.text((212, 108), "组队平台", 30, NAVY, True)
    c.text((212, 150), "本地模拟招募 / 匹配 · 无账号 · 无公网 · C++ Slate 临时界面", 15, GRAY)
    c.rr((1250, 112, 1390, 150), 19, "#FFF4EC", ORANGE, 1)
    c.text((1320, 131), "v0.2 已确认", 14, ORANGE, True, "mm")

    # A. recruit list (left)
    c.rr((200, 186, 980, 648), 12, SOFT, LINE, 1)
    c.text((220, 200), "A 招募列表（本地模拟数据 + 本机真实队伍）", 20, ORANGE, True)
    c.text((960, 204), "剩余空位 / 申请", 13, GRAY, False, "ra")
    rows = [
        ("木桩试炼 · HostA 的队伍", "HostA", "2/4", "目标：训练假人", "需求：强攻 / 辅助", "共鸣选择：强攻 · 百战奇技：破势", "申请加入"),
        ("三人速刷 · Alice 的队伍", "Alice", "3/4", "目标：三波副本（占位）", "需求：辅助", "AI 补位：开启", "加入"),
        ("新人教学 · 模拟队伍", "AI 队伍", "2/4", "目标：训练假人", "可带萌新", "模拟条目：加入后 AI 补满", "加入"),
        ("我的招募 · Host（你）", "Host", "1/4", "目标：训练假人", "需求：任意定位", "房主进度：Host 存档", "管理招募"),
    ]
    y = 240
    for title, host, cnt, target, need, tag, btn in rows:
        c.rr((216, y, 964, y + 88), 10, PANEL, LINE, 1)
        c.text((232, y + 8), title, 16, NAVY, True)
        c.text((232, y + 34), f"房主 {host}  ·  队伍 {cnt}", 13, INK)
        c.text((232, y + 58), f"{target}  ·  {need}", 13, GRAY)
        c.text((620, y + 8), tag, 13, ORANGE if "模拟" in tag else GRAY)
        c.rr((838, y + 26, 950, y + 64), 8, ORANGE if btn != "管理招募" else NAVY)
        c.text((894, y + 45), btn, 14, "#FFFFFF", True, "mm")
        y += 98
    c.text((216, 636), "申请：向真实本机房主发送入队申请；模拟条目加入后由 AI 队友补满。", 13, GRAY)

    # B. quick match (right top)
    c.rr((1000, 186, 1400, 420), 12, SOFT, LINE, 1)
    c.text((1020, 200), "B 快速匹配", 20, ORANGE, True)
    c.text((1020, 238), "目标副本：", 14, INK)
    c.rr((1112, 232, 1238, 266), 8, NAVY)
    c.text((1175, 249), "训练假人", 13, "#FFFFFF", True, "mm")
    c.rr((1248, 232, 1384, 266), 8, PANEL, LINE, 1)
    c.text((1316, 249), "三波副本(占位)", 12, GRAY, False, "mm")
    c.text((1020, 280), "定位：", 14, INK)
    for i, (label, active) in enumerate([("强攻", True), ("对抗", False), ("辅助", False)]):
        bx = 1080 + i * 100
        c.rr((bx, 274, bx + 88, 306), 7, NAVY if active else PANEL, None if active else LINE, 1)
        c.text((bx + 44, 290), label, 13, "#FFFFFF" if active else GRAY, active, "mm")
    c.rr((1020, 326, 1210, 366), 8, ORANGE)
    c.text((1115, 346), "开始匹配", 16, "#FFFFFF", True, "mm")
    c.rr((1222, 326, 1380, 366), 8, PANEL, LINE, 1)
    c.text((1301, 346), "取消匹配", 13, GRAY, False, "mm")
    c.text((1020, 380), "状态：匹配中…（模拟 2 秒）", 13, NAVY, True)

    # C. publish recruit (right middle)
    c.rr((1000, 436, 1400, 654), 12, SOFT, LINE, 1)
    c.text((1020, 450), "C 发布招募（房主）", 20, ORANGE, True)
    c.rr((1020, 492, 1380, 526), 8, PANEL, LINE, 2)
    c.text((1034, 509), "招募标题：木桩试炼·随便来", 14, "#9AA7B8", False, "lm")
    c.text((1020, 542), "目标：训练假人（固定占位）", 13, INK)
    c.text((1020, 566), "需求定位：任意（可多选，S3 只做展示）", 13, INK)
    c.rr((1020, 600, 1180, 638), 8, NAVY)
    c.text((1100, 619), "发布招募", 15, "#FFFFFF", True, "mm")
    c.rr((1196, 600, 1380, 638), 8, PANEL, LINE, 1)
    c.text((1288, 619), "关闭招募", 14, GRAY, False, "mm")

    # D. status / my applications (right bottom)
    c.rr((1000, 670, 1400, 800), 12, SOFT, LINE, 1)
    c.text((1020, 684), "D 申请与状态", 20, ORANGE, True)
    c.text((1020, 724), "已发送申请：木桩试炼（等待房主接受）", 14, INK)
    c.text((1020, 758), "入队成功 → 正在进入房主存档…", 14, NAVY, True)

    c.text((212, 806), "线框仅表示信息层级与按钮；本地模拟不做账号/公网匹配；真实本地队伍走同一机 PIE(17777) 或独立进程(7777)。", 13, GRAY)
    c.save("s3_party_platform_wireframe.png")


def _hud_frame(c: Canvas, mode_line: str):
    c.d.rounded_rectangle((40, 30, 1560, 870), radius=16, fill="#F1F5FA", outline=LINE, width=3)
    c.rr((64, 78, 1536, 832), 10, VIEW, LINE, 2)
    # build box
    c.panel(64, 42, 360, 62)
    c.text((82, 52), "构建 demo-s3 · L_CombatGym", 16, NAVY, True)
    c.text((82, 78), "FPS 60 · 帧时间 4.0 ms · 房主世界 / 进度=房主存档", 12, GRAY)
    # target
    c.panel(440, 42, 560, 62, "A 目标 · 训练假人", tag="服务器权威 · 各客户端一致")
    c.bar(470, 78, 500, 16, 1.0, ENEMY, "10000 / 10000", 12)
    # debug
    c.panel(1030, 42, 506, 62, "E 调试开关", tag="F1 日志 · F2 伤害数字 · F3 无敌帧", tag_color=ORANGE)
    # bottom self
    c.panel(560, 700, 620, 100, "B 自身 · 测试英雄", tag="闪避攻击 2.8s", tag_color=ORANGE)
    c.bar(586, 740, 568, 18, 1.0, HP, "1000 / 1000", 12)
    c.bar(586, 764, 568, 16, 0.8, STAMINA, "耐力 100 / 100 · 闪避消耗 25", 12)
    # skills
    c.panel(1200, 700, 336, 100, "C 技能与闪避", tag="仅 LMB / Q / Shift")
    for i, (k, v, n) in enumerate([("LMB", "130", "闪避攻击"), ("Q", "3.2", "技能一 (6s)"), ("Shift", "25", "闪避 (-25 耐力)")]):
        bx = 1214 + i * 106
        c.rr((bx, 738, bx + 98, 790), 8, NAVY)
        c.text((bx + 8, 744), k, 13, ORANGE, True)
        c.text((bx + 49, 766), v, 15, "#FFFFFF", True, "mm")
        c.text((bx + 49, 784), n, 9, "#C9D4E1", False, "mm")
    # log
    c.panel(64, 570, 360, 190, "D 事件日志（F1）", tag="默认开")
    for i, line in enumerate(["00:03.2  普攻 命中 -100", "00:03.8  闪避成功", "00:03.8  闪避攻击已触发", "00:04.2  闪避攻击 命中 -130", "00:05.0  虚影 Bob 加入队伍", "00:06.0  进度：房主存档 Host"]):
        col = "#2E7D32" if "闪避成功" in line else (ORANGE if "已触发" in line or "加入" in line else INK)
        c.text((82, 604 + i * 24), line, 12, col)
    # team
    c.panel(64, 150, 360, 150, "F 队伍（房主世界 · 2/4）", tag="S3 新增")
    c.text((82, 186), "进度来源：房主存档 Host（worldProgress）", 12, NAVY, True)
    c.text((82, 212), "成员：Host（房主）、Alice（队员）", 12, INK)
    c.text((82, 238), "虚影代理：Bob、Carol（轻量代理 · 仅背景板）", 12, GRAY)
    c.text((82, 264), "T：队伍面板 · P：组队平台", 12, GRAY)
    # center world
    c.text((780, 128), mode_line, 15, GRAY, False, "ma")
    # hero solid
    c.rr((730, 470, 790, 590), 14, "#AEBBD0", NAVY, 2)
    c.d.ellipse((738, 420, 782, 464), fill="#D9E2EF", outline=NAVY, width=2)
    c.d.ellipse((710, 590, 820, 612), fill="#D7DFEA")
    c.text((760, 610), "Host（房主/队员 · 实体）", 14, NAVY, True, "ma")
    # ghost
    c.rr((910, 486, 966, 590), 14, GHOST_FILL, GHOST, 2)
    c.d.ellipse((916, 440, 960, 484), fill=GHOST_FILL, outline=GHOST, width=2)
    c.d.ellipse((890, 590, 996, 612), fill="#D7DFEA")
    c.text((938, 610), "Alice（队员 · 实体）", 14, NAVY, True, "ma")
    # ghost visitor far right, dashed outline
    c.dashed_rect((1090, 440, 1170, 600), GHOST, 10, 8, 2)
    c.rr((1108, 486, 1160, 590), 12, PANEL, None)
    c.d.ellipse((1116, 440, 1152, 480), fill=PANEL, outline=GHOST, width=2)
    c.text((1130, 500), "？", 30, GHOST, True, "ma")
    c.text((1130, 610), "Bob（虚影代理 · 无碰撞/无伤害/无GAS）", 14, GHOST, True, "ma")
    # interaction prompt
    c.rr((470, 650, 1090, 692), 10, "#FFF4EC", ORANGE, 2)
    c.text((490, 662), "F 发起互动申请：邀请 虚影 Bob 入队（对方同意后变实体）", 15, ORANGE, True)
    c.text((1000, 662), "[申请入队]", 13, GRAY)
    c.text((64, 844), "S1 A–E 保留；新增 F 队伍 / 进度来源、虚影轻量代理与互动提示（含 F 复活 AI 读条）。线框不代表最终美术。", 12, GRAY)
    c.save("s3_ghost_hud_wireframe.png")


def build_ghost_hud():
    c = Canvas()
    _hud_frame(c, "背景：房主世界灰盒（Listen Server） · 实体队员 + 虚影轻量代理 · 进度=房主存档")


def build_team_panel():
    c = Canvas()
    c.d.rounded_rectangle((40, 30, 1560, 870), radius=16, fill="#E4EAF3", outline=LINE, width=3)
    c.d.rounded_rectangle((40, 30, 1560, 870), radius=16, fill="#E4EAF3")
    # dim overlay look
    c.rr((240, 50, 1360, 850), 16, PANEL, LINE, 2)
    c.text((272, 70), "会话 / 队伍面板（房主视角 · 含 AI 队友 · 图 3）", 24, NAVY, True)
    c.text((272, 108), "房主世界 = 房主存档；AI 补位至 4 人；T 打开 / F4 关闭；纯 Slate 临时界面", 13, GRAY)
    c.text((1328, 76), "F4 关闭", 13, GRAY, False, "ra")

    # A team
    c.rr((272, 140, 1328, 446), 12, SOFT, LINE, 1)
    c.text((292, 154), "A 队伍 4/4 · Listen Server 端口 7777 · 进度来源：房主存档 Host（worldProgress）", 17, ORANGE, True)
    members = [
        ("房主", "Host（你）", "Hero01 强攻", "生命 1000 / 1000", "自己", NAVY, "自己"),
        ("成员", "Alice", "Hero02 对抗", "生命 1000 / 1000", "移出", NAVY, "移出"),
        ("AI", "AI · 阿木", "跟随 · 普攻就绪 · Q 冷却 3.2s", "状态：跟随/战斗中", "移除 AI", "#2F6FA8", "移除 AI"),
        ("AI", "AI · 小满", "跟随 · 正在复活主人（1.5s）", "状态：复活读条", "移除 AI", "#2F6FA8", "移除 AI"),
    ]
    y = 190
    for role, name, d1, d2, action, tag_col, act in members:
        c.rr((292, y, 1308, y + 56), 8, PANEL, LINE, 1)
        c.rr((304, y + 12, 356, y + 44), 8, tag_col)
        c.text((330, y + 28), role, 13, "#FFFFFF", True, "mm")
        c.text((372, y + 10), name, 17, NAVY, True)
        c.text((540, y + 10), d1, 14, INK)
        c.text((540, y + 30), d2, 12, GRAY)
        if action == "自己":
            c.text((1250, y + 28), "自己", 13, GRAY, False, "mm")
        else:
            c.rr((1166, y + 12, 1296, y + 44), 8, PANEL, ORANGE if act != "移出" else LINE, 2)
            c.text((1231, y + 28), action, 13, ORANGE if act != "移出" else NAVY, True, "mm")
        y += 62
    c.text((292, 434), "规则：队伍最多 4 人（含 AI 队友）；真人加入时系统自动移除 1 名 AI 并提示；AI 不参与奖励与档案。", 12, GRAY)

    # B operations
    c.rr((272, 462, 890, 566), 12, SOFT, LINE, 1)
    c.text((292, 474), "B 队伍操作", 17, ORANGE, True)
    c.rr((292, 506, 470, 546), 9, "#E9EEF5", LINE, 1)
    c.text((381, 526), "补充 AI 队友", 14, NAVY, True, "mm")
    c.rr((482, 506, 660, 546), 9, "#E9EEF5", LINE, 1)
    c.text((571, 526), "组队平台（P）", 14, NAVY, True, "mm")
    c.rr((672, 506, 872, 546), 9, NAVY)
    c.text((772, 526), "结束队伍并关闭 Listen Server", 12, "#FFFFFF", True, "mm")

    # C ghosts
    c.rr((908, 462, 1328, 566), 12, "#F2F8FF", "#9DC3E8", 1)
    c.text((928, 474), "C 虚影代理 / 入队申请", 17, ORANGE, True)
    c.text((928, 506), "Bob（虚影）：申请入队，剩余 10s", 13, INK)
    c.rr((1138, 496, 1210, 526), 7, "#E8F3E9", "#7CB88A", 1)
    c.text((1174, 511), "接受", 12, "#2E7D32", True, "mm")
    c.rr((1220, 496, 1292, 526), 7, "#FCEDEA", "#E0A39A", 1)
    c.text((1256, 511), "拒绝", 12, ENEMY, True, "mm")
    c.text((928, 540), "Carol（虚影）：参观中  [邀请入队]    虚影不可被攻击/交互世界", 12, GRAY)

    # D settings
    c.rr((272, 582, 1328, 690), 12, SOFT, LINE, 1)
    c.text((292, 594), "D 设置（保存到当前档案）", 17, ORANGE, True)
    c.text((292, 632), "画质档：", 14, INK)
    for i, (lab, active) in enumerate([("低", True), ("中", False), ("高", False)]):
        bx = 372 + i * 96
        c.rr((bx, 620, bx + 80, 654), 7, NAVY if active else PANEL, None if active else LINE, 1)
        c.text((bx + 40, 637), lab, 13, "#FFFFFF" if active else GRAY, active, "mm")
    c.text((684, 632), "鼠标灵敏度：1.0（0.2–3.0）  状态：已保存到档案 Host", 13, GRAY)

    # E feedback
    c.rr((272, 706, 1328, 790), 12, "#FFF7F1", "#F4C3A5", 1)
    c.text((292, 718), "E 可读提示", 17, ORANGE, True)
    c.text((292, 752), "示例：Bob 已加入队伍，进入房主存档与共享进度；第 5 位玩家申请被拒绝（队伍已满 4/4）。", 13, INK)
    c.text((272, 812), "线框仅表示信息层级与文案口径；队伍/面板/平台与 AI 规则见规格第三章。", 12, GRAY)
    c.save("s3_team_ai_panel_wireframe.png")


if __name__ == "__main__":
    build_party_platform()
    build_ghost_hud()
    build_team_panel()
