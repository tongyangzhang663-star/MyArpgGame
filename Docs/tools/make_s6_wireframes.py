# -*- coding: utf-8 -*-
"""Draw the S6 wireframes (16:9): world drop HUD, synthesis tab, synthesis modal, drop overflow mail."""
from make_s2_wireframes import (
    Canvas,
    NAVY,
    ORANGE,
    INK,
    GRAY,
    LINE,
    PANEL,
    SOFT,
    BG,
    HP,
    STAMINA,
    ENEMY,
    font,
)
from make_s5_wireframes import wrap_text, button, save, GOOD, RED, LOCK, BG_WIN


def char_shell(title, subtitle, active_tab, hint, resources=("Hero01 · 定位：强攻 · 当前荣耀装等 10（历史最高 10）",
                                                              "金币 520 · 精华 86 · 副本钥匙 5 · 背包 12/1000 · 合成材料 6"),
               mail_label="邮件（2）"):
    c = Canvas()
    c.d.rounded_rectangle((100, 20, 1500, 858), radius=14, fill=BG_WIN, outline=LINE, width=3)
    c.text((130, 38), title, 22, NAVY, True)
    c.text((130, 70), subtitle, 12.5, GRAY)
    c.rr((700, 34, 1472, 100), 8, PANEL, LINE, 1)
    c.text((716, 42), resources[0], 13.5, NAVY, True)
    c.text((716, 70), resources[1], 12.5, INK)
    button(c, (1322, 48, 1458, 88), mail_label, fill="#FFF4EC", color=ORANGE, outline=ORANGE, size=12.5)
    tabs = ["A 属性", "B 技能", "C 装备", "D 铭文", "E 合成"]
    x = 130
    for i, t in enumerate(tabs):
        box = (x, 112, x + 150, 156)
        if i == active_tab:
            button(c, box, t, fill=ORANGE, color="#FFFFFF", size=14)
        else:
            button(c, box, t, fill=PANEL, color=NAVY, outline=LINE, size=14)
        x += 162
    c.text((1470, 124), "B 打开 · F4 关闭 · 与 T 队伍面板 / P 组队平台互斥", 11.5, GRAY, False, "ra")
    c.rr((130, 778, 1470, 836), 10, "#FFF7F1", "#F4C3A5", 1)
    c.text((148, 788), "E 可读提示（示例）", 14, ORANGE, True)
    wrap_text(c, (148, 812), hint, 12, INK, False, max_width=1290, line_gap=17)
    return c


