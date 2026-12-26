# -*- coding: utf-8 -*-
"""Draw the S5 wireframes (16:9): character panel (attr / skill / equip / rune) and mail & modals."""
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
    font,
)

GOOD = "#2E7D32"
RED = "#B23A48"
LOCK = "#9AA7B8"
BG_WIN = "#EEF3F9"


def wrap_text(c, xy, value, size, color=INK, bold=False, max_width=400, line_gap=None, anchor="la"):
    f = font(size, bold)
    gap = line_gap if line_gap is not None else int(size * 1.55)
    lines = []
    cur = ""
    for ch in value:
        if ch == "\n":
            lines.append(cur)
            cur = ""
            continue
        if cur and c.d.textlength(cur + ch, font=f) > max_width:
            lines.append(cur)
            cur = ch
        else:
            cur += ch
    if cur:
        lines.append(cur)
    x, y = xy
    for i, ln in enumerate(lines):
        c.text((x, y + i * gap), ln, size, color, bold, anchor)
    return y + len(lines) * gap


def button(c, box, label, fill=NAVY, color="#FFFFFF", outline=None, size=13, bold=True):
    c.rr(box, 7, fill, outline if outline else fill, 2 if outline else 1)
    cx = (box[0] + box[2]) / 2
    cy = (box[1] + box[3]) / 2
    c.text((cx, cy), label, size, color, bold, "mm")


def shell(title, subtitle, active_tab, hint, resources=("Hero01 · 定位：强攻 · 当前荣耀装等 10（历史最高 10）",
                                                         "金币 520 · 精华 86 · 副本钥匙 5 · 背包 6/1000"),
          mail_label="邮件（2）"):
    c = Canvas()
    c.d.rounded_rectangle((100, 20, 1500, 858), radius=14, fill=BG_WIN, outline=LINE, width=3)
    c.text((130, 38), title, 22, NAVY, True)
    c.text((130, 70), subtitle, 12.5, GRAY)
    # resource strip
    c.rr((720, 34, 1472, 100), 8, PANEL, LINE, 1)
    c.text((736, 42), resources[0], 13.5, NAVY, True)
    c.text((736, 70), resources[1], 12.5, INK)
    button(c, (1322, 48, 1458, 88), mail_label, fill="#FFF4EC", color=ORANGE, outline=ORANGE, size=12.5)
    # tabs
    tabs = ["A 属性", "B 技能", "C 装备", "D 铭文"]
    x = 130
    for i, t in enumerate(tabs):
        box = (x, 112, x + 176, 156)
        if i == active_tab:
            button(c, box, t, fill=ORANGE, color="#FFFFFF", size=15)
        else:
            button(c, box, t, fill=PANEL, color=NAVY, outline=LINE, size=15)
        x += 190
    c.text((1470, 124), "Esc 打开 · F4 关闭 · 与 T 队伍面板 / P 组队平台互斥", 11.5, GRAY, False, "ra")
    # hint area
    c.rr((130, 778, 1470, 836), 10, "#FFF7F1", "#F4C3A5", 1)
    c.text((148, 788), "E 可读提示（示例）", 14, ORANGE, True)
    wrap_text(c, (148, 812), hint, 12, INK, False, max_width=1290, line_gap=17)
    return c


def save(c, filename, caption):
    c.text((800, 872), caption, 12, GRAY, False, "ma")
    c.save(filename)


# ---------------------------------------------------------------- Figure 1: attribute tab
ATTR_ROWS = [
    ("生命值", "1000", "+290", "—", "1290", False),
    ("攻击力", "100", "+55", "—", "155", False),
    ("防御力", "0", "+14", "—", "14", False),
    ("暴击率", "0.0%", "+9.0%", "—", "9.0%", True),
    ("暴击伤害", "0.0%", "+25.0%", "—", "25.0%", True),
    ("物理增伤", "0.0%", "+0.0%", "—", "0.0%", True),
    ("火增伤", "0.0%", "+16.0%", "—", "16.0%", True),
    ("冰增伤", "0.0%", "+0.0%", "—", "0.0%", True),
    ("雷增伤", "0.0%", "+0.0%", "—", "0.0%", True),
    ("追击率", "0.0%", "+4.0%", "—", "4.0%", True),
    ("英勇", "0.0%", "+7.0%", "—", "7.0%", True),
    ("普攻增伤", "0.0%", "+0.0%", "—", "0.0%", True),
    ("技能增伤", "0.0%", "+5.0%", "—", "5.0%", True),
    ("终极增伤", "0.0%", "+0.0%", "—", "0.0%", True),
    ("通用增伤", "0.0%", "+0.0%", "—", "0.0%", True),
    ("破势效率", "0.0%", "+0.0%", "—", "0.0%", True),
    ("破势强度", "0.0%", "+0.0%", "+15.0%", "15.0%", True),
    ("冷却缩减", "0.0%", "+0.0%", "—", "0.0%", True),
    ("治疗强度", "0.0%", "+0.0%", "—", "0.0%", True),
]


