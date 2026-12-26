# -*- coding: utf-8 -*-
"""Draw the S4 wireframes (16:9): world entry + mobs, party ready panel, dungeon Boss HUD, chest & exit."""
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
BOSS = "#B23A48"
TOUGH = "#8A6F3C"
BOSS_FILL = "#F6E7EA"


def base_shell(title, tag):
    c = Canvas()
    c.d.rectangle((40, 26, 1560, 874), fill="#EEF3F9", outline=LINE, width=3)
    c.rr((60, 40, 420, 96), 8, PANEL, LINE, 1)
    c.text((74, 48), title, 18, NAVY, True)
    c.text((74, 74), tag, 13, GRAY)
    return c


def world_mobs(c):
    # obstacles
    for box in [(520, 560, 640, 630), (980, 500, 1100, 570), (1180, 660, 1300, 730)]:
        c.rr(box, 4, "#D5DCE6", "#AAB6C6", 2)
        c.text(((box[0] + box[2]) / 2, (box[1] + box[3]) / 2), "障碍", 12, GRAY, False, "mm")
    # mobs: melee, ranged, charge
    mobs = [
        (560, 250, "近战小怪", "近战 · 追击", "#E8A05C"),
        (860, 210, "远程小怪", "远程 · 投射物", "#7FA8D9"),
        (1150, 270, "突进小怪", "突进 · 蓄力直线", "#C98BB9"),
    ]
    for x, y, name, desc, col in mobs:
        c.rr((x, y, x + 62, y + 110), 26, col, "#44546A", 2)
        c.text((x + 31, y + 128), name, 14, NAVY, True, "ma")
        c.text((x + 31, y + 148), desc, 12, GRAY, False, "ma")
    # entrance + respawn + dummy + player
    c.rr((620, 430, 720, 590), 10, "#C9D6E8", "#5C7CA6", 2)
    c.text((670, 600), "副本入口（裂地遗迹）", 15, NAVY, True, "ma")
    c.text((670, 624), "要求荣耀装等：10", 13, ORANGE, True, "ma")
    c.text((670, 646), "靠近后：F 创建队伍 · G 单人副本", 12, GRAY, False, "ma")
    c.d.ellipse((630, 560, 720, 592), fill="#E6D8C8", outline="#B89B78")
    c.rr((300, 470, 350, 552), 16, "#9FB4CE", "#44546A", 2)
    c.text((325, 568), "玩家", 13, NAVY, True, "ma")
    c.text((325, 588), "出生点", 11, GRAY, False, "ma")
    c.rr((880, 470, 930, 552), 16, "#8FA6C2", "#44546A", 2)
    c.text((905, 568), "复活点", 13, NAVY, True, "ma")
    c.text((905, 588), "（入口附近）", 11, GRAY, False, "ma")
    c.rr((1450, 470, 1500, 552), 16, "#A9A2B8", "#44546A", 2)
    c.text((1475, 568), "训练假人", 13, GRAY, True, "ma")
    c.text((1475, 588), "S1/S3 不变", 11, GRAY, False, "ma")
    # HUD A/E/D/B/C/F
    c.rr((470, 40, 1080, 104), 8, PANEL, LINE, 1)
    c.text((486, 50), "A 目标 · 训练假人", 17, NAVY, True)
    c.text((1066, 52), "服务器权威 · 各客户端一致", 12, GRAY, False, "ra")
    c.bar(486, 80, 560, 16, 1.0, ENEMY, "10000 / 10000", 11)
    c.rr((1120, 40, 1500, 104), 8, PANEL, LINE, 1)
    c.text((1136, 50), "E 调试开关", 17, NAVY, True)
    c.text((1136, 80), "F1 日志 · F2 伤害数字 · F3 无敌帧", 13, ORANGE, True)
    c.rr((70, 120, 420, 300), 8, PANEL, LINE, 1)
    c.text((86, 130), "F 队伍（个人世界 · 未组队）", 17, NAVY, True)
    c.text((86, 162), "进度：Lv.1 · 击败 0 · 伤害 0（自身档案）", 12, INK)
    c.text((86, 190), "按 F：创建队伍并开启 Listen Server", 13, INK)
    c.text((86, 214), "按 G：开始单人副本", 13, INK)
    c.text((86, 238), "按 T：队伍面板 · P：组队平台 · F4 关闭", 12, GRAY)
    c.rr((70, 610, 400, 790), 8, PANEL, LINE, 1)
    c.text((86, 620), "D 事件日志（F1）", 17, NAVY, True)
    lines = ["00:01.0 进入个人世界", "00:02.2 到达副本入口", "00:02.4 提示：要求荣耀装等 10",
             "00:03.0 近战小怪 Lv.1 已生成", "00:03.1 按 G 开始单人副本"]
    y = 654
    for ln in lines:
        c.text((86, y), ln, 12, INK)
        y += 24
    c.rr((520, 760, 1130, 850), 8, PANEL, LINE, 1)
    c.text((536, 770), "B 自身 · 测试英雄", 17, NAVY, True)
    c.bar(536, 800, 570, 16, 1.0, HP, "1000 / 1000", 11)
    c.bar(536, 824, 570, 14, 1.0, STAMINA, "耐力 100 / 100", 10)
    c.rr((1150, 760, 1520, 850), 8, PANEL, LINE, 1)
    c.text((1166, 770), "C 技能与闪避", 17, NAVY, True)
    for i, (k, v) in enumerate([("LMB", "100"), ("Q", "250"), ("Shift", "25")]):
        bx = 1176 + i * 112
        c.rr((bx, 800, bx + 96, 838), 6, NAVY)
        c.text((bx + 48, 819), f"{k} {v}", 12, "#FFFFFF", True, "mm")
    c.text((660, 880 - 26), "图 1 大世界入口、复活点与 3 类小怪 · 复用 L_CombatGym · 16:9 非最终美术", 12, GRAY, False, "ma")
    c.save("s4_world_entry_wireframe.png")