# ---------------------------------------------------------------- Figure 1: world drop HUD
def world_drop():
    c = Canvas()
    c.d.rounded_rectangle((40, 20, 1560, 838), radius=14, fill="#E9EEF5", outline=LINE, width=3)
    c.text((70, 40), "大世界击杀掉落与自动拾取（图 1）", 22, NAVY, True)
    c.text((1530, 46), "S6 · 16:9 · 非最终美术 · 构建标识 demo-s6", 13, GRAY, False, "ra")

    # top target bar
    c.rr((480, 76, 1120, 132), 10, PANEL, LINE, 1)
    c.text((500, 84), "目标：近战小怪 · 已击败", 15, NAVY, True)
    c.bar(500, 112, 600, 10, 0.0, HP, "0/600")
    # party panel left
    c.rr((60, 150, 330, 300), 10, PANEL, LINE, 1)
    c.text((76, 160), "队伍（房主世界）", 14.5, ORANGE, True)
    c.text((76, 190), "Hero01 · 生命 1170/1190", 12.5, NAVY, True)
    c.bar(76, 214, 230, 8, 0.98, HP)
    c.text((76, 236), "在场真人玩家：全体各得一份掉落", 11.5, INK)
    c.text((76, 260), "AI 队友击杀 → 不掉落；离线不补发", 11, GRAY)

    # scene placeholder
    c.dashed_rect((360, 170, 1020, 470), color="#9AA7B8", width=2)
    c.text((690, 280), "灰盒大世界 L_CombatGym", 20, GRAY, True, "mm")
    c.text((690, 314), "小怪死亡 → 世界内所有真人玩家各自获得一份奖励并入本地档案", 13, NAVY, False, "mm")
    c.text((690, 346), "不生成地面掉落物实体 · 无需靠近或按键拾取", 13.5, GRAY, False, "mm")
    c.text((690, 392), "训练假人 / 副本内小怪与 Boss 不掉落", 12.5, RED, True, "mm")

    # right log/toast panel
    c.rr((1050, 150, 1520, 540), 10, PANEL, LINE, 1)
    c.text((1066, 160), "日志 / 获得提示（既有 E 区）", 15, ORANGE, True)
    lines = [
        ("击杀 近战小怪！", 13, NAVY, True),
        ("获得 金币 ×12", 15, ORANGE, True),
        ("获得 训练碎片 ×1", 15, ORANGE, True),
        ("获得 炎晶 ×1", 15, ORANGE, True),
        ("背包已满，1 件物品已发送到邮件", 12.5, INK, False),
    ]
    y = 200
    for text, size, color, bold in lines:
        c.rr((1064, y, 1506, y + 46), 8, SOFT, LINE, 1)
        c.text((1080, y + 14), text, size, color, bold)
        y += 56
    wrap_text(c, (1066, 500), "来源：Drops.csv WorldKill 行；金币 8–14 必出、训练碎片 60%、精华碎片 25%、宝石 8%。", 10.5, GRAY, False, max_width=430, line_gap=15)

    # resource bar bottom left
    c.rr((60, 560, 700, 640), 10, PANEL, LINE, 1)
    c.text((76, 570), "资源变化（自动入档）", 14, ORANGE, True)
    c.text((76, 598), "金币 520→532 · 精华 86 · 副本钥匙 5 · 背包 1000/1000（满） · 邮件（2→3）", 12.5, INK)
    c.rr((60, 660, 1020, 742), 10, "#FFF7F1", "#F4C3A5", 1)
    c.text((76, 672), "失败示例：背包与邮件均已满 → 整次掉落回滚", 13, RED, True)
    c.text((76, 704), "提示「背包与邮件均已满，无法拾取掉落」；无任何金币/材料/物品/邮件变化。", 12, INK)

    c.text((70, 800), "B 角色界面 · F4 关闭最上层 · T 队伍面板 · P 组队平台 · F1/F2/F3 调试 · HUD 构建标识 demo-s6 · 不新增按键，不绑定不拦截 Esc", 12, GRAY)
    save(c, "s6_world_drop_wireframe.png", "图 1 S6 大世界击杀掉落与自动拾取（HUD 多行获得提示、无地面掉落物）· 16:9 非最终美术")