def attr_tab():
    c = shell(
        "角色（Esc 打开 · 属性页 · 图 1）",
        "四页签：A 属性 / B 技能 / C 装备 / D 铭文 · 纯 C++ Slate 临时界面 · 16:9 非最终美术",
        0,
        "属性页只读：显示属性汇总、荣耀装等与套装摘要；切换页签查看详情并操作技能、装备与铭文。",
    )
    # left summary
    c.rr((130, 170, 540, 766), 10, PANEL, LINE, 1)
    c.text((148, 182), "角色摘要", 17, ORANGE, True)
    c.text((148, 216), "英雄：Hero01  ·  定位：强攻", 14, NAVY, True)
    c.text((148, 242), "武器：试炼短剑 Lv.1（升级在技能页）", 12.5, INK)

    c.rr((148, 272, 522, 376), 8, SOFT, LINE, 1)
    c.text((162, 282), "荣耀装等", 13, ORANGE, True)
    c.text((162, 304), "当前荣耀装等 10", 16, NAVY, True)
    c.text((350, 304), "历史最高 10", 16, NAVY, True)
    wrap_text(c, (162, 332), "当前 = 5 个装备槽荣耀装等之和 ÷ 5 向上取整（空槽按 0）；当前值用于副本要求与 Boss 修正。", 10.5, GRAY, False, max_width=350, line_gap=15)
    wrap_text(c, (162, 358), "历史最高只增不减，重点只用于通关宝箱 +2/+4。", 10.5, GRAY, False, max_width=350, line_gap=15)

    c.rr((148, 390, 522, 476), 8, SOFT, LINE, 1)
    c.text((162, 400), "定位增益（战斗结算叠加，面板单列）", 12.5, ORANGE, True)
    c.text((162, 422), "强攻：自身破势强度 +15%   （当前生效）", 12, INK)
    c.text((162, 444), "对抗：全队破势效率 +20%；副本吸引 Boss 仇恨", 11.5, GRAY)
    c.text((162, 462), "辅助：自身治疗强度 +20%", 11.5, GRAY)

    c.rr((148, 490, 522, 626), 8, SOFT, LINE, 1)
    c.text((162, 500), "套装效果摘要（5 槽 + 宝石词条）", 12.5, ORANGE, True)
    c.text((162, 522), "炽焰：词条 5（装备 5 + 宝石 0）", 13, NAVY, True)
    c.text((162, 544), "2 件 已解锁：攻击力 +12", 12, GOOD, True)
    c.text((162, 566), "4 件 已解锁：火增伤 +10%、暴击伤害 +15%", 12, GOOD, True)
    c.text((162, 592), "霜誓：词条 0 → 2 件 / 4 件均未解锁", 12, GRAY)

    wrap_text(c, (148, 644), "属性由档案（装备 / 宝石 / 铭文 / 流脉 / 天赋 / 套装）即时汇总并同步权威快照；界面只读，不在 UI 内自行计算伤害。", 10.5, GRAY, False, max_width=370, line_gap=15)
    wrap_text(c, (148, 700), "示例状态：5 件炽焰（荣耀装等 10）+ 流脉 Lv2（二选一选 A 锐意）+ 强攻定位。", 10.5, GRAY, False, max_width=370, line_gap=15)

    # right attributes table
    c.rr((560, 170, 1470, 766), 10, PANEL, LINE, 1)
    c.text((578, 182), "属性明细（基础 + 装备与养成 + 定位 = 最终）", 17, ORANGE, True)
    headers = [("属性", 596, "la"), ("基础", 858, "ra"), ("装备与养成", 1030, "ra"), ("定位", 1182, "ra"), ("最终", 1444, "ra")]
    for label, x, anchor in headers:
        c.text((x, 218), label, 12.5, GRAY, True, anchor)
    c.d.line((592, 240, 1446, 240), fill=LINE, width=1)
    y = 248
    for name, base, bonus, role, final, is_pct in ATTR_ROWS:
        c.text((596, y), name, 12.5, NAVY, True)
        c.text((858, y), base, 12.5, INK, False, "ra")
        bcol = GOOD if bonus not in ("+0", "+0.0%") else GRAY
        c.text((1030, y), bonus, 12.5, bcol, bonus not in ("+0", "+0.0%"), "ra")
        c.text((1182, y), role, 12.5, ORANGE if role != "—" else GRAY, role != "—", "ra")
        c.text((1444, y), final, 13, NAVY, True, "ra")
        if name in ("生命值", "防御力", "暴击伤害", "雷增伤", "英勇", "通用增伤", "冷却缩减"):
            c.d.line((592, y + 19, 1446, y + 19), fill="#EDF1F6", width=1)
        y += 25
    wrap_text(c, (596, 728), "百分比属性以 0.05 = 5% 显示；英雄基础生命 1000、初始武器 Lv1 基准攻击 100。终极增伤/治疗强度 S5 仅接口与面板显示，无终极技能与治疗技能。", 10.5, GRAY, False, max_width=850, line_gap=15)
    save(c, "s5_character_attr_wireframe.png", "图 1 S5 角色界面 · 属性页（荣耀装等 / 19 项属性明细 / 套装摘要 / 定位增益）· 16:9 非最终美术")