def party_ready(c):
    c.rr((220, 60, 1380, 850), 14, PANEL, LINE, 2)
    c.text((250, 80), "队伍面板（房主视角 · 定位与准备 · 图 2）", 24, NAVY, True)
    c.text((250, 116), "T 打开 / F4 关闭 · 全员准备、房主位于入口且定位合法才可开始副本 · 纯 Slate 临时界面", 13, GRAY)
    c.rr((250, 150, 1350, 500), 10, SOFT, LINE, 1)
    c.text((270, 162), "A 队伍 · Listen Server 端口 7777 · 裂地遗迹（要求荣耀装等 10）", 17, ORANGE, True)
    rows = [
        ("房主", "Host（你）", "Hero01", "强攻", "已准备", "开始副本（房主）", True),
        ("成员", "Alice", "Hero02", "对抗", "已准备", "已准备", False),
        ("AI", "AI · 阿木", "Hero01", "AI 队友（不计定位/上限）", "自动", "移除 AI", False),
        ("AI", "AI · 小满", "Hero02", "AI 队友（不计定位/上限）", "自动", "移除 AI", False),
    ]
    y = 198
    for role, name, hero, pos, ready, act, host in rows:
        c.rr((270, y, 1330, y + 54), 8, PANEL, LINE, 1)
        c.rr((282, y + 12, 334, y + 42), 7, NAVY if role != "AI" else "#2F6FA8")
        c.text((308, y + 27), role, 12, "#FFFFFF", True, "mm")
        c.text((348, y + 8), name, 15, NAVY, True)
        c.text((520, y + 8), hero, 13, INK)
        c.text((620, y + 8), pos, 13, INK)
        c.text((900, y + 8), "状态：" + ready, 13, "#2E7D32" if ready == "已准备" else GRAY)
        if act == "开始副本（房主）":
            c.rr((1120, y + 10, 1318, y + 44), 7, ORANGE if host else LINE)
            c.text((1219, y + 27), act, 13, "#FFFFFF" if host else GRAY, True, "mm")
        elif act == "移除 AI":
            c.rr((1166, y + 10, 1318, y + 44), 7, PANEL, ORANGE, 2)
            c.text((1242, y + 27), act, 13, ORANGE, True, "mm")
        else:
            c.text((1242, y + 27), act, 13, "#2E7D32", True, "mm")
        y += 60
    c.text((270, 452), "定位计数：强攻 1（不限） - 对抗 1/1 - 辅助 0/1（上限来自 Roles.csv；确认准备/开始/进本/副本内切换四处校验）", 12, GRAY)
    c.text((270, 474), "成员操作：点定位按钮切换（此示例：Host 强攻 / Alice 对抗）；「准备 / 取消准备」由各自操作；冲突时拒绝并提示", 12, GRAY)
    # B operations
    c.rr((250, 516, 860, 646), 10, SOFT, LINE, 1)
    c.text((270, 528), "B 队伍操作", 17, ORANGE, True)
    c.rr((270, 564, 470, 604), 8, "#E9EEF5", LINE, 1)
    c.text((370, 584), "准备 / 取消准备", 13, NAVY, True, "mm")
    c.rr((484, 564, 686, 604), 8, ORANGE)
    c.text((585, 584), "开始副本（房主）", 13, "#FFFFFF", True, "mm")
    c.rr((700, 564, 840, 604), 8, "#E9EEF5", LINE, 1)
    c.text((770, 584), "组队平台 P", 12, NAVY, True, "mm")
    c.text((270, 616), "开始条件：全员已准备 + 房主位于入口 ≤3m + 对抗≤1/辅助≤1；不满足时显示原因且按钮禁用", 11, GRAY)
    # C applicants
    c.rr((880, 516, 1350, 646), 10, "#F2F8FF", "#9DC3E8", 1)
    c.text((900, 528), "C 虚影代理 / 入队申请（沿用 S3）", 17, ORANGE, True)
    c.text((900, 562), "Bob（虚影）：申请入队，剩余 10s", 12, INK)
    c.rr((1140, 552, 1208, 582), 7, "#E8F3E9", "#7CB88A", 1)
    c.text((1174, 567), "接受", 12, "#2E7D32", True, "mm")
    c.rr((1220, 552, 1288, 582), 7, "#FCEDEA", "#E0A39A", 1)
    c.text((1254, 567), "拒绝", 12, ENEMY, True, "mm")
    c.text((900, 600), "副本开始后不接受新玩家；虚影不计定位/队伍人数上限", 11, GRAY)
    # E banner
    c.rr((250, 664, 1350, 750), 10, "#FFF7F1", "#F4C3A5", 1)
    c.text((270, 676), "E 可读提示（示例）", 17, ORANGE, True)
    c.text((270, 710), "已全员准备，房主位于入口，定位合法：可以开始副本。 / 例如冲突：无法准备：副本最多 1 个对抗、1 个辅助（对抗 2/1，辅助 1/1）", 12, INK)
    c.text((250, 790), "说明：AI 队友不计入定位上限与真人复活次数；副本内倒地/救援规则见规格 3.7；开始副本后加载 L_CombatDungeon；进入副本后房主/单人 B 区显示「退出副本（放弃）」，确认后视为放弃且不获得任何奖励。", 11, GRAY)
    c.text((800, 882 - 12), "图 2 S4 队伍/定位与准备面板 · 16:9 非最终美术", 12, GRAY, False, "ma")
    c.save("s4_party_ready_wireframe.png")