# ---------------------------------------------------------------- Figure 2: synthesis tab
def synthesis_tab():
    c = char_shell(
        "角色界面 · 合成（图 2）",
        "E 合成页签：4 条配方（2 装备 + 2 宝石）· 产物预览 · 持有/需求 · 二次确认",
        4,
        "示例：合成需二次确认弹窗；取消不改变任何数据；副本内按钮禁用并提示只读原因；保存失败自动回滚并提示「存档失败：…」。",
    )
    cards = [
        (
            "合成炽焰·头甲",
            "Ember_Head · 炽焰·头甲｜荣耀装等 10 · 词条等级 2 · 火增伤 +6%",
            "合成材料 6/3 · 训练碎片 4/2",
            "金币 520/150",
            True,
            "",
        ),
        (
            "合成霜誓·鞋子",
            "Frost_Boots · 霜誓·鞋子｜荣耀装等 12 · 词条等级 2 · 破势效率 +4%",
            "合成材料 6/4 · 训练碎片 4/3",
            "金币 520/180 · 精华 86/10",
            True,
            "",
        ),
        (
            "合成霜晶",
            "Gem_Frost · 霜晶｜冰增伤 +5%（宝石，新实例入背包）",
            "合成材料 6/2 · 炎晶 2/2",
            "金币 520/100",
            True,
            "",
        ),
        (
            "合成炎晶",
            "Gem_Flame · 炎晶｜火增伤 +5%（宝石，新实例入背包）",
            "合成材料 0/2 · 霜晶 0/2",
            "金币 90/100",
            False,
            "材料不足：合成材料 0/2 · 金币不足（需要 100，当前 90）",
        ),
    ]
    positions = [
        (130, 180, 786, 448),
        (812, 180, 1468, 448),
        (130, 466, 786, 734),
        (812, 466, 1468, 734),
    ]
    for (title, out, inputs, cost, enabled, note), (x0, y0, x1, y1) in zip(cards, positions):
        c.rr((x0, y0, x1, y1), 10, PANEL, LINE, 2)
        c.text((x0 + 16, y0 + 12), title, 17, NAVY, True)
        c.rr((x0 + 16, y0 + 46, x1 - 16, y0 + 112), 8, SOFT, LINE, 1)
        c.text((x0 + 26, y0 + 54), "产物预览", 11.5, ORANGE, True)
        wrap_text(c, (x0 + 26, y0 + 74), out, 12, INK, False, max_width=(x1 - x0 - 60), line_gap=16)
        c.text((x0 + 16, y0 + 130), "消耗", 12, ORANGE, True)
        c.text((x0 + 16, y0 + 156), inputs, 13, NAVY, True)
        c.text((x0 + 16, y0 + 184), cost, 13, NAVY, True)
        if enabled:
            button(c, (x1 - 150, y1 - 66, x1 - 24, y1 - 22), "合成", fill=ORANGE, size=14)
            c.text((x0 + 16, y0 + 220), "可合成 · 点击后弹出「确认合成」弹窗", 11, GOOD)
        else:
            button(c, (x1 - 150, y1 - 66, x1 - 24, y1 - 22), "合成", fill="#DDE4ED", color=LOCK, outline=LINE, size=14)
            wrap_text(c, (x0 + 16, y0 + 214), note, 11, RED, False, max_width=(x1 - x0 - 190), line_gap=15)
    save(c, "s6_synthesis_tab_wireframe.png", "图 2 S6 角色界面合成页（E 合成：配方卡片、产物预览、持有/需求、费用与合成按钮状态）· 16:9 非最终美术")