# ---------------------------------------------------------------- Figure 2: skill tab
def skill_tab():
    c = shell(
        "角色（Esc 打开 · 技能页 · 图 2）",
        "武器升级 / 技能升级 / 流脉与天赋（固定 + 二选一）· 升级只增加数值，不改变机制 · 16:9 非最终美术",
        1,
        "示例：升级失败 → 提示“材料不足：训练碎片 1/3”，不扣除任何资源；副本内所有升级按钮禁用并提示“副本内不可升级技能/流脉”。",
    )
    # left card
    c.rr((130, 170, 800, 766), 10, PANEL, LINE, 1)
    c.text((148, 182), "A 武器与技能", 17, ORANGE, True)
    c.rr((148, 214, 782, 300), 8, SOFT, LINE, 1)
    c.text((162, 224), "试炼短剑 · Hero01 初始武器  Lv.1 / 2", 15, NAVY, True)
    c.text((162, 250), "攻击力贡献 +0（Lv2 后 +10）· 升级消耗：金币 100、精华 10", 12, INK)
    button(c, (644, 244, 768, 286), "升级武器", fill=ORANGE, size=13)
    c.text((162, 274), "武器独立于 5 个装备槽，只加面板攻击力", 10.5, GRAY)

    skills = [
        ("普攻（BasicAttack）  Lv.1 / 2", "物理 · 倍率 100% → 110% · 削韧 10 · 间隔 0.6s", "升级：金币 60", "升级", True, "#D9534F"),
        ("技能一（QSkill）  Lv.1 / 2", "火 · 倍率 250% → 275% · 冷却 6.0s（受冷却缩减影响）· 削韧 20", "升级：金币 100、精华 10", "升级", True, "#D9534F"),
        ("闪避（Dodge）  Lv.1（不可升级）", "耐力 25 · 无敌帧 0.3s · 冷却 — · 重复按 Shift / 右键", "不可升级", "已达上限", False, "#B7791F"),
        ("闪避攻击（DodgeAttack）  Lv.1（被动状态，不可升级）", "冰 · 倍率 130% · 持续 3s · 仅第一次左键普攻触发", "不可升级", "不可升级", False, "#5C7CA6"),
    ]
    y = 312
    for name, desc, cost, act, enabled, tag in skills:
        c.rr((148, y, 782, y + 100), 8, PANEL, LINE, 1)
        c.rr((160, y + 10, 166, y + 90), 3, tag)
        c.text((178, y + 12), name, 14, NAVY, True)
        c.text((178, y + 42), desc, 11.5, INK)
        c.text((178, y + 68), cost, 11.5, GRAY if not enabled else ORANGE)
        if enabled:
            button(c, (644, y + 30, 768, y + 72), act, fill=ORANGE, size=13)
        else:
            button(c, (644, y + 30, 768, y + 72), act, fill="#E9EEF5", color=LOCK, outline=LINE, size=12)
        y += 110
    c.text((148, 742), "技能等级存于档案 skills（按 skillId）；冷却/耐力/间隔/削韧/范围不随等级变化。", 10.5, GRAY)

    # right card
    c.rr((820, 170, 1470, 766), 10, PANEL, LINE, 1)
    c.text((838, 182), "B 流脉与天赋（按英雄独立，不可重置）", 17, ORANGE, True)
    c.rr((838, 214, 1452, 406), 8, SOFT, LINE, 1)
    c.text((852, 224), "Flow_Hero01  Lv.1 / 2", 15, NAVY, True)
    c.text((852, 252), "已生效：Lv1 攻击力 +5", 12.5, GOOD, True)
    c.text((852, 276), "下一级 Lv2：生命上限 +100 · 解锁二选一天赋", 12, INK)
    c.text((852, 300), "消耗：金币 150、精华 20、训练碎片 3", 12, INK)
    button(c, (1222, 290, 1438, 332), "流脉升级", fill="#E9EEF5", color=LOCK, outline=LINE, size=12.5)
    c.text((852, 330), "材料不足：训练碎片 1/3（金币、精华足够，不扣除）", 11.5, RED, True)
    c.text((852, 358), "流脉共 2 级测试数据；每级 StatBonus 累加生效，不可重置。", 10.5, GRAY)
    c.text((852, 380), "当前英雄：Hero01（切换英雄后显示各自流脉；S5 仍沿用档案已选英雄）", 10.5, GRAY)

    c.rr((838, 422, 1452, 522), 8, SOFT, LINE, 1)
    c.text((852, 432), "固定天赋（流脉 Lv1 自动解锁）", 12.5, ORANGE, True)
    c.text((852, 458), "铁心", 15, NAVY, True)
    c.text((920, 460), "英勇 +3%", 13, INK)
    c.text((1350, 458), "已解锁 · 生效中", 12, GOOD, True, "ra")

    c.rr((838, 538, 1452, 730), 8, SOFT, LINE, 1)
    c.text((852, 548), "二选一天赋（流脉 Lv2 解锁）", 12.5, ORANGE, True)
    c.rr((852, 578, 1128, 644), 8, PANEL, LINE, 1)
    c.text((866, 588), "A  锐意", 14, LOCK, True)
    c.text((866, 612), "暴击率 +5%", 12, LOCK)
    c.text((1112, 588), "未解锁", 11, LOCK, False, "ra")
    c.rr((1142, 578, 1418, 644), 8, PANEL, LINE, 1)
    c.text((1156, 588), "B  破锋", 14, LOCK, True)
    c.text((1156, 612), "破势强度 +5%", 12, LOCK)
    c.text((1402, 588), "未解锁", 11, LOCK, False, "ra")
    wrap_text(c, (852, 654), "解锁后默认选中 A，可在 A / B 之间随时免费切换（同一时间只生效 1 个），不重置流脉等级。切换仅在角色界面/大世界生效；副本内只读。", 10.5, GRAY, False, max_width=570, line_gap=15)
    wrap_text(c, (852, 702), "Hero02 流脉（Flow_Hero02）：Lv1 守夜（生命上限 +80）；Lv2 二选一：寒霜共鸣（冰增伤 +8%）/ 技精（技能增伤 +5%）。", 10.5, GRAY, False, max_width=570, line_gap=15)
    save(c, "s5_character_skill_wireframe.png", "图 2 S5 角色界面 · 技能页（武器 / 技能升级 / 流脉 / 固定天赋 / 二选一天赋切换）· 16:9 非最终美术")