def boss_hud(c):
    # Top boss bar + dungeon info
    c.rr((360, 40, 1200, 200), 10, PANEL, ENEMY, 2)
    c.text((380, 50), "目标 · 第 3/3 波 · Boss 2  蚀影巫师", 20, NAVY, True)
    c.text((1180, 54), "服务器权威 · 各客户端一致", 12, GRAY, False, "ra")
    c.bar(380, 86, 760, 20, 0.72, BOSS, "BOSS 3960 / 5500", 12)
    c.bar(380, 114, 760, 14, 0.55, TOUGH, "韧性 385 / 700", 11)
    c.text((380, 136), "虚弱：未触发", 13, INK)
    c.text((620, 136), "副本剩余 12:48", 13, INK, True)
    c.text((820, 136), "队伍复活 3/5", 13, "#2E7D32", True)
    c.text((1030, 136), "Boss 修正 ×1.10 / ×0.90", 12, GRAY)
    # Boss body
    c.rr((700, 360, 860, 620), 60, "#7E4D6B", "#4E2E44", 3)
    c.text((780, 640), "Boss 2 · 蚀影巫师", 15, BOSS, True, "ma")
    c.rr((660, 640, 900, 672), 6, PANEL, LINE, 1)
    c.text((780, 656), "预警：暗影吐息（前摇 1.2s）", 13, BOSS, True, "mm")
    # players
    c.rr((330, 520, 380, 620), 20, "#9FB4CE", "#44546A", 2)
    c.text((355, 636), "Host（房主）", 12, NAVY, True, "ma")
    c.rr((470, 540, 520, 620), 18, "#A9C4E8", "#44546A", 2)
    c.text((495, 636), "Alice（对抗）", 12, NAVY, True, "ma")
    c.rr((960, 540, 1010, 620), 18, "#8FA6C2", "#44546A", 2)
    c.text((985, 636), "AI · 阿木", 12, GRAY, True, "ma")
    # downed prompt center bottom
    c.rr((480, 700, 1100, 780), 10, "#FFF4F2", "#E0A39A", 2)
    c.text((506, 712), "你已倒地（可自救倒计时 6.3s）", 17, ENEMY, True)
    c.text((506, 744), "等待队友按住 F 救援（1.5s，消耗 1 次复活）  ·  存活队友可继续战斗", 13, INK)
    c.box_progress = None
    c.rr((880, 708, 1070, 728), 6, "#E3E8EF", LINE, 1)
    c.rr((880, 708, 980, 728), 6, "#7CB88A")
    c.text((975, 718), "救援进度 1.9 / 2.5s", 10, GRAY, False, "ma")
    # HUD shell
    c.rr((70, 220, 420, 430), 8, PANEL, LINE, 1)
    c.text((86, 130), "F 队伍（房主世界 · 3/4）", 17, NAVY, True)
    c.text((86, 160), "进度来源：房主存档 Host（Lv.2 · 击败 7 · 伤害 1840）", 11, INK)
    team = [("Host（房主）", "1000/1000 · 存活"), ("Alice（队员）", "1000/1000 · 存活"), ("AI · 阿木", "620/620 · 存活")]
    yy = 188
    for n, st in team:
        c.rr((86, yy, 404, yy + 36), 6, SOFT, LINE, 1)
        c.text((96, yy + 10), n, 12, NAVY, True)
        c.text((394, yy + 10), st, 11, GRAY, False, "ra")
        yy += 42
    c.text((86, 316), "T 面板 · F4 关闭 · 队伍复活 3/5", 11, GRAY)
    c.rr((70, 620, 380, 790), 8, PANEL, LINE, 1)
    c.text((86, 630), "D 事件日志（F1）", 17, NAVY, True)
    for i, ln in enumerate(["00:12.4 Boss 1 已击败 · 检查点 2", "00:15.0 第 3/3 波 Boss 2 出现",
                           "00:18.2 暗影弹 命中 -72", "00:21.6 破韧 -120 → 韧性 385/700",
                           "00:24.0 Boss 蓄力：暗影吐息", "00:26.0 Host 倒地（可自救 15s）"]):
        c.text((86, 662 + i * 20), ln, 11, INK)
    c.rr((520, 800, 1130, 866), 8, PANEL, LINE, 1)
    c.text((536, 808), "B 自身（倒地） · 耐力/技能冷却不重置", 15, NAVY, True)
    c.bar(536, 836, 570, 12, 0.0, HP, "0 / 1000", 10)
    c.rr((1150, 800, 1520, 866), 8, PANEL, LINE, 1)
    c.text((1166, 808), "C 技能与闪避（倒地置灰）", 15, NAVY, True)
    c.text((1350, 838), "LMB · Q · Shift 不可用", 12, GRAY, False, "ma")
    c.text((800, 892 - 18), "图 3 S4 副本 Boss 战 HUD（Boss 生命/韧性/虚弱/计时/波次/复活次数/倒地救援/预警）· 16:9 非最终美术", 12, GRAY, False, "ma")
    c.save("s4_boss_hud_wireframe.png")