# ---------------------------------------------------------------- Figure 3: synthesis modal & messages
def synthesis_modal():
    c = Canvas()
    c.d.rounded_rectangle((100, 20, 1500, 858), radius=14, fill=BG_WIN, outline=LINE, width=3)
    c.text((130, 38), "合成确认弹窗与结果提示（图 3）", 22, NAVY, True)
    c.text((130, 70), "角色界面 E 合成 → 点击「合成」→ 模态确认 → 确认执行一次 / 取消不改数据", 12.5, GRAY)

    # left: panel + modal
    c.rr((130, 120, 860, 830), 10, PANEL, LINE, 1)
    c.text((150, 132), "确认合成（模态弹窗示例）", 17, ORANGE, True)
    c.rr((150, 168, 840, 300), 8, SOFT, LINE, 1)
    c.text((166, 178), "产物", 12, ORANGE, True)
    c.text((166, 204), "炽焰·头甲（Ember_Head）· 荣耀装等 10 · 词条等级 2", 14, NAVY, True)
    c.text((166, 234), "词条：火增伤 +6%（= ComputeAffixValue 插值）· 宝石孔：空", 12.5, INK)
    c.text((166, 262), "进入背包，不自动穿戴；不改变当前/历史最高荣耀装等。", 11.5, GRAY)

    c.text((150, 320), "消耗（持有 → 扣除后）", 13, ORANGE, True)
    rows = [
        ("合成材料 ×3", "6 → 3"),
        ("训练碎片 ×2", "4 → 2"),
        ("金币 150", "520 → 370"),
    ]
    y = 352
    for label, change in rows:
        c.rr((150, y, 840, y + 46), 8, "#FFF7F1", "#F4C3A5", 1)
        c.text((166, y + 12), label, 13.5, NAVY, True)
        c.text((824, y + 12), change, 13.5, INK, True, "ra")
        y += 56

    button(c, (150, 548, 310, 596), "确认", fill=ORANGE, size=15)
    button(c, (326, 548, 470, 596), "取消", fill="#E9EEF5", color=NAVY, outline=LINE, size=15)
    wrap_text(c, (150, 616), "确认 → RequestGrowthOp(\"Synthesize\", 0, RecipeId)：扣除输入并生成产物，仅执行一次，保存失败整次回滚；成功后刷新属性快照与提示「已合成「…」」。", 11.5, INK, False, max_width=680, line_gap=17)
    wrap_text(c, (150, 698), "F4：先关闭本确认弹窗（顶层模态），再次 F4 关闭角色界面；弹窗打开时 B / T / P 不切换或新建面板；取消不改变任何数据。", 11.5, GRAY, False, max_width=680, line_gap=17)

    # right: message examples
    c.rr((890, 120, 1470, 830), 10, PANEL, LINE, 1)
    c.text((910, 132), "提示文案示例（E 可读提示）", 17, ORANGE, True)
    msgs = [
        ("成功", "已合成「合成炽焰·头甲」", GOOD),
        ("材料不足", "材料不足：合成材料 2/3", RED),
        ("金币不足", "金币不足（需要 150，当前 90）", RED),
        ("精华不足", "精华不足（需要 10，当前 0）", RED),
        ("背包已满", "背包已满，无法合成", RED),
        ("配方不存在", "配方不存在", RED),
        ("副本只读", "只读：副本内不可更换装备、武器、铭文或升级技能/流脉", RED),
        ("保存失败", "存档失败：无法写入临时文件（整次回滚，不扣除）", RED),
    ]
    y = 172
    for tag, text, color in msgs:
        c.rr((910, y, 1450, y + 68), 8, SOFT, LINE, 1)
        c.text((924, y + 8), tag, 11.5, ORANGE, True)
        wrap_text(c, (924, y + 30), text, 12.5, color, True, max_width=512, line_gap=16)
        y += 80
    save(c, "s6_synthesis_modal_wireframe.png", "图 3 S6 合成确认弹窗与成功/不足/只读/回滚提示示例 · 16:9 非最终美术")