# ---------------------------------------------------------------- Figure 3: equipment tab
def equip_tab():
    c = shell(
        "角色（Esc 打开 · 装备页 · 图 3）",
        "5 槽装备 + 独立武器 + 套装效果 + 背包 + 详情与操作 · 16:9 非最终美术",
        2,
        "示例成功：“已装备「霜誓·上衣」；霜誓 2 件效果已解锁（防御 +15）”。卸下/卸宝石/分解在背包满、副本内只读时被拒绝并提示；分解需二次确认。",
    )
    # left slots
    c.rr((130, 170, 560, 766), 10, PANEL, LINE, 1)
    c.text((148, 182), "A 装备槽（5 槽）", 17, ORANGE, True)
    slots = [
        ("头甲", "炽焰·头甲", "10", "宝石：炎晶（火增伤 +5%，套装词条 +1）", True),
        ("上衣", "炽焰·上衣", "10", "宝石孔：空（可镶嵌 1 颗）", False),
        ("裤子", "炽焰·裤子", "10", "宝石孔：空（可镶嵌 1 颗）", False),
        ("鞋子", "霜誓·鞋子", "10", "宝石孔：无孔（不可镶嵌）", False),
        ("饰品", "炽焰·饰品", "10", "宝石孔：空（可镶嵌 1 颗）", False),
    ]
    y = 212
    for slot, name, glory, sub, selected in slots:
        c.rr((148, y, 542, y + 60), 8, "#FFF7F1" if selected else SOFT, ORANGE if selected else LINE, 2 if selected else 1)
        c.rr((158, y + 12, 216, y + 44), 6, NAVY)
        c.text((187, y + 28), slot, 12.5, "#FFFFFF", True, "mm")
        c.text((228, y + 8), f"{name} · 荣耀装等 {glory}", 13, NAVY, True)
        c.text((228, y + 34), sub, 10.5, GRAY)
        y += 66
    c.rr((148, 548, 542, 618), 8, SOFT, LINE, 1)
    c.text((162, 556), "武器（独立，不占 5 槽）", 12, ORANGE, True)
    c.text((162, 578), "试炼短剑 Lv.1 · 攻击力贡献 +0（Lv2 +10）", 11.5, INK)
    c.text((162, 598), "武器升级在「B 技能」页操作", 10.5, GRAY)
    c.rr((148, 630, 542, 752), 8, SOFT, LINE, 1)
    c.text((162, 638), "套装效果（词条 = 装备 1 条/件 + 宝石 0/1 条）", 11.5, ORANGE, True)
    c.text((162, 662), "炽焰：词条 5（装备 4 + 宝石 1）", 12.5, NAVY, True)
    wrap_text(c, (162, 684), "2 件 已解锁：攻击力 +12；4 件 已解锁：火增伤 +10%、暴击伤害 +15%", 10.5, GOOD, False, max_width=365, line_gap=15)
    c.text((162, 724), "霜誓：词条 1（装备 1 + 宝石 0）→ 2/4 件未解锁", 10.5, GRAY)

    # middle bag
    c.rr((580, 170, 1000, 766), 10, PANEL, LINE, 1)
    c.text((598, 182), "B 背包（6 / 1000）", 17, ORANGE, True)
    filters = [("全部", True), ("装备", False), ("宝石", False), ("铭文", False)]
    fx = 598
    for label, on in filters:
        if on:
            button(c, (fx, 214, fx + 58, 244), label, fill=NAVY, size=11.5)
        else:
            button(c, (fx, 214, fx + 58, 244), label, fill="#E9EEF5", color=NAVY, outline=LINE, size=11.5)
        fx += 66
    c.text((982, 220), "分页 1 / 1", 11, GRAY, False, "ra")
    items = [
        ("霜誓·上衣（荣耀装等 12）", "装备", True, "#F3F7FC"),
        ("霜誓·头甲（荣耀装等 14）", "装备", False, None),
        ("旧版宝箱装备（荣耀装等 24）", "装备 · 旧版", False, "#F7F7F7"),
        ("炎晶 ×1", "宝石", False, "#FFF9EC"),
        ("霜晶 ×1", "宝石", False, "#F0F8FF"),
        ("悟纹 ×1", "铭文", False, "#F5F2FA"),
    ]
    y = 258
    for name, tag, selected, tint in items:
        c.rr((598, y, 982, y + 48), 8, tint if tint else SOFT, ORANGE if selected else LINE, 2 if selected else 1)
        c.rr((608, y + 12, 624, y + 36), 3, ORANGE if selected else "#9FB4CE")
        c.text((634, y + 14), name, 12, NAVY, True)
        c.text((970, y + 15), tag, 10.5, GRAY, False, "ra")
        y += 56
    wrap_text(c, (598, 612), "每页 10 条，支持按 全部 / 装备 / 宝石 / 铭文 筛选；材料、金币、精华、钥匙不在背包显示。", 10.5, GRAY, False, max_width=380, line_gap=15)
    wrap_text(c, (598, 666), "选中背包中的装备或槽位中的装备，右侧显示详情；点击操作按钮后按服务器/本机档案校验结果刷新并给出可读提示。", 10.5, GRAY, False, max_width=380, line_gap=15)
    wrap_text(c, (598, 720), "旧版宝箱装备来自 S4 占位迁移：无套装/词条/宝石孔，可按荣耀装等计入当前装等，可分解为合成材料 ×1。", 10.5, GRAY, False, max_width=380, line_gap=15)

    # right detail
    c.rr((1020, 170, 1470, 766), 10, PANEL, LINE, 1)
    c.text((1038, 182), "C 装备详情与操作", 17, ORANGE, True)
    c.rr((1038, 214, 1452, 556), 8, SOFT, LINE, 1)
    c.text((1054, 224), "霜誓·上衣（荣耀装等 12）", 15, NAVY, True)
    c.text((1054, 252), "套装：霜誓 · 部位：上衣 · 无稀有度", 11.5, GRAY)
    c.text((1054, 280), "基础属性：防御 +12、生命上限 +100", 12.5, INK)
    c.text((1054, 306), "固定词条：生命上限 Lv.2 +60", 12.5, INK)
    c.text((1054, 332), "宝石孔：空（可镶嵌 1 颗）", 12.5, INK)
    c.text((1054, 358), "分解产出：合成材料 ×1", 11.5, GRAY)
    c.d.line((1054, 384, 1436, 384), fill=LINE, width=1)
    c.text((1054, 392), "套装词条：霜誓 2（装备 2 + 宝石 0）", 12, NAVY, True)
    c.text((1054, 418), "2 件：已解锁 → 防御力 +15", 11.5, GOOD, True)
    c.text((1054, 442), "4 件：未解锁（需要 4 条霜誓词条）", 11.5, GRAY)
    wrap_text(c, (1054, 472), "选中已装备物品时，按钮切换为「卸下」「卸下宝石」；无孔装备不显示镶嵌；宝石/铭文不显示分解按钮。", 10.5, GRAY, False, max_width=380, line_gap=15)
    c.text((1054, 524), "当前荣耀装等 10 · 历史最高 10", 11, GRAY)
    button(c, (1038, 576, 1160, 620), "装备", fill=ORANGE, size=13.5)
    button(c, (1174, 576, 1310, 620), "镶嵌宝石", fill=NAVY, size=13.5)
    button(c, (1324, 576, 1452, 620), "分解", fill="#FCEDEA", color=ENEMY, outline="#E0A39A", size=13.5)
    wrap_text(c, (1038, 636), "按钮可用条件：装备/卸下/镶嵌/卸下宝石/分解均需在大世界（个人或房主世界）；副本内全部禁用并提示只读原因；背包满时卸下/卸下宝石被拒绝。", 10.5, GRAY, False, max_width=400, line_gap=15)
    wrap_text(c, (1038, 700), "装备替换顺序：先从背包装备到槽位，再把原槽位装备放回背包（避免满包误判溢出）。", 10.5, GRAY, False, max_width=400, line_gap=15)
    save(c, "s5_character_equip_wireframe.png", "图 3 S5 角色界面 · 装备页（5 槽 / 武器 / 套装效果 / 背包筛选分页 / 详情与操作）· 16:9 非最终美术")