def chest_exit(c):
    c.rr((70, 40, 620, 200), 10, PANEL, LINE, 1)
    c.text((86, 50), "目标 · 通关完成", 20, NAVY, True)
    c.text((86, 84), "Boss 2 已击败 · 副本计时已停止（12:48）", 13, INK)
    c.text((86, 108), "第 3/3 波清空 · 通关后不再触发团灭", 12, GRAY)
    c.text((86, 140), "队伍复活 3/5（不再刷新）", 13, INK)
    c.rr((70, 620, 380, 790), 8, PANEL, LINE, 1)
    c.text((86, 630), "D 事件日志（F1）", 17, NAVY, True)
    for i, ln in enumerate(["00:27.2 Boss 2 已击败 · 通关", "00:27.2 生成共享宝箱与副本出口",
                           "00:28.5 Host 开箱：ChestEquip:24", "00:28.5 消耗副本钥匙 1（剩 4/5）",
                           "00:30.0 Alice 开箱：ChestEquip:26", "00:31.0 房主请求退出确认"]):
        c.text((86, 662 + i * 20), ln, 11, INK)
    # chest and exit in scene
    c.rr((520, 400, 720, 560), 18, "#D9B77A", "#8C6A34", 3)
    c.rr((540, 380, 700, 430), 12, "#E7C989", "#8C6A34", 2)
    c.text((420, 470), "通关宝箱（共享）", 16, NAVY, True, "ma")
    c.text((420, 494), "F 开启（每人一次 · 自己 1 把钥匙）", 12, GRAY, False, "ma")
    c.rr((900, 380, 1080, 600), 12, "#C9D6E8", "#5C7CA6", 2)
    c.text((990, 480), "副本出口", 16, NAVY, True, "ma")
    c.text((990, 506), "房主：F 手动退出", 12, GRAY, False, "ma")
    # chest result popup
    c.rr((520, 200, 1120, 350), 10, PANEL, ORANGE, 2)
    c.text((540, 212), "开箱结果（玩家独立 · 按自身历史最高 +2/+4）", 16, NAVY, True)
    c.text((540, 246), "Host：获得 宝箱装备（荣耀装等 24：历史最高 20 + 4）", 13, INK)
    c.text((540, 272), "        获得 训练碎片 ×2（材料入 Materials）", 13, INK)
    c.text((540, 298), "Alice：获得 宝箱装备（荣耀装等 24）；背包已满 → 已发送到邮件", 13, INK)
    c.text((540, 324), "无钥匙提示：没有副本钥匙，无法开启宝箱（不影响队友开箱）", 12, GRAY)
    # exit confirm modal
    c.rr((560, 650, 1240, 840), 16, "#FFFFFF", ORANGE, 3)
    c.text((590, 670), "退出副本（房主确认弹窗）", 20, NAVY, True)
    c.text((590, 712), "全队将返回房主大世界副本入口；通关后退出未开启的宝箱不补发；中途放弃退出不获得任何奖励。", 13, INK)
    c.text((590, 740), "队伍与 AI 队友保留，副本内动态状态清空。", 12, GRAY)
    c.rr((980, 780, 1100, 820), 8, ORANGE)
    c.text((1040, 800), "确认退出", 14, "#FFFFFF", True, "mm")
    c.rr((1120, 780, 1220, 820), 8, "#E9EEF5", LINE, 1)
    c.text((1170, 800), "取消", 14, NAVY, True, "mm")
    c.text((800, 884 - 4), "图 4 S4 通关宝箱、开箱与手动退出确认 · 16:9 非最终美术", 12, GRAY, False, "ma")
    c.save("s4_chest_exit_wireframe.png")


if __name__ == "__main__":
    world_mobs(base_shell("S4 大世界副本入口（图 1）", "复用 L_CombatGym · 生成 3 类小怪"))
    party_ready(Canvas())
    boss_hud(Canvas())
    chest_exit(Canvas())