# ---------------------------------------------------------------- Figure 4: overflow mail
def drop_overflow_mail():
    c = Canvas()
    c.d.rounded_rectangle((100, 20, 1500, 858), radius=14, fill=BG_WIN, outline=LINE, width=3)
    c.text((130, 38), "角色界面 · 邮件视图：掉落溢出与满邮箱（图 4）", 22, NAVY, True)
    c.text((130, 70), "从角色界面右上「邮件（N）」进入 · 系统邮件查看与领取 · B 打开 / F4 关闭", 12.5, GRAY)

    # left mail window
    c.rr((130, 120, 840, 830), 10, PANEL, LINE, 1)
    c.text((150, 132), "邮件（3）· 系统邮件", 18, NAVY, True)
    button(c, (690, 128, 820, 166), "返回角色", fill="#E9EEF5", color=NAVY, outline=LINE, size=12.5)
    c.rr((150, 186, 820, 430), 10, SOFT, LINE, 1)
    c.text((168, 198), "掉落奖励（背包已满）", 15, ORANGE, True)
    c.text((168, 226), "发件人：系统 · 永不过期（EExpiresAt = 0）", 10.5, GRAY)
    wrap_text(c, (168, 254), "背包已满，以下物品由系统邮件补发。", 12.5, INK, False, max_width=620, line_gap=17)
    c.rr((168, 294, 800, 336), 6, PANEL, LINE, 1)
    c.text((180, 304), "附件：训练碎片 ×1 · 炎晶 ×1（共 2 件）", 12.5, NAVY, True)
    button(c, (690, 356, 800, 396), "领取", fill=ORANGE, size=13)
    c.text((168, 372), "领取条件：背包剩余格 ≥ 附件数", 11.5, GRAY)
    wrap_text(c, (150, 448), "容量 50 封；邮件满时新掉落溢出 → 整次掉落失败并回滚（不发放金币/材料/物品、不产生邮件）。", 10.5, GRAY, False, max_width=670, line_gap=15)
    wrap_text(c, (150, 500), "领取成功 → 附件入背包并移除邮件，提示「已领取 2 件物品」；背包不足提示「背包已满，无法领取，请先清理背包」且邮件保留；重复领取「邮件已领取或不存在」。", 10.5, GRAY, False, max_width=670, line_gap=15)
    c.rr((150, 600, 820, 790), 10, "#FFF7F1", "#F4C3A5", 1)
    c.text((166, 612), "HUD 成功提示（背包满溢出示例）", 13, ORANGE, True)
    for i, line in enumerate(("获得 金币 ×12", "获得 训练碎片 ×1", "背包已满，1 件物品已发送到邮件")):
        c.text((166, 644 + i * 30), line, 13, NAVY, True)

    # right top: failure examples
    c.rr((870, 120, 1470, 430), 10, PANEL, LINE, 1)
    c.text((890, 132), "掉落失败（HUD 提示）", 17, ORANGE, True)
    c.rr((890, 172, 1450, 248), 8, "#FDECEC", "#E3B4B4", 1)
    c.text((904, 184), "背包与邮件均已满，无法拾取掉落", 14, RED, True)
    c.text((904, 214), "整次回滚：无货币/材料/物品/邮件变化", 11.5, INK)
    c.rr((890, 262, 1450, 338), 8, "#FDECEC", "#E3B4B4", 1)
    c.text((904, 274), "存档失败：无法写入临时文件", 14, RED, True)
    c.text((904, 304), "整次回滚：不发放、不写邮件、不改档案", 11.5, INK)
    wrap_text(c, (890, 356), "联机房主世界：房主服务器为世界内每名真人玩家各掷一份掉落并分别发给各自客户端；各客户端应用到自己的本地档案并回报；重复事件 ID 忽略；断线不补发；AI 队友无奖励。", 11, GRAY, False, max_width=560, line_gap=16)

    # right bottom: apply flow
    c.rr((870, 450, 1470, 830), 10, PANEL, LINE, 1)
    c.text((890, 462), "自动拾取流程（个人世界 / 房主世界）", 17, ORANGE, True)
    steps = [
        "1. 大世界小怪被真人击杀（副本/假人/AI 击杀不触发）",
        "2. 房主服务器按 Drops.csv WorldKill 行为每名真人玩家各掷一份",
        "3. 货币/材料直接入档；装备/宝石入背包或溢出邮件",
        "4. 背包与邮件均满 → 整次回滚并提示",
        "5. 存档失败 → 整次回滚并提示「存档失败：…」",
        "6. 成功 → HUD 逐条「获得 …」+ 刷新属性快照",
    ]
    y = 502
    for s in steps:
        c.rr((890, y, 1450, y + 42), 8, SOFT, LINE, 1)
        c.text((904, y + 11), s, 12.5, INK)
        y += 50
    save(c, "s6_drop_overflow_mail_wireframe.png", "图 4 S6 掉落溢出邮件、满邮箱回滚与自动拾取流程示例 · 16:9 非最终美术")


if __name__ == "__main__":
    world_drop()
    synthesis_tab()
    synthesis_modal()
    drop_overflow_mail()