# ---------------------------------------------------------------- Figure 4: rune tab
def rune_tab():
    c = shell(
        "角色（Esc 打开 · 铭文页 · 图 4）",
        "3 个铭文槽 + 3 件铭文（独立于装备与宝石，只加角色属性）· 16:9 非最终美术",
        3,
        "示例：“已装备「悟纹」到槽位 3；暴击率 9.0% → 12.0%”；失败：“同名铭文已装备” / “铭文槽已满，请先卸下” / “背包已满，无法卸下铭文”。",
    )
    # left slots
    c.rr((130, 170, 700, 766), 10, PANEL, LINE, 1)
    c.text((148, 182), "A 铭文槽（3 槽）", 17, ORANGE, True)
    runes = [
        ("槽位 1", "战纹", "攻击力 +10", True),
        ("槽位 2", "守纹", "防御力 +15", True),
        ("槽位 3", "空槽", "可从背包选择铭文装备", False),
    ]
    y = 216
    for slot, name, desc, equipped in runes:
        c.rr((148, y, 682, y + 78), 8, SOFT if equipped else "#FAFBFD", LINE, 1)
        c.rr((158, y + 20, 226, y + 58), 6, NAVY if equipped else "#B9C5D4")
        c.text((192, y + 39), slot, 12, "#FFFFFF", True, "mm")
        c.text((244, y + 12), name, 15, NAVY, True)
        c.text((244, y + 42), desc, 12, INK if equipped else GRAY)
        if equipped:
            button(c, (566, y + 22, 668, y + 58), "卸下", fill="#E9EEF5", color=NAVY, outline=LINE, size=12.5)
        y += 88
    c.rr((148, 500, 682, 650), 8, SOFT, LINE, 1)
    c.text((162, 510), "铭文规则", 13, ORANGE, True)
    notes = [
        "铭文是独立物品，不占 5 个装备槽；",
        "不与宝石 / 装备词条联动，不计入套装词条；",
        "任意槽位可放任意铭文（Runes.SlotType = Any）；",
        "同名铭文同一时间只能装备 1 件；",
        "装备 / 卸下只改变角色属性；副本内只读。",
    ]
    yy = 536
    for n in notes:
        c.text((162, yy), "· " + n, 11.5, INK)
        yy += 22
    wrap_text(c, (148, 668), "当前铭文合计：攻击力 +10、防御力 +15（已计入属性页）。初始 3 件铭文随新档/迁移一次性发放并置于槽位 1–3。", 10.5, GRAY, False, max_width=370, line_gap=15)

    # middle bag
    c.rr((720, 170, 1060, 766), 10, PANEL, LINE, 1)
    c.text((738, 182), "B 背包 · 铭文（1）", 17, ORANGE, True)
    button(c, (738, 216, 796, 246), "铭文", fill=NAVY, size=11.5)
    c.text((1042, 222), "分页 1 / 1", 11, GRAY, False, "ra")
    c.rr((738, 262, 1042, 312), 8, "#FFF7F1", ORANGE, 2)
    c.text((752, 274), "悟纹（暴击率 +3%）", 13, NAVY, True)
    c.text((752, 296), "槽类型：Any", 10.5, GRAY)
    wrap_text(c, (738, 334), "背包筛选「铭文」后列出未装备的铭文；卸下后回到背包。背包满时无法卸下铭文，提示后保持原槽位不变。", 10.5, GRAY, False, max_width=300, line_gap=15)
    wrap_text(c, (738, 420), "初始 3 件铭文：战纹（攻击 +10）、守纹（防御 +15）、悟纹（暴击率 +3%）；S5 不新增铭文掉落来源。", 10.5, GRAY, False, max_width=300, line_gap=15)

    # right detail
    c.rr((1080, 170, 1470, 766), 10, PANEL, LINE, 1)
    c.text((1098, 182), "C 所选铭文", 17, ORANGE, True)
    c.rr((1098, 214, 1452, 600), 8, SOFT, LINE, 1)
    c.text((1114, 226), "悟纹", 19, NAVY, True)
    c.text((1114, 260), "属性：暴击率 +3%", 14, INK, True)
    c.text((1114, 288), "槽类型：任意（Any）", 12, GRAY)
    c.text((1114, 322), "装备到：", 12.5, NAVY, True)
    button(c, (1114, 350, 1436, 388), "装备到槽位 1（已占用）", fill="#E9EEF5", color=LOCK, outline=LINE, size=12)
    button(c, (1114, 396, 1436, 434), "装备到槽位 2（已占用）", fill="#E9EEF5", color=LOCK, outline=LINE, size=12)
    button(c, (1114, 442, 1436, 482), "装备到槽位 3（空）", fill=ORANGE, size=13.5)
    c.text((1114, 502), "属性预览：暴击率 9.0% → 12.0%", 12.5, GOOD, True)
    wrap_text(c, (1114, 532), "装备后背包 -1、槽位 +1；已占用槽位需先卸下；确认后立即重算属性与面板。", 10.5, GRAY, False, max_width=320, line_gap=15)
    wrap_text(c, (1098, 620), "界面只读权威快照；点击“装备到槽位 / 卸下”后显示成功或失败原因。副本内按钮禁用并提示“副本内不可更换铭文”。", 10.5, GRAY, False, max_width=350, line_gap=15)
    save(c, "s5_character_rune_wireframe.png", "图 4 S5 角色界面 · 铭文页（3 槽 / 背包铭文 / 装备到槽位 / 属性预览）· 16:9 非最终美术")


# ---------------------------------------------------------------- Figure 5: mail & modals
def mail_modals():
    c = shell(
        "角色（邮件视图 · 弹窗示例 · 图 5）",
        "系统邮件（查看 / 领取 / 背包溢出）· 宝石镶嵌选择 · 分解确认 · 开箱结果提示 · 16:9 非最终美术",
        2,
        "入口：角色界面右上「邮件（N）」；F4 关闭整个角色界面。邮件/弹窗只读权威结果；背包满时领取被拒绝且邮件保留。",
        resources=("Hero01 · 定位：强攻 · 当前荣耀装等 10（历史最高 10）",
                   "金币 520 · 精华 86 · 副本钥匙 5 · 背包 6/1000"),
        mail_label="邮件（2）· 当前",
    )
    # left mail view
    c.rr((130, 170, 770, 766), 10, PANEL, LINE, 1)
    c.text((148, 182), "邮件（2）· 系统邮件", 17, ORANGE, True)
    button(c, (620, 184, 752, 222), "返回角色", fill=NAVY, size=12)
    # mail 1
    c.rr((148, 236, 752, 448), 8, SOFT, ORANGE, 2)
    c.text((162, 246), "宝箱奖励（背包已满）", 14.5, NAVY, True)
    c.text((162, 272), "发件人：系统 · 2026-12-26 13:05 · 永不过期", 10.5, GRAY)
    c.text((162, 296), "背包已满，以下物品由系统邮件补发。", 11.5, INK)
    c.rr((162, 322, 600, 356), 6, PANEL, LINE, 1)
    c.text((172, 331), "霜誓·上衣（荣耀装等 14）", 11.5, NAVY, True)
    c.rr((162, 362, 600, 396), 6, PANEL, LINE, 1)
    c.text((172, 371), "炎晶 ×1（火增伤 +5%，镶嵌后追加词条）", 11.5, NAVY, True)
    button(c, (634, 386, 738, 426), "领取", fill=ORANGE, size=13)
    # mail 2
    c.rr((148, 462, 752, 622), 8, SOFT, LINE, 1)
    c.text((162, 472), "旧版宝箱奖励（溢出）", 14.5, NAVY, True)
    c.text((162, 498), "发件人：系统 · 旧版迁移 · 永不过期", 10.5, GRAY)
    c.rr((162, 522, 520, 556), 6, PANEL, LINE, 1)
    c.text((172, 531), "旧版宝箱装备（荣耀装等 24）", 11.5, NAVY, True)
    button(c, (634, 540, 738, 580), "领取", fill=ORANGE, size=13)
    wrap_text(c, (148, 640), "容量 50 封（GameRules.MailboxCapacity）；过期天数 0 = 不过期（MailExpireDays）。领取成功 → 附件入背包并移除邮件；背包剩余格不足 → 提示且邮件保留；重复领取 → “邮件已领取或不存在”。", 10.5, GRAY, False, max_width=590, line_gap=15)
    wrap_text(c, (148, 712), "S4 旧版溢出装备在 v2→v3 迁移时转为旧版宝箱装备邮件；背包与邮件均满时新宝箱奖励失败并整体回滚。", 10.5, GRAY, False, max_width=590, line_gap=15)

    # right top: gem socket modal
    c.rr((790, 170, 1470, 462), 10, PANEL, LINE, 1)
    c.text((808, 182), "宝石镶嵌选择（弹窗示例）", 17, ORANGE, True)
    c.text((808, 214), "为「炽焰·头甲」镶嵌宝石（当前孔位：空）", 12.5, NAVY, True)
    c.rr((808, 242, 1452, 296), 8, "#FFF7F1", ORANGE, 2)
    c.text((824, 254), "炎晶 · 火增伤 +5% · 计入炽焰套装词条 +1", 12.5, NAVY, True)
    c.text((1436, 256), "选中", 11, ORANGE, True, "ra")
    c.rr((808, 304, 1452, 358), 8, SOFT, LINE, 1)
    c.text((824, 316), "霜晶 · 冰增伤 +5% · 计入炽焰套装词条 +1", 12.5, INK)
    button(c, (808, 372, 916, 412), "镶嵌", fill=ORANGE, size=13)
    button(c, (930, 372, 1038, 412), "取消", fill="#E9EEF5", color=NAVY, outline=LINE, size=13)
    wrap_text(c, (1058, 372), "每件装备最多 1 孔；已镶嵌需先卸下；宝石从背包装入装备孔位。", 10.5, GRAY, False, max_width=380, line_gap=15)

    # right bottom: decompose confirm + chest result
    c.rr((790, 478, 1470, 766), 10, PANEL, LINE, 1)
    c.text((808, 490), "分解确认（弹窗示例）", 17, ORANGE, True)
    c.rr((808, 520, 1452, 636), 8, "#FFF7F1", ORANGE, 2)
    c.text((824, 530), "确认分解「霜誓·上衣（荣耀装等 12）」？", 13.5, NAVY, True)
    c.text((824, 556), "分解后获得 合成材料 ×1，不可恢复；已装备物品需先卸下。", 11.5, INK)
    button(c, (1200, 584, 1330, 622), "确认分解", fill=ENEMY, size=12.5)
    button(c, (1340, 584, 1440, 622), "取消", fill="#E9EEF5", color=NAVY, outline=LINE, size=12.5)
    c.text((808, 654), "开箱结果（S5 真实奖励示例，逐条显示）：", 12, ORANGE, True)
    wrap_text(c, (808, 678), "获得 炽焰·头甲（荣耀装等 12）／霜誓·鞋子（荣耀装等 14）／炎晶 ×1／金币 ×105／精华 ×16／训练碎片 ×2", 11.5, INK, False, max_width=640, line_gap=16)
    wrap_text(c, (808, 716), "背包已满：“3 件物品已发送到邮件”；背包与邮件均满：开箱失败并回滚（不扣钥匙、不标记已开启）。", 10.5, GRAY, False, max_width=640, line_gap=15)
    save(c, "s5_mail_overflow_wireframe.png", "图 5 S5 邮件视图与弹窗（系统邮件/领取、宝石镶嵌选择、分解二次确认、开箱真实奖励提示）· 16:9 非最终美术")


if __name__ == "__main__":
    attr_tab()
    skill_tab()
    equip_tab()
    rune_tab()
    mail_modals()
