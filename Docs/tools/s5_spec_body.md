## 1. 目标与边界

本规格是主文档《四人联机共斗 ARPG 求职 Demo 需求方案》v0.4 第 7 章里程碑「M3 成长与掉落」的开工规格，也是 **S5「装备与角色养成验证切片」** 的实现与验收依据（S5 = M3 第一切片，以下简称 S5）。它承接《S4 副本与 Boss 验证切片内容与界面规格》v0.2 明确留待 M3 的三处接口：①宝箱奖励占位 `ChestEquip:<N>`；②空骨架 `UTrainEquipmentComponent` / `UTrainRuneComponent` 与仅有表头的 Equipment / Sets / Gems / Runes / Flows 五张表；③档案 v2 中预留的装备、背包、武器、技能、流脉、铭文、荣耀装等、货币、材料、邮件字段。S5 把这些接口实装为可演示的「打副本→开箱→换装/镶嵌/装铭文→升级→属性与战力变化→再进本」闭环。

**S4 之后的里程碑与切片划分（本规格的建议，待第 7 节确认）**：下一里程碑 = 主文档 v0.4 的 **M3「成长与掉落」**；拆为 **S5（本规格：角色养成与装备）** 与 **S6（待 S5 验收后另出规格：大世界掉落与自动拾取、击杀掉落表与经济产出、装备/宝石合成 P1 等 M3 剩余项）**。理由：M3 同时包含「装备/养成界面」与「大世界掉落/背包邮件/合成」两条相对独立的链路，S4 已验证宝箱与背包溢出，先做 S5 能把角色界面四页签与属性/伤害公式一次锁定并回归 S1–S4，S6 再接大世界掉落即可闭合 M3 出口。S5 不推翻 S1–S4 已确认口径；未收窄的长期规则仍以主文档 v0.4 与架构方案 v0.2 为准，收窄默认见 3.x 与第 7 节。

### 1.1 本切片做什么

- **角色界面四页签（FR-50 / FR-43）**：大世界与副本内按 `Esc` 打开角色界面（A 属性 / B 技能 / C 装备 / D 铭文），`F4` 关闭；右上角为资源栏（英雄、定位、当前/历史最高荣耀装等、金币、精华、副本钥匙、背包 n/1000、邮件 N）与「邮件（N）」入口。大世界可执行全部养成操作；副本内仅可浏览，所有写操作按钮禁用并说明原因（只允许在队伍面板切换定位，沿用 S4）。角色界面与 `T` 队伍面板、`P` 组队平台互斥；面板打开时释放鼠标并暂停本地角色输入，关闭后恢复（沿用 S2/S3/S4；多人不暂停游戏）。
- **5 槽装备与固定词条（FR-32 / FR-33）**：实装 5 个装备槽（头甲、上衣、裤子、鞋子、饰品）与 2 套套装共 10 件装备定义；每件装备的基础属性与词条类型固定，词条等级（1–3）与词条数值随掉落浮动；武器独立于 5 槽。支持背包装备/替换/卸下，装备实例带唯一实例 ID、套装、部位、荣耀装等、基础属性、词条（等级+数值）与 1 个可选宝石孔。
- **套装效果（FR-34）**：统计 5 个已穿戴装备上属于某套装的词条总数（含该装备上已镶嵌宝石追加的 1 条词条），达到阈值 2 / 4 分别解锁对应效果并计入属性；卸下装备或卸下宝石后计数与效果即时回退。
- **宝石（FR-35）**：实装 2 种宝石（炎晶、霜晶），每件装备最多 1 孔（4 件有孔、2 件无孔用于验证拒绝）；宝石由通关宝箱获得，可镶嵌与卸下；镶嵌后增加 1 条装备词条并计入所在装备的套装词条数，不改变装备原有固定词条。
- **铭文（FR-36）**：实装 3 个铭文槽与 3 件铭文（战纹、守纹、悟纹）；铭文是独立物品，放在独立铭文槽中，只增加角色属性，不占装备槽、不计入套装、不与宝石联动；新档与迁移档案一次性发放 3 件初始铭文并放在槽位 1–3，可卸下/重新装备。
- **荣耀装等重算（FR-37）**：当前荣耀装等 = 5 个装备槽已穿戴装备荣耀装等之和 ÷ 5 向上取整（空槽按 0）；历史最高荣耀装等只增不减；装备/卸下/迁移存档后即时重算并落盘。当前值继续用于副本入口与 Boss 修正（S4 3.8），历史最高只用于通关宝箱奖励。
- **武器、技能、流脉与天赋（FR-40 / FR-41 / FR-42）**：每名英雄 1 把初始武器（Lv1→Lv2 攻击力 +10）；普攻与 Q 技能 Lv1→Lv2（技能倍率 +10%，冷却/耐力/间隔/削韧/范围不变）；每名英雄独立的流脉 Lv0→Lv1→Lv2（累加 StatBonus、消耗金币/精华/训练碎片），自动解锁 1 个固定天赋，Lv2 解锁二选一天赋（A/B 可随时免费切换，同一时间只生效 1 个，不重置流脉等级）；流脉等级不可重置。所有升级扣除对应资源，不足或无下一级时不扣除任何资源并给出可读提示。
- **属性汇总与伤害公式（FR-15 / FR-16 / FR-17 / FR-18，FR-20 扩展）**：把 19 项属性（生命、攻击、防御、暴击率、暴击伤害、物理/火/冰/雷增伤、追击率、英勇、普攻/技能/终极/通用增伤、破势效率、破势强度、冷却缩减、治疗强度）由基础 + 装备/宝石/铭文/流脉/天赋/套装汇总为面板属性，叠加强攻/对抗/辅助定位增益后进入 S1–S4 的伤害、承伤、削韧、破韧虚弱与冷却路径；接入主文档 3.3 的完整伤害公式（攻击力、伤害类型增伤、通用增伤、英勇、元素增伤、暴击、防御减伤、追击、冷却缩减、破势、装等修正）。**未养成默认状态（武器 Lv1、空装备、流脉 0、技能 Lv1、无天赋）必须保持 S1/S4 现有数值不变**（普攻 100、Q 250、闪避攻击 130、Boss 虚弱 1.20/1.35、装等 1.10/0.90、50/60/45/80 等受击数值）。
- **宝箱真实奖励、分解、背包与邮件（FR-45 / FR-46 / FR-47 / FR-48 部分 / FR-38）**：S4 通关宝箱保留「每名玩家一次、各耗自己 1 把副本钥匙、按个人历史最高荣耀装等、独立生成、幂等」规则，奖励从 `ChestEquip:<N>` 占位升级为真实物品：每次 2 件随机套装装备（各自按历史最高 +2 / +4 各 50% 随机）、1 颗随机宝石（炎晶/霜晶）、金币、精华、训练碎片与概率精华碎片；装备/宝石进入背包（背包满则溢出到系统邮件，背包与邮件都满则整个开箱失败并回滚，不扣钥匙不标记已开启）；金币/精华/材料直接入档案对应字段。背包 1000 格（分页、筛选）；系统邮件可查看与领取（容量 50 封、默认不过期；领取成功附件入包并移除邮件，背包剩余格不足时提示且邮件保留不丢失；重复领取拒绝）。背包中的未装备装备（含旧版宝箱装备）可分解为合成材料 ×1（二次确认、幂等、已装备不可分解）。
- **档案 v3 与数据表增补**：档案 `schemaVersion` 升为 3（结构化装备/宝石/铭文/邮件对象、武器 ID、流脉天赋选择），v0/v1/v2 档逐级迁移（`ChestEquip:<N>` → 旧版宝箱装备，旧邮件字符串 → 旧版溢出邮件，补发初始铭文）；数据表 15 → 18 张（新增第 16 `Weapons.csv`、第 17 `Talents.csv`、第 18 `GameRules.csv`；实装 Equipment 10 行 / Sets 2 行 / Gems 2 行 / Runes 3 行 / Flows 4 行；Attributes 11 → 19 行；Skills 与 Heroes 扩列；Drops 宝箱行更新为 7 行），合计 18 表 86 行，校验规则见 3.7。
- **测试、回归与测试包**：新增 S5 单进程自动化（数据、档案迁移、属性/公式、装备/套装/宝石/铭文、升级、荣耀、宝箱、分解、背包/邮件、界面状态逻辑）与 S5 联机测试（房主 + 客户端各自档案独立养成、属性快照同步、副本内只读拒绝、回归）；复跑 S1–S4 全部既有无头与联机回归并同步表数/行数与宝箱奖励断言；提供 `-TrainGrantS5Kit` 一次性测试包，便于 PIE 快速验收（不传该参数不发放）。

### 1.2 本切片明确不做

- 不做大世界击杀掉落与自动拾取（FR-44）、大世界小怪/假人/入口的金币·精华·材料掉落地表与经济产出 → 留 S6（M3-B）。S5 的物品与货币来源仅为通关宝箱、初始铭文与 `-TrainGrantS5Kit` 测试包；副本钥匙沿用 S4 初始 5 把，测试包可再补 5 把。
- 不做装备与宝石合成（FR-39，P1）、装备强化、稀有度、随机词条类型、交易、拍卖、重铸；`SynthesisShard`（合成材料）只积累并显示，不提供消耗入口。
- 不做新英雄、新技能（E/R/T/终极技能）、技能机制或动作变化、英雄切换界面；S5 仍为 Hero01 / Hero02 两个占位英雄与 BasicAttack / QSkill / Dodge / DodgeAttack 四个技能定义，英雄取档案已选英雄；终极增伤、通用增伤等属性只做汇总与公式项（当前技能元素为物理/火/冰，雷增伤留接口与数据）。
- 不做新增副本、Boss、小怪或波次；不改变 S4 副本流程、Boss 招式、破韧/虚弱、倒地/救援/检查点/团灭/计时/退出与入场数值；S4 宝箱规则不变，仅奖励内容升级为真实物品。
- 不做治疗技能与治疗量结算（治疗强度仍只进属性、面板与接口）；不改变 S4 定位增益数值（强攻破势强度 +15%、对抗全队破势效率 +20%、辅助治疗强度 +20%）；不改变 S1 闪避与强化攻击规则（闪避成功 3 秒内仅第一次左键普攻变为闪避攻击）。
- 不做正式音频/BGM、正式美术/动画、UMG、字符串表（FR-55 仍留 M4）；界面继续为 C++ Slate 中文硬编码；除 `Esc` 打开角色界面（3.8.1）外不新增其他操作键位。
- 不做账号、云存档、专用服务器、断线重连、主机迁移；不改变 S3 联机模型、虚影代理与 AI 队友规则（AI 队友不参与养成与装备，不读取玩家装备）。
- 不把 `Content/ExtractedUI`、`Content/TrainFX` 等未确认授权资源带入可分发构建；S5 仍只用灰盒与占位体。
- 不做 4 人以上新场景、设置项扩展（键位重映射/音量/画质/灵敏度以外）、P1 设置持久化。

### 1.3 运行前提

- 系统与引擎：Windows 10/11 64 位、Unreal Engine 5.9、C++ 模块 `train`；键鼠；不要求手柄。
- 显示与语言：验收分辨率 1920×1080、16:9；1280×720 下至少可操作、文字不溢出；简体中文；界面文本保持硬编码（沿用 S2–S4 的 C++ Slate 临时界面）。
- 世界与端口：大世界沿用 `/Game/Dev/L_CombatGym`；副本沿用 `/Game/Dev/L_CombatDungeon`；独立进程房主默认端口 7777，PIE 沿用 S2–S4 的编辑器端口与「PIE 不创建 Listen Server」限制；单人副本（G）在个人大世界与 PIE 均可进入。
- 默认启动路径：沿用 S2–S4——独立进程冷启动显示启动界面，PIE / `-TrainAutoEnterPersonalWorld` 跳过启动界面直接进入个人世界。
- 档案：`schemaVersion = 3`；既有 v0/v1/v2 档自动迁移（先备份 `.bak`，失败保留原文件并给出可读提示）；PIE 槽位 0–3、`-ProfileId=`、非法名与原子保存规则沿用 S2/S3；`schemaVersion > 3` 拒绝加载且不覆盖原文件。
- 数值口径：S5 新增数值（装备/套装/宝石/铭文/武器/技能升级/流脉/天赋/掉落行/规则常量/属性默认值）全部来自 CSV 与规格显式常量；S1–S4 已确认数值在默认未养成状态下不得改变。
- 规则硬约束：默认 Headless 运行 Unreal（`UnrealEditor-Cmd.exe`、命令行自动化），不使用 unrealMCP；静默运行不抢焦点（见 `agent.md`）。

## 2. 最小内容清单

| 对象 | 数量 | S5 形态 | 通过标准 |
| --- | --- | --- | --- |
| 角色界面 | 1 套（4 页签 + 邮件视图） | `Esc` 打开、`F4` 关闭；A 属性 / B 技能 / C 装备 / D 铭文；资源栏含荣耀装等、金币、精华、钥匙、背包、邮件；副本内只读 | 四页签可切换；大世界可操作、副本内所有写操作按钮禁用并提示只读原因；与 T/P 面板互斥；鼠标释放/输入暂停沿用；1080p 不遮挡重点信息、720p 可操作不溢出 |
| 5 槽装备与词条 | 5 槽、2 套共 10 件 | 头甲/上衣/裤子/鞋子/饰品；固定基础属性与固定词条类型；词条等级 1–3 与数值按区间；武器独立不占槽 | 装备/替换/卸下可用；同套同部位基础属性与词条类型固定；词条等级与数值落在区间；空槽按 0 计入荣耀装等 |
| 套装效果 | 2 套 × 2 阈值 | 炽焰（2 件：攻击 +12；4 件：火增伤 +10%、暴击伤害 +15%）、霜誓（2 件：防御 +15；4 件：生命上限 +150、破势效率 +10%）；词条计数含宝石 | 词条达到阈值解锁并计入属性；卸下装备/卸下宝石即时回退；宝石词条计入所在装备套装 |
| 宝石 | 2 种 | 炎晶（火增伤 +5%）、霜晶（冰增伤 +5%）；每件最多 1 孔（每套 4 件有孔、鞋子无孔）；通关宝箱随机产出 | 可镶嵌/卸下；无孔或已镶嵌被拒并提示；宝石从背包移入孔位/卸回背包；追加 1 条词条并计入套装 |
| 铭文 | 3 槽、3 件 | 战纹（攻击力 +10）、守纹（防御力 +15）、悟纹（暴击率 +3%）；新档/迁移一次性发放并置于槽位 1–3；任意槽位可放任意铭文 | 可装备/卸下；同名铭文同时只能装备 1 件；满槽/满包被拒；不计入套装、不与宝石联动；只加角色属性 |
| 武器/技能/流脉/天赋 | 2 武器、2 个可升级技能、2 条流脉、6 个天赋 | 武器 Lv1–2（Lv2 攻击 +10）；普攻/Q Lv1–2（倍率 +10%）；流脉 Lv0–2；每英雄 1 个固定天赋 + 1 组二选一天赋（A/B）；消耗金币/精华/训练碎片 | 费用扣除与不足拒绝；满级拒绝；二选一仅流脉 Lv2 解锁且可切换；流脉不可重置；属性与战斗数值即时生效并落盘 |
| 属性与伤害公式 | 19 项属性、1 套公式 | 基础（生命 1000、攻击 100、其余 0）+ 装备/宝石/铭文/流脉/天赋/套装 + 定位；接入攻击力、伤害类型/通用增伤、英勇、元素增伤、暴击、防御减伤、追击、冷却缩减、破势、装等修正 | 未养成默认值下普攻 100、Q 250、闪避攻击 130、S4 Boss 数值与削韧/虚弱/装等结果全部不变；各乘区、触发次数、上限与日志可断言 |
| 荣耀装等重算 | 1 套 | 当前 = 5 槽平均向上取整（空槽按 0）；历史最高只增不减；装备/卸下/迁移后重算并落盘；旧版宝箱装备按自身荣耀装等计入 | 换装/空槽/旧版装备结果正确；历史最高不下降；副本快照取当前值、宝箱取历史最高 +2/+4 规则不变 |
| 宝箱真实奖励 | 7 行掉落 | 每次 2 件随机套装装备（各自 +2/+4）+ 1 颗随机宝石 + 金币 + 精华 + 训练碎片 + 概率精华碎片；每人一次、各自 1 把钥匙；不再产出 `ChestEquip:<N>` | 真实装备实例字段完整（定义/装等/词条/宝石孔）；金币/精华/材料入档案；背包满入邮件；邮件满整体回滚；重复/无钥匙拒绝；各玩家独立 |
| 分解 | 1 套 | 背包中未装备装备（含旧版宝箱装备）分解为合成材料 ×1；二次确认；已装备不可直接分解；重复请求不重复产出 | 确认/取消正确；材料 +1、物品移除、金币/精华/钥匙不变；存档失败回滚；重复请求拒绝 |
| 背包与邮件 | 背包 1000 格、邮件 50 封 | 背包分页（每页 10 条）与筛选（全部/装备/宝石/铭文）；系统邮件查看与领取；溢出邮件；默认永不过期 | 背包满溢出到邮件不丢失；领取成功移除邮件；背包不足提示且邮件保留；重复领取拒绝；邮件满时开箱整体回滚 |
| 数据表增补 | 18 张表、86 行 | 新增 16 `Weapons.csv`、17 `Talents.csv`、18 `GameRules.csv`；实装 Equipment 10 / Sets 2 / Gems 2 / Runes 3 / Flows 4；Attributes 19 行；Skills 与 Heroes 扩列；Drops 宝箱行 7 行 | 18 表 86 行加载与校验通过；校验规则与 3.7 一致；S2/S3/S4 回归中的表数/行数/空表/属性行数断言同步更新 |
| 档案 | schema v3 | 结构化装备/宝石/铭文/邮件对象、武器 ID、流脉天赋选择；v0/v1/v2→v3 迁移；旧占位物品与旧邮件不丢失；初始铭文补发 | 新档默认正确；迁移保留字段与物品；旧版占位可装备/分解；版本过新/损坏/保存失败按既有规则拒绝或回滚 |
| 自动化与测试包 | 1 套 + `-TrainGrantS5Kit` | S5 单进程 + S5 联机（房主 + 客户端）+ S1–S4 全量回归；测试包一次性发放 10 件装备、各 2 颗宝石、金币/精华/材料、钥匙 +5 | 全部通过并输出断言统计/日志路径；验收记录列明未验证项；普通启动不发放测试包 |

新增内容仅复用灰盒与圆柱/方块占位体，不新增正式美术、音乐、配音与关卡内容。

## 3. 最小规则与初始值

### 3.1 档案 v3 与物品模型

- `TrainProfileCurrentSchemaVersion = 3`；新档直接写 v3。字段名沿用 S2/S3 既有顶层字段（`equipment`、`bag`、`runes`、`mailbox`、`weapon`、`skills`、`flow`、`glory`、`currencies`、`materials`、`dungeonKeys`、`processedRewardIds`、`settings`、`worldProgress`、`party`），仅将 `equipment`、`bag`、`mailbox` 由字符串/空值升级为对象结构，并在 `flow` 增加 `talentChoice`。示意：

```json
{
  "schemaVersion": 3,
  "equipment": [
    { "kind": "Equipment", "instanceId": "Eq-a1b2c3d4", "definitionId": "Ember_Head", "gloryLevel": 10, "affixLevel": 2, "affixValue": 0.06, "gem": "Gem_Flame" },
    null, null, null, null
  ],
  "bag": [
    { "kind": "Equipment", "instanceId": "Eq-e5f6a7b8", "definitionId": "Frost_Chest", "gloryLevel": 12, "affixLevel": 1, "affixValue": 40, "gem": null },
    { "kind": "Gem", "instanceId": "Gem-0a1b2c3d", "definitionId": "Gem_Frost" },
    { "kind": "Rune", "instanceId": "Rune-1a2b3c4d", "definitionId": "Rune_Insight" }
  ],
  "runes": ["Rune_Attack", "Rune_Guard", null],
  "mailbox": [
    { "mailId": "Mail-0001", "subject": "宝箱奖励（背包已满）", "body": "背包已满，以下物品由系统邮件补发。", "attachments": [ { "kind": "Equipment", "instanceId": "Eq-11223344", "definitionId": "Frost_Chest", "gloryLevel": 14, "affixLevel": 2, "affixValue": 60, "gem": null } ], "createdAt": 1798261500, "expiresAt": 0 }
  ],
  "weapon": { "weaponId": "Weapon_Hero01", "level": 1 },
  "skills": [ { "skillId": "BasicAttack", "level": 1 }, { "skillId": "QSkill", "level": 1 }, { "skillId": "Dodge", "level": 1 } ],
  "flow": { "flowId": "Flow_Hero01", "level": 0, "talentChoice": "A" }
}
```

- 物品对象（`equipment` 槽位、`bag`、`mailbox.attachments` 共用）：
  - 装备：`{"kind":"Equipment","instanceId":"...","definitionId":"...","gloryLevel":N,"affixLevel":L,"affixValue":V,"gem":null|"GemId"}`。`gloryLevel` 为正整数（宝箱/测试包实例以实例值为准）；`affixLevel` 为 1–3（旧版装备为 0）；`affixValue` 为已按 3.2 计算好的最终数值（百分比为小数，如 0.06；生命上限等为整数，如 60）；`gem` 为已镶嵌宝石的 `GemId` 或 null（旧版装备恒为 null）。
  - 宝石：`{"kind":"Gem","instanceId":"...","definitionId":"Gem_Flame"|"Gem_Frost"}`，每颗占 1 个背包格。
  - 铭文：`{"kind":"Rune","instanceId":"...","definitionId":"Rune_Attack"|"Rune_Guard"|"Rune_Insight"}`，每件占 1 个背包格；已装备时槽位 `runes[i]` 只存 `RuneId` 字符串（与 v2 兼容）。
  - `instanceId` 档案内唯一（跨 equipment/bag/mailbox），生成规则 `Eq-` / `Gem-` / `Rune-` + 8 位十六进制随机串，重复则重生成；物品被分解/领取后其 ID 不复用。邮件 `mailId` 档案内唯一（`Mail-` 前缀），迁移与溢出时生成。
- 背包：`bag` 最多 1000 条（`MaxBagEntries = 1000`），只存装备/宝石/铭文；材料在 `materials`（字符串→非负整数），金币/精华在 `currencies`，副本钥匙在 `dungeonKeys`，均不占背包格。背包满时新增物品进入邮件溢出流程（3.6）。
- 默认新档（v3）：`hero={Hero01, Assault}`；`equipment=[null×5]`；`bag=[]`；`runes=["Rune_Attack","Rune_Guard","Rune_Insight"]`；`weapon={Weapon_Hero01, level 1}`；`skills=[BasicAttack 1, QSkill 1, Dodge 1]`；`flow={Flow_Hero01, level 0, talentChoice "A"}`；`dungeonKeys=5`；`currencies={0,0}`；`materials={}`；`mailbox=[]`；`glory={current 0, highest 0}`；`processedRewardIds=[]`；`settings`/`worldProgress`/`party` 沿用 S2/S3 默认。若档案已选 Hero02（含迁移档），`weapon.weaponId` 取 `Weapon_Hero02`、`flow.flowId` 取 `Flow_Hero02`。
- v2 → v3 迁移（v0/v1 先按既有规则迁到 v2 再迁 v3；先备份原文件为 `.bak`，成功后写回 v3）：
  - `equipment`：v2 中恒为 null/空字符串，迁移后全部为 null（若出现非空字符串，置 null 并记警告，不视为可用装备）。
  - `bag`：逐条转换。`ChestEquip:<N>`（N 为非负整数）→ 旧版宝箱装备对象 `{"kind":"Equipment","definitionId":"LegacyEquip","gloryLevel":N,"affixLevel":0,"affixValue":0,"gem":null}` 并生成 `instanceId`；无法解析的旧字符串 → `LegacyEquip` 且 `gloryLevel=0` 并记警告（不丢弃已获得物品）。
  - `mailbox`：逐条旧字符串转为一封系统邮件 `{"subject":"旧版宝箱奖励（溢出）","body":"S4 旧版溢出装备，已自动转换为旧版宝箱装备。","attachments":[对应的 LegacyEquip 对象],"createdAt":0,"expiresAt":0}`；`mailId` 新生成。若邮件数超过 `MailboxCapacity`（默认 50），按原顺序保留前 `MailboxCapacity` 封并记警告（多余旧邮件不进入 v3；验收夹具保证旧邮件不超过容量）。
  - `runes`：字符串/null 保持 3 槽；执行「初始铭文补发」：若 `runes` 与 `bag` 中都不存在某件初始铭文（`Rune_Attack`/`Rune_Guard`/`Rune_Insight`），则补发 1 件：优先放入空铭文槽（槽 1→2→3 顺序），无空槽则放入背包（若背包满则跳过并记警告，下次加载重试）；以 `processedRewardIds` 含 `InitRunes:S5` 记录整体补发完成（3 件均已存在或已放入后写入）。
  - `weapon`：`weaponId` 为空时按已选英雄填 `Weapon_Hero01`/`Weapon_Hero02`；`level` 裁剪到 `[1, Weapons.MaxLevel]`（非法/缺失时取 1 并记警告）；保留原 `level` 不重置。
  - `skills`：保留已有条目与等级；缺失的 `BasicAttack`/`QSkill`/`Dodge` 补 1 级；等级裁剪到 `[1, Skills.MaxLevel]`；未知 SkillId 丢弃并记警告。
  - `flow`：`flowId` 为空时按已选英雄填 `Flow_Hero01`/`Flow_Hero02`；`level` 裁剪到 `[0, 该流脉最大 Level]`；`talentChoice` 缺失/非法时默认 `"A"`。
  - `glory`：按 3.6 重算当前值；`highest = max(旧 highest, 当前)`（只增不减）。兼容保留 S4 测试夹具写入的较高 `highest`。
  - 其他字段（`currencies`/`materials`/`dungeonKeys`/`processedRewardIds`/`settings`/`worldProgress`/`party`）按 v2 原值保留。
- 旧版宝箱装备（`definitionId = "LegacyEquip"`）：不在 Equipment.csv 中；无套装、无基础属性、无词条、无宝石孔（不可镶嵌）；可装备/卸下、按自身 `gloryLevel` 计入当前荣耀装等，可分解为合成材料 ×1；界面显示 `旧版宝箱装备（荣耀装等 N）`。新宝箱奖励不再产出旧版装备。
- 保存与回滚：每次养成/分解/领取/开箱操作前备份 `FTrainProfileData`，原子保存失败则回滚内存状态并提示「存档失败：…」；不改变既有 `.bak`/`.tmp`/`.corrupt.<UTC>` 轮换规则。
- 测试包开关（`-TrainGrantS5Kit`，仅命令行参数存在时生效）：本机档案加载完成、进入世界后若 `processedRewardIds` 不含 `S5Kit:1`，一次性发放：10 件装备（5 件炽焰 + 5 件霜誓，全部 `gloryLevel=10`、词条等级 2（中档值，如 0.06/60）、`gem=null`）、宝石各 2 颗（`Gem_Flame`×2、`Gem_Frost`×2）、`Gold += 500`、`Essence += 100`、`Materials[TrainingShard] += 10`、`Materials[EssenceShard] += 3`、`DungeonKeys += 5`；物品入包/溢出邮件规则同 3.6；发放成功后写入 `S5Kit:1` 并保存。S1–S4 回归脚本不传该开关。

### 3.2 装备、词条与套装

- 5 个装备槽顺序固定为 `Head`（头甲）、`Chest`（上衣）、`Legs`（裤子）、`Feet`（鞋子）、`Accessory`（饰品）；`Equipment.csv` 的 `Slot` 取值必须是这 5 个键。武器独立（见 3.4），不占槽。
- `Equipment.csv` 实装 10 行（`GloryLevel` 为基础参考荣耀装等，填 10；宝箱与测试包实例的荣耀装等以实例值为准；`BaseStats` 为 `属性:数值;…` 文本，百分比属性用小数；`AffixType` 为固定词条类型；`AffixValueMin/Max` 为词条数值区间；`GemSockets` 为 0/1）：

| EquipmentId | 套装 | 部位 | 基础属性（BaseStats） | 固定词条类型 | 词条等级 | 词条数值 | 宝石孔 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Ember_Head | Set_Flame 炽焰 | Head 头甲 | Attack:8;MaxHealth:60 | FireBonus 火增伤 | 1–3 | 0.04–0.08（Lv1 4% / Lv2 6% / Lv3 8%） | 1 |
| Ember_Chest | Set_Flame 炽焰 | Chest 上衣 | Attack:10;MaxHealth:80 | CritRate 暴击率 | 1–3 | 0.02–0.06（2% / 4% / 6%） | 1 |
| Ember_Legs | Set_Flame 炽焰 | Legs 裤子 | Attack:8;Defense:6 | SkillDamageBonus 技能增伤 | 1–3 | 0.03–0.07（3% / 5% / 7%） | 1 |
| Ember_Boots | Set_Flame 炽焰 | Feet 鞋子 | Defense:8;MaxHealth:50 | FollowUpRate 追击率 | 1–3 | 0.02–0.06（2% / 4% / 6%） | 0 |
| Ember_Accessory | Set_Flame 炽焰 | Accessory 饰品 | Attack:12;CritDamage:0.10 | Valor 英勇 | 1–3 | 0.02–0.06（2% / 4% / 6%） | 1 |
| Frost_Head | Set_Frost 霜誓 | Head 头甲 | Defense:10;MaxHealth:80 | IceBonus 冰增伤 | 1–3 | 0.04–0.08（4% / 6% / 8%） | 1 |
| Frost_Chest | Set_Frost 霜誓 | Chest 上衣 | Defense:12;MaxHealth:100 | MaxHealth 生命上限 | 1–3 | 40–80（40 / 60 / 80） | 1 |
| Frost_Legs | Set_Frost 霜誓 | Legs 裤子 | Defense:10;MaxHealth:80 | CooldownReduction 冷却缩减 | 1–3 | 0.02–0.06（2% / 4% / 6%） | 1 |
| Frost_Boots | Set_Frost 霜誓 | Feet 鞋子 | Defense:8;Attack:4 | BreakEfficiency 破势效率 | 1–3 | 0.02–0.06（2% / 4% / 6%） | 0 |
| Frost_Accessory | Set_Frost 霜誓 | Accessory 饰品 | MaxHealth:100;Defense:8 | BasicAttackBonus 普攻增伤 | 1–3 | 0.03–0.07（3% / 5% / 7%） | 1 |

- 实例生成（宝箱、测试包与后续掉落共用）：`definitionId` 选行后生成 `instanceId`；`gloryLevel` 由来源决定（宝箱 = 开箱时个人历史最高 +2 或 +4，各 50%；测试包 = 10）；`affixLevel` 在 `[AffixLevelMin, AffixLevelMax]` 内等概率取整数；`affixValue = AffixValueMin + (AffixValueMax − AffixValueMin) × (affixLevel − AffixLevelMin) ÷ (AffixLevelMax − AffixLevelMin)`（当区间为 0 时取 Min）；最终值四舍五入到 4 位小数（整数属性取整）。`gem=null`。
- 装备/替换/卸下：从背包装备到对应部位槽位（槽位由 `definitionId` 的 Slot 决定，不可穿到其他槽）；若该槽已有装备，先从背包移除新装备并放入槽位，再把旧装备放回背包（顺序保证满包时不产生净增溢出；背包只有新装备被移除后才有空位）；卸下要求背包有空位，否则拒绝并提示「背包已满，无法卸下装备」；任何装备/卸下后立即按 3.5 重算属性与荣耀装等并保存/上报。
- 词条固定：同一 `definitionId` 的基础属性与词条类型永远不变，只有词条等级与数值在区间内浮动；不生成其他词条类型；不出现稀有度字段。
- 套装效果（`Sets.csv` 2 行；`Threshold2`/`Threshold4` 为词条数阈值，`Effect2`/`Effect4` 为 `属性:数值;…`）：

| SetId | 名称 | PieceCount | 2 件阈值 → 效果 | 4 件阈值 → 效果 | 说明 |
| --- | --- | --- | --- | --- | --- |
| Set_Flame | 炽焰 | 5 | 2 → Attack:12 | 4 → FireBonus:0.10;CritDamage:0.15 | 攻击流派：火增伤与暴击伤害 |
| Set_Frost | 霜誓 | 5 | 2 → Defense:15 | 4 → MaxHealth:150;BreakEfficiency:0.10 | 生存流派：生命、防御与破势效率 |

- 套装词条计数：对每个 `SetId`，`计数 = 已穿戴 5 槽中属于该套装的装备件数 + 这些装备上已镶嵌宝石的数量`（每件装备 1 条固定词条；每颗已镶嵌宝石为所在装备追加 1 条词条；旧版装备无套装不计入）。达到 `Threshold2`/`Threshold4` 即解锁对应 `Effect` 并计入属性；多个阈值可同时解锁；宝石词条类型不影响计数归属（归所在装备的套装）；卸下装备、卸下宝石、分解、替换后即时重新计数并生效/失效。未穿戴装备（背包中）不计入。

### 3.3 宝石与铭文

- 宝石（`Gems.csv` 2 行；`Source` 填 `Chest`）：`Gem_Flame`「炎晶」`FireBonus` 0.05（火增伤 +5%）；`Gem_Frost`「霜晶」`IceBonus` 0.05（冰增伤 +5%）。两种均可从通关宝箱获得（`Drops` 的 `Chest_S4_Gem` 行 `ItemId=SetGem` 在两者中等概率随机）。
- 宝石规则：每件装备最多 1 个镶嵌孔（`GemSockets=0` 不可镶嵌）；镶嵌时从背包取 1 颗宝石放入孔位（`equipment.gem = GemId`，背包移除该宝石对象，不占背包格）；已镶嵌的装备再镶嵌被拒并提示「该装备已镶嵌宝石，请先卸下」；无孔装备提示「该装备没有宝石孔，无法镶嵌」；卸下宝石把宝石以新 `instanceId` 放回背包并清空孔位，背包已满时拒绝并提示「背包已满，无法卸下宝石」；旧版装备无孔。宝石追加的 1 条词条（`AffixType`/`AffixValue`）计入属性，并让所在装备的套装词条计数 +1；不改变装备原有固定词条。宝石不改变装备荣耀装等。
- 铭文（`Runes.csv` 3 行；`SlotType` 均为 `Any`）：`Rune_Attack`「战纹」Attack 10；`Rune_Guard`「守纹」Defense 15；`Rune_Insight`「悟纹」CritRate 0.03。3 个铭文槽（`runes[0..2]`）可为 null 或 `RuneId`。
- 铭文规则：任意槽位可放任意铭文（`SlotType=Any`）；从背包装备铭文到空槽，满槽时拒绝并提示「铭文槽已满，请先卸下」；同一 `RuneId` 同时只能装备 1 件，重复提示「同名铭文已装备」；卸下要求背包有空位，否则提示「背包已满，无法卸下铭文」；铭文只把 `Stat/Value` 计入角色属性，不计入套装词条、不占装备槽、不与宝石孔联动、不受装备替换影响；初始 3 件铭文（新档与迁移补发）为 `Rune_Attack`/`Rune_Guard`/`Rune_Insight`，S5 不新增铭文掉落来源。

### 3.4 武器、技能、流脉与天赋

- 武器（`Weapons.csv`，第 16 张表；列 `WeaponId,HeroId,DisplayName,MaxLevel,AttackBonusPerLevel,UpgradeGoldCost,UpgradeEssenceCost,Description`）：2 行——`Weapon_Hero01`（Hero01、「试炼短剑」、MaxLevel 2、AttackBonusPerLevel 10、金币 100、精华 10）、`Weapon_Hero02`（Hero02、「霜纹法杖」、MaxLevel 2、AttackBonusPerLevel 10、金币 100、精华 10）。`Heroes.csv` 的 `StartingWeaponId` 填对应 `WeaponId`（Hero01 → Weapon_Hero01，Hero02 → Weapon_Hero02）。档案 `weapon={weaponId, level}` 默认取英雄初始武器、Lv1。最终攻击力中武器贡献 = `(level − 1) × AttackBonusPerLevel`（Lv1 为 +0，保证默认攻击力 100 不变；Lv2 为 +10）。升级消耗表内 `UpgradeGoldCost`/`UpgradeEssenceCost`（Lv1→Lv2 即 100 金币 + 10 精华）；满级或资源不足拒绝且不扣除；升级只增加面板攻击力，不改变技能或动作。
- 技能升级（`Skills.csv` 扩列 `Element,MaxLevel,LevelDamageBonus,UpgradeGoldCost,UpgradeEssenceCost,UpgradeMaterialId,UpgradeMaterialCount`）：`BasicAttack`（Physical、MaxLevel 2、LevelDamageBonus 0.10、金币 60、精华 0、无材料）、`QSkill`（Fire、MaxLevel 2、0.10、金币 100、精华 10、无材料）、`Dodge`（Element 空、MaxLevel 1 不可升级）、`DodgeAttack`（Ice、MaxLevel 1 被动状态不可升级；倍率 130%、持续 3 秒规则沿用 S1）。技能等级存于档案 `skills`（按 skillId，当前两英雄共用技能 ID，不按英雄拆分）；技能倍率 = `Skills.Damage ÷ 100 × (1 + (level − 1) × LevelDamageBonus)`（普攻 Lv2：100% → 110%；Q Lv2：250% → 275%；闪避攻击不可升级）。升级只改变倍率（伤害），不改变冷却、耐力消耗、攻击间隔、持续时间、范围与削韧；升级扣除对应金币/精华/材料，不足或满级拒绝且不扣除。
- 流脉（`Flows.csv` 4 行；列沿用 `FlowId,HeroId,Level,GoldCost,EssenceCost,MaterialId,MaterialCount,UnlockNodeId,StatBonus,Description`）：`Heroes.csv.FlowId` 填 `Flow_Hero01`/`Flow_Hero02`。每名英雄 2 级，`StatBonus` 为达到该级时新增的加成（最终累加 1..当前等级）；消耗为升到该级所需：

| FlowId | HeroId | Level | GoldCost | EssenceCost | MaterialId×Count | UnlockNodeId | StatBonus |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Flow_Hero01 | Hero01 | 1 | 100 | 10 | TrainingShard ×2 | Talent_Hero01_Fixed | Attack:5 |
| Flow_Hero01 | Hero01 | 2 | 150 | 20 | TrainingShard ×3 | Talent_Hero01_ChoiceA | MaxHealth:100 |
| Flow_Hero02 | Hero02 | 1 | 100 | 10 | TrainingShard ×2 | Talent_Hero02_Fixed | Attack:5 |
| Flow_Hero02 | Hero02 | 2 | 150 | 20 | TrainingShard ×3 | Talent_Hero02_ChoiceA | MaxHealth:100 |

- 流脉升级：当前等级 L → L+1 需存在 `FlowId=当前英雄流脉, Level=L+1` 的行；校验 `currencies.Gold ≥ GoldCost`、`currencies.Essence ≥ EssenceCost`、`materials[MaterialId] ≥ MaterialCount`，全部满足才同时扣除并 `level += 1`，否则不扣除任何资源并提示（如「材料不足：训练碎片 1/2」「金币不足（需要 100，当前 40）」）；无下一级提示「已达最高等级」；已升等级不可重置；跨英雄独立（当前英雄取档案 `hero.selectedHeroId`，其流脉为 `heroes.FlowId`）。Lv1 自动解锁固定天赋；Lv2 自动解锁二选一天赋组（默认选 A）。
- 天赋（`Talents.csv`，第 17 张表；列 `TalentId,HeroId,FlowId,UnlockLevel,ChoiceGroup,DisplayName,Stat,Value,Description`）：6 行；`ChoiceGroup` 为空表示固定天赋（自动生效），非空表示二选一组（同组恰好 2 行，同一 `HeroId/FlowId/UnlockLevel`，`A`/`B` 各 1）：

| TalentId | HeroId | FlowId | UnlockLevel | ChoiceGroup | 名称 | 属性:数值 | 效果 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Talent_Hero01_Fixed | Hero01 | Flow_Hero01 | 1 | 空 | 铁心 | Valor:0.03 | 英勇 +3%（自动） |
| Talent_Hero01_ChoiceA | Hero01 | Flow_Hero01 | 2 | Choice1 | 锐意 | CritRate:0.05 | 暴击率 +5%（二选一 A） |
| Talent_Hero01_ChoiceB | Hero01 | Flow_Hero01 | 2 | Choice1 | 破锋 | BreakPower:0.05 | 破势强度 +5%（二选一 B） |
| Talent_Hero02_Fixed | Hero02 | Flow_Hero02 | 1 | 空 | 守夜 | MaxHealth:80 | 生命上限 +80（自动） |
| Talent_Hero02_ChoiceA | Hero02 | Flow_Hero02 | 2 | Choice1 | 寒霜共鸣 | IceBonus:0.08 | 冰增伤 +8%（二选一 A） |
| Talent_Hero02_ChoiceB | Hero02 | Flow_Hero02 | 2 | Choice1 | 技精 | SkillDamageBonus:0.05 | 技能增伤 +5%（二选一 B） |

- 二选一天赋切换：仅当当前英雄流脉等级 ≥2 且对应组已解锁时允许；`flow.talentChoice` 取值 `"A"`/`"B"`（默认 `"A"`），切换免费、即时生效、不改变流脉等级、不视为重置；同一时间只应用所选 1 个天赋，另一项不生效；以 `UnlockNodeId` 所在组为准；切换仅在角色界面（大世界）执行，副本内只读。固定天赋无条件（达到 UnlockLevel）生效，不参与切换。

### 3.5 属性汇总与伤害公式

- `Attributes.csv` 实装 19 行（删除旧 `ElementBonus` 行，拆为 4 个元素增伤；新增 `MaxHealth` 与 4 个伤害类型/通用增伤行；`DefaultValue` 为默认基准，百分比属性用小数）：

| AttributeId | 显示名 | DefaultValue | 类型 | 说明 |
| --- | --- | --- | --- | --- |
| MaxHealth | 生命值 | 1000 | 整数 | 生命上限；英雄表 MaxHealth 同为 1000；存活时当前生命随上限增量同步（不低于 1、不超过新上限），倒地/阵亡不改当前生命 |
| Attack | 攻击力 | 100 | 整数 | 基础 100 + 武器等级加成 + 装备/流脉/天赋/套装加成 |
| Defense | 防御力 | 0 | 整数 | 玩家承伤减伤率 = Defense ÷ (Defense + DefenseCurveK=500)；敌人无防御 |
| CritRate | 暴击率 | 0 | 百分比 | 上限 MaxCritRate=1.0；每次直接命中独立判定 |
| CritDamage | 暴击伤害 | 0 | 百分比 | 暴击乘区 = 1 + 暴击伤害 |
| PhysicalBonus | 物理增伤 | 0 | 百分比 | BasicAttack/闪避攻击所用元素增伤 |
| FireBonus | 火增伤 | 0 | 百分比 | QSkill 所用元素增伤 |
| IceBonus | 冰增伤 | 0 | 百分比 | DodgeAttack 所用元素增伤 |
| LightningBonus | 雷增伤 | 0 | 百分比 | 预留（S5 无雷系技能） |
| FollowUpRate | 追击率 | 0 | 百分比 | 上限 1.0；普攻类型命中时判定 |
| Valor | 英勇 | 0 | 百分比 | 进入基础输出第一括号 |
| BasicAttackBonus | 普攻增伤 | 0 | 百分比 | 普通攻击类型技能（含闪避攻击/强化攻击） |
| SkillDamageBonus | 技能增伤 | 0 | 百分比 | 主动技能（QSkill） |
| UltimateDamageBonus | 终极增伤 | 0 | 百分比 | 预留（S5 无终极技能） |
| AllDamageBonus | 通用增伤 | 0 | 百分比 | 全部伤害类型通用增伤 |
| BreakEfficiency | 破势效率 | 0 | 百分比 | 与对抗定位 +0.20 相加后进入削韧乘数 |
| BreakPower | 破势强度 | 0 | 百分比 | 与强攻定位 +0.15 相加后进入 Boss 虚弱承伤乘区 |
| CooldownReduction | 冷却缩减 | 0 | 百分比 | 上限 MaxCooldownReduction=0.5 |
| HealingPower | 治疗强度 | 0 | 百分比 | 与辅助定位 +0.20 相加；S5 无治疗技能，仅面板/接口 |

- 汇总公式：`面板属性(键) = 基础值 + Σ(已穿戴装备 BaseStats + 装备固定词条 + 已镶嵌宝石词条 + 已穿戴装备对应套装已解锁 Effect + 已装备铭文 + 流脉 Lv1..当前等级 StatBonus 累加 + 已解锁固定天赋 + 二选一选中天赋)`；基础值 = `Attributes.DefaultValue`（MaxHealth 取英雄表 1000；Attack 基准 100；其余 0），Attack 另加 `(weapon.level − 1) × AttackBonusPerLevel`；旧版宝箱装备贡献 0；百分比与整数属性直接按数值相加（均为小数或整数），MaxHealth/Attack/Defense 等整数属性取整。定位增益不并入面板加成，在战斗结算时叠加：强攻 = 自身破势强度 +0.15；对抗 = 队伍（含 AI 队友与自身）破势效率 +0.20 且副本内优先吸引 Boss 仇恨（沿用 S4 3.6）；辅助 = 自身治疗强度 +0.20。
- 属性生效与同步：任何装备/宝石/铭文/升级/天赋/套装变化后立即重算并通过聚合 GE 应用到玩家 ASC（不直接散写属性；沿用架构方案 v0.2 的装备/铭文组件职责），同时更新复制快照（生命上限变化按上表处理当前生命）；HUD/角色界面/伤害结算读取权威快照，不在 UI 内自行计算。个人世界中本机即权威；房主世界中由房主端以客户端上报的养成摘要快照（3.9）结算该客户端战斗数值并复制展示结果，客户端本机档案仍由客户端自己写入（沿用 S4 宝箱路径）。
- 伤害公式（主文档 v0.4 3.3，S5 接入；全部在服务器/权威端以浮点结算，日志与显示四舍五入取整）：

```
技能倍率 = Skills.Damage ÷ 100 × (1 + (技能等级 − 1) × LevelDamageBonus)
基础输出 = 技能倍率 × 攻击力
          × (1 + 伤害类型增伤 + 通用伤害增加 + 英勇)
          × (1 + 该元素增伤)
最终伤害 = 基础输出 × 暴击乘区 × 防御减伤乘区 × 破韧虚弱乘区 × 装等修正乘区
```

  - 伤害类型增伤：`BasicAttack` 与 `DodgeAttack`（含闪避攻击状态下的强化攻击）取 `BasicAttackBonus`；`QSkill` 取 `SkillDamageBonus`；预留 `UltimateDamageBonus`（S5 无终极技能）；`AllDamageBonus` 对全部类型相加；`Valor` 相加；第一括号 = `1 + 对应伤害类型增伤 + AllDamageBonus + Valor`。
  - 元素增伤：`BasicAttack` 为物理（取 `PhysicalBonus`）；`QSkill` 为火（取 `FireBonus`）；`DodgeAttack`（含闪避攻击状态下的强化攻击）为冰（取 `IceBonus`）；无元素克制、无抗性概念，元素只用于伤害分类、增伤取值与表现；`LightningBonus` 仅预留（S5 无雷系技能）。
  - 暴击：每次直接伤害事件（普攻、闪避攻击、Q、追击按下方追击规则除外）以 `CritRate`（裁剪到 `[0, MaxCritRate]`）独立判定一次；暴击乘区 = `1 + CritDamage`，未暴击 = `1.0`；暴击只作为独立乘区，不并入第一括号。
  - 防御减伤：仅承伤方为玩家时应用，`减伤率 = clamp(Defense ÷ (Defense + DefenseCurveK), 0, 1)`，乘区 = `1 − 减伤率`；`Defense=0` 时乘区为 1；敌人（小怪/Boss）无防御，乘区 1.0。
  - 破韧与虚弱：`实际削韧 = BossSkills/Skills.ToughnessDamage（基础削韧） × (1 + 面板破势效率 + 0.20（若队伍存在存活对抗定位）)`；Boss 虚弱时每个攻击者的虚弱乘区 = `1 + Boss.BreakDamageBonus(0.20) + 面板破势强度 + 0.15（若攻击者为强攻定位）`；AI 队友无养成属性与定位，取 S4 既有 1.20；破韧打断/虚弱无动作/韧性回满/不回血沿用 S4 3.5/3.6；面板破势属性为 0 且定位同 S4 时结果与 S4 完全一致。
  - 装等修正：仅对 Boss，沿用 S4 3.8（`diff = 进本当前荣耀装等快照 − RequiredGlory`；玩家对 Boss `clamp(1 + 0.01×diff, 0.80, 1.20)`；Boss 对玩家 `clamp(1 − 0.01×diff, 0.80, 1.20)`；小怪不受影响）；AI 乘区 1.0。
  - 追击：`BasicAttack` 与 `DodgeAttack`（含强化攻击）命中并结算伤害后，以 `FollowUpRate`（裁剪到 `[0,1]`）判定一次；命中则追加一次普通攻击类型伤害，数值等于本次触发命中的最终伤害（不重新判定暴击、不额外削韧、不再触发追击）；`QSkill` 不触发；追击计入伤害累计、Boss 仇恨与事件日志（`追击 命中 -N`）与伤害数字；同一次命中最多追加 1 次，不递归；无独立动画。
  - 冷却缩减：`实际冷却 = 基础冷却 × (1 − min(CooldownReduction, MaxCooldownReduction=0.5))`；S5 中 Q 冷却 6.0s 受其影响并同步 HUD/日志；其余技能无冷却。冷却缩减不改变耐力消耗。
  - 治疗强度：预留公式 `治疗量 = 基础治疗量 × (1 + 面板治疗强度 + 0.20（若为辅助定位）)`；S5 无治疗技能，仅 `GetHealingPower` 断言与面板显示；复活回血（100%）与宝箱/治疗无关。
  - 取整：权威端以浮点结算；日志与飘字使用 `RoundToInt` 四舍五入（与 S4 一致，例：100 × 1.35 × 1.10 = 148.5 → 显示 149，与 S4 当前实现/测试一致）；新增日志字段见 3.9。
  - 回归保证：默认未养成状态（武器 Lv1、空装备、流脉 0、技能 Lv1、无天赋、定位同 S4）下：攻击力 100、所有增伤/暴击/追击/破势属性为 0、防御 0、冷却缩减 0 → 普攻 100、Q 250（冷却 6.0s）、闪避攻击 130、Boss 虚弱承伤 1.20/1.35、装等修正 1.10/0.90、玩家受击 50/60/45/80 与 Boss 招式数值不变；削韧 10/15/20 与 S4 相同。S1–S4 断言除 3.7 列明的档案/宝箱/表数适配外不得改动。

### 3.6 荣耀装等、宝箱奖励、分解、背包与邮件

- 荣耀装等重算：`当前 = ceil(Σ(5 个已穿戴装备槽的 gloryLevel，空槽按 0) ÷ 5)`；`历史最高 = max(旧值, 当前)`（只增不减）；在档案加载/迁移完成、每次装备/替换/卸下成功后立即重算并保存；分解不改变已穿戴装备故不影响当前值；旧版宝箱装备按自身 `gloryLevel` 计入。当前值用于 S4 副本入口显示、进本快照与 Boss 修正；历史最高只用于通关宝箱奖励基准；两者均按玩家保存在各自档案。
- 宝箱奖励（沿用 S4 3.8 的开启规则：Boss 2 死亡生成 1 个共享宝箱，每名真人玩家一次、各消耗自己 1 把 `DungeonKeys`、无钥匙不能开、重复开被拒、各玩家奖励独立、存档失败回滚）：`Drops.csv` 中 `SourceType=Chest` 且 `SourceId=Dungeon_S4` 的 7 行按行独立判定 `DropChance`（`FMath::FRand() <= DropChance`），命中后数量在 `[MinCount, MaxCount]` 内等概率取整数；行顺序固定按 CSV 行序逐行处理。7 行如下（`Weight` 均为 1，保留不参与 S5 抽取）：

| DropId | ItemType | ItemId | MinCount | MaxCount | DropChance | 说明 |
| --- | --- | --- | --- | --- | --- | --- |
| Chest_S4_Equip1 | Equipment | SetEquip | 1 | 1 | 1.0 | 第 1 件随机套装装备 |
| Chest_S4_Equip2 | Equipment | SetEquip | 1 | 1 | 1.0 | 第 2 件随机套装装备 |
| Chest_S4_Gem | Gem | SetGem | 1 | 1 | 1.0 | 随机 1 颗宝石（炎晶/霜晶等概率） |
| Chest_S4_Gold | Currency | Gold | 80 | 120 | 1.0 | 金币入 `currencies.gold` |
| Chest_S4_Essence | Currency | Essence | 10 | 20 | 1.0 | 精华入 `currencies.essence` |
| Chest_S4_MatA | Material | TrainingShard | 1 | 2 | 1.0 | 训练碎片入 `materials` |
| Chest_S4_MatB | Material | EssenceShard | 1 | 1 | 0.5 | 精华碎片入 `materials` |

  - 特殊 ItemId：`SetEquip` → 从 `Equipment.csv` 全部 10 行中等概率随机 1 个 `definitionId`（每件生成独立实例，允许重复）；`SetGem` → 在 `Gem_Flame`/`Gem_Frost` 中等概率随机 1 个。装备实例的 `gloryLevel = 开箱时该玩家档案的 glory.highest + (2 或 4，各 50%)`（每件独立随机，先按开箱开始时保存的最高值固定本次基准，不因同一次开箱中装备入包而中途变化）；词条按 3.2 生成；`gem=null`。
  - 入包顺序与溢出：按行序处理装备/宝石类物品；每件物品若 `bag.Num() < 1000` 直接入包，否则加入本次溢出列表。全部行处理完后，若溢出列表非空：若当前 `mailbox.Num() < MailboxCapacity`，生成 1 封系统邮件（`subject="宝箱奖励（背包已满）"`、`body="背包已满，以下物品由系统邮件补发。"`、`attachments=溢出列表`、`createdAt=当前 UTC 秒`、`expiresAt` 按过期规则计算）追加到 `mailbox`；若 `mailbox.Num() >= MailboxCapacity`，整个开箱失败并回滚（不扣钥匙、不写 `processedRewardIds`、不发放任何金币/精华/材料/物品），提示「背包与邮件均已满，无法领取宝箱奖励」。金币/精华/材料不入背包，不受背包/邮件容量影响。
  - 幂等与结果提示：沿用 S4 的 `RewardId = "<DungeonId>:Chest:<ProfileId>:Chest1"` 写入 `processedRewardIds`；重复开箱提示「本次宝箱已开启」；无钥匙提示「没有副本钥匙，无法开启宝箱」；成功提示逐条列出获得的装备（含定义名与荣耀装等）、宝石、金币、精华、材料；发生溢出时附「背包已满，N 件物品已发送到邮件」；存档/数据表失败提示「存档失败：…」并回滚。`ChestEquip:<N>` 不再生成。
  - 客户端与房主：沿用 S4 路径——服务器（房主）记录已开启状态并广播；开箱玩家本机对自己的本地档案执行奖励生成与保存并回报结果；不读写其他玩家档案。
- 分解（FR-38）：仅 `bag` 中的装备对象（`kind="Equipment"`，含旧版宝箱装备）可分解；已穿戴装备不显示/不允许分解（提示「已装备物品需先卸下」）；宝石与铭文不可分解。分解需二次确认（见 3.8.4/3.8.6）；确认后移除该物品并向 `materials["SynthesisShard"] += 1`（每次 1 个，与荣耀装等/套装无关）；不改变 `currencies`、`dungeonKeys` 与已穿戴装备；存档失败回滚；重复请求（`instanceId` 已不在背包）拒绝并提示「装备不存在或已分解」，不重复产出。
- 背包（FR-46）：`bag` 容量 1000（`MaxBagEntries`），只含装备/宝石/铭文对象；界面按筛选（全部/装备/宝石/铭文）与分页（每页 10 条）浏览；材料、金币、精华、副本钥匙不在背包列表显示，在资源栏或属性/邮件界面体现。新物品满包时走邮件溢出（宝箱见上；测试包发放同规则，若邮件满则跳过该物品并记警告且不写完成标记）。装备/卸下/镶嵌/卸下宝石/铭文装备/卸下/邮件领取均按各自规则检查背包空间。
- 邮件（FR-47）：仅系统邮件；`mailbox` 为邮件对象数组（`mailId, subject, body, attachments[], createdAt, expiresAt`）；容量 `MailboxCapacity`（`GameRules`，默认 50 封）；`MailExpireDays`（默认 0 = 不过期；大于 0 时新建邮件 `expiresAt = createdAt + 天数 × 86400`，`expiresAt > 0` 且已过期的邮件在加载/打开邮件界面/领取时自动移除且不可领取，附件随之失效并记日志；`expiresAt = 0` 的邮件永不过期，旧版迁移邮件即为 0）。领取：逐封「领取」——若附件中装备/宝石/铭文数量 ≤ 背包剩余格数，则全部移入背包并移除该邮件、保存并提示「已领取 N 件物品」；否则不改变任何状态并提示「背包已满，无法领取，请先清理背包」（邮件与附件保留不丢失）；邮件不存在或已被领取时提示「邮件已领取或不存在」且不重复发奖；领取不扣除任何资源，不改变金币/精华/材料（S5 邮件附件只含物品对象）。溢出邮件只在宝箱/测试包溢出时生成；旧版 v2 邮件按 3.1 迁移为旧版宝箱奖励邮件。邮件入口在角色界面右上「邮件（N）」（N = 当前邮件封数），打开为角色界面内的邮件视图，可「返回角色」，`F4` 关闭整个角色界面。

### 3.7 数据表增补与校验

- 表总数 15 → 18，行数 40 → 86：新增第 16 `Weapons.csv`（2 行）、第 17 `Talents.csv`（6 行）、第 18 `GameRules.csv`（5 行）；实装 `Equipment.csv`（10 行）、`Sets.csv`（2 行）、`Gems.csv`（2 行）、`Runes.csv`（3 行）、`Flows.csv`（4 行）；`Attributes.csv` 11 → 19 行；`Skills.csv` 与 `Heroes.csv` 扩列并填值；`Drops.csv` 宝箱行 3 → 7 行。CSV 仍位于 `Content/Data/Tables/`，UTF-8（兼容 BOM），为唯一数据源；运行时由 `UTrainGameData` 加载并校验（未知/缺表、缺列、缺必需行、重复 ID、非法数值、非法引用、非法枚举、非法区间 → `[TrainData] 数据表校验失败：<表名> <可读原因>`，启动界面/日志显示可读错误且不进入世界；非必需可选行缺失按警告跳过）。行数汇总：Heroes 2、Skills 4、Attributes 19、Roles 3、Enemies 5、Bosses 2、BossSkills 6、Dungeons 1、Equipment 10、Sets 2、Gems 2、Runes 3、Drops 7、Flows 4、Companions 3、Weapons 2、Talents 6、GameRules 5，合计 18 表 86 行。
- `Attributes.csv`（19 行，列不变）：必需行为 3.5 表中 19 个 `AttributeId`；`DefaultValue/Min/Max` 为数值且 `Min ≤ DefaultValue ≤ Max`（`MaxHealth` 1000、Attack 100 等按 3.5；`CritRate`/`FollowUpRate`/`MaxCooldownReduction` 等上限按表）；`ElementBonus` 行删除；数据表中引用的任意属性键（`Equipment.BaseStats`/`AffixType`、`Sets.Effect2/4`、`Gems.AffixType`、`Runes.Stat`、`Talents.Stat`、`Flows.StatBonus`）必须存在于 `Attributes.csv`，否则加载失败并指明表与键名。
- `Equipment.csv`（10 行）：必需行见 3.2 表；`SetId` 必须存在于 `Sets.csv`；`Slot` ∈ `{Head,Chest,Legs,Feet,Accessory}` 且同一 `(SetId, Slot)` 只出现 1 次；`GloryLevel > 0`；`BaseStats` 必须能解析为 `属性:数值(;属性:数值)*` 且属性存在、数值合法（整数或百分比，允许负值但需在属性 Min/Max 内）；`AffixType` 必须存在且非空；`AffixLevelMin ≥ 1`、`AffixLevelMax ≥ AffixLevelMin`（当前 1–3）；`AffixValueMin ≤ AffixValueMax` 且 `AffixValueMin ≥ 0`；`GemSockets ∈ {0,1}`；每个 `Sets.csv` 行的 `PieceCount` 必须等于该套装备行数，且 5 个部位各恰好 1 件。
- `Sets.csv`（2 行，必需行 `Set_Flame`、`Set_Frost`）：`PieceCount ≥ 2` 且等于该套装备行数；`Threshold2 ≥ 1`、`Threshold4 ≥ Threshold2`、`Threshold4 ≤ PieceCount`；`Effect2`/`Effect4` 为可解析的 `属性:数值` 文本且属性存在；名称/描述非空；无重复阈值。
- `Gems.csv`（2 行，必需行 `Gem_Flame`、`Gem_Frost`）：`AffixType` 存在；`AffixValue ≠ 0`；`Source` 非空（`Chest`）。`Runes.csv`（3 行，必需行 `Rune_Attack`、`Rune_Guard`、`Rune_Insight`）：`Stat` 存在；`Value ≠ 0`；`SlotType ∈ {Any,Slot1,Slot2,Slot3}`（S5 数据均为 `Any`）。
- `Skills.csv` 扩列：`Element ∈ {Physical,Fire,Ice,Lightning}`（无伤害技能如 Dodge 允许为空）；`MaxLevel ≥ 1`；`LevelDamageBonus ≥ 0`；`UpgradeGoldCost/UpgradeEssenceCost ≥ 0`；`UpgradeMaterialCount ≥ 0`，`UpgradeMaterialCount > 0` 时 `UpgradeMaterialId` 必须非空；旧列（Damage/CooldownSeconds/StaminaCost/AttackInterval/Range/DurationSeconds/InvincibleSeconds/StaminaRegenDelay/StaminaRegenPerSecond/ToughnessDamage）保持 S4 数值不变（BasicAttack 100/10；QSkill 250/20；Dodge 25/0.3/1/20/0；DodgeAttack 130/3/15）。
- `Heroes.csv`：`StartingWeaponId` 必填且指向 `Weapons.csv` 中存在且 `HeroId` 相同的行；`FlowId` 必填且指向 `Flows.csv` 中存在的流脉（Hero01 → Weapon_Hero01/Flow_Hero01；Hero02 → Weapon_Hero02/Flow_Hero02）；其余列保持 S4 值（MaxHealth 1000、MaxStamina 100、MoveSpeed 500、CameraFOV 90 等）。
- `Weapons.csv`（表 16，2 行，必需行 `Weapon_Hero01`、`Weapon_Hero02`）：列 `WeaponId,HeroId,DisplayName,MaxLevel,AttackBonusPerLevel,UpgradeGoldCost,UpgradeEssenceCost,Description`；`WeaponId` 唯一；`HeroId` 存在于 Heroes.csv；`MaxLevel ≥ 1`；`AttackBonusPerLevel ≥ 0`；费用 ≥ 0；每名英雄恰好 1 行武器且与 `Heroes.StartingWeaponId` 互相对应。
- `Talents.csv`（表 17，6 行，必需行见 3.4 表）：列 `TalentId,HeroId,FlowId,UnlockLevel,ChoiceGroup,DisplayName,Stat,Value,Description`；`TalentId` 唯一；`HeroId`/`FlowId` 存在于 Heroes/Flows 且彼此匹配；`UnlockLevel ≥ 1`；`Stat` 存在于 Attributes.csv；`Value ≠ 0` 且在属性范围内；`ChoiceGroup` 为空或同组恰好 2 行（同一 `HeroId/FlowId/UnlockLevel`，一行为 A、一行为 B；固定天赋的 `UnlockLevel` 必须 ≤ 该流脉最大等级）；`Flows.UnlockNodeId` 必须存在于 Talents.csv 且 `HeroId/FlowId/UnlockLevel` 一致；若其 `ChoiceGroup` 非空则校验该组恰有 2 行。
- `Flows.csv`（4 行，必需行见 3.4 表）：`FlowId+HeroId+Level` 唯一；`HeroId` 存在且与 `FlowId` 在 `Heroes.FlowId` 中对应；同一 `FlowId` 的 `Level` 从 1 连续递增（当前 1、2）；`GoldCost/EssenceCost/MaterialCount ≥ 0`；`MaterialCount > 0` 时 `MaterialId` 非空；`StatBonus` 可解析且属性存在；`UnlockNodeId` 校验见上。
- `GameRules.csv`（表 18，5 行，列 `RuleId,Value,Description`，必需行：`DefenseCurveK=500`、`MaxCritRate=1.0`、`MaxCooldownReduction=0.5`、`MailboxCapacity=50`、`MailExpireDays=0`）：`Value` 为数值；`DefenseCurveK > 0`；`MaxCritRate ∈ (0,1]`；`MaxCooldownReduction ∈ [0,1)`；`MailboxCapacity ≥ 1`；`MailExpireDays ≥ 0`（0 表示不过期）。
- `Drops.csv`（7 行，见 3.6 表）：`SourceType` 沿用 `Chest`（后续 S6 可扩展 World 等）；`SourceId` 必须存在于 `Dungeons.csv`；`ItemType ∈ {Equipment,Gem,Rune,Material,Currency}`；`ItemId` 校验：Equipment → `SetEquip` 或已存在的 `EquipmentId`；Gem → `SetGem` 或已存在的 `GemId`；Rune → 已存在的 `RuneId`；Material → 非空材料 ID；Currency → `Gold` 或 `Essence`；`DropChance ∈ [0,1]`；`MinCount ≥ 1`、`MaxCount ≥ MinCount`；`Weight > 0`；每个副本至少 1 行 Equipment 且 `DropChance > 0`。
- 回归适配（实现时同步，不改变玩法断言）：`TrainS2Test` 的表清单/表数/行数（18 表 86 行）、Attributes 19 行、Drops 7 行、Equipment/Sets/Gems/Runes/Flows 由空表改为实装行数、schemaVersion 2 → 3、默认铭文 3 件与技能/武器/流脉字段；`TrainS3Test` 的 schemaVersion 断言 2 → 3；`TrainS4Test`/`TrainS4RoomTest` 中依赖 `glory.current` 夹具（如 20）的用例改为通过装备夹具得到当前装等（例：5 件 `gloryLevel=20` 装备代入）、依赖 `ChestEquip:<N>`/宝箱 3 行/背包字符串条目的断言改为 S5 真实物品与 7 行掉落的新期望（宝箱规则断言保留：每人一次、各耗钥匙、独立、背包满入邮件、幂等、放弃不改档）；`TrainSmokeTest` 与其他 S1–S3 数值断言保持不变（默认未养成数值不变）。

### 3.8 界面分区与行为

### 3.8.1 角色界面通用（A 属性 / B 技能 / C 装备 / D 铭文）

- 打开与关闭：游戏进行中（无面板打开）按 `Esc` 打开角色界面（默认上次关闭时页签，首次为 A 属性；若当前有 T 队伍面板或 P 组队平台打开，则先关闭之再打开角色界面）；角色界面/邮件视图/T/P 面板打开期间，`Esc` 不做关闭或新建（沿用 S4 的 F4 修复口径）；`F4` 关闭当前最上层（邮件视图 → 关闭整个角色界面；角色界面 → 关闭；T/P → 沿用 S4）。`T`/`P`/`Esc` 打开的新面板与角色界面互斥，后打开者替换前者。面板打开时释放鼠标、暂停本地角色输入、显示鼠标指针；关闭后恢复；多人模式不暂停游戏。
- 顶栏：标题「角色（Esc 打开 · F4 关闭）」；资源栏显示 `英雄 · 定位 · 当前荣耀装等（历史最高）`、`金币 / 精华 / 副本钥匙 / 背包 n/1000` 与「邮件（N）」按钮；页签按钮 `A 属性`、`B 技能`、`C 装备`、`D 铭文`（点击切换，激活项高亮）；右上提示「与 T 队伍面板 / P 组队平台互斥」。
- 底部 E 区为可读提示（成功/失败原因，例：`已装备「霜誓·上衣」；霜誓 2 件效果已解锁（防御 +15）`、`材料不足：训练碎片 1/3`、`金币不足（需要 100，当前 40）`、`已达最高等级`、`副本内不可更换装备、武器、铭文或升级技能/流脉`、`背包已满，无法卸下装备`、`背包已满，无法领取，请先清理背包`、`邮件已领取或不存在`、`存档失败，操作已回滚`）。
- 副本内只读：角色界面四页签均可浏览（属性/技能/装备/铭文/背包分页筛选/荣耀装等/套装摘要），但所有写操作按钮（装备、卸下、镶嵌、卸下宝石、分解、升级武器、升级技能、流脉升级、二选一天赋切换、邮件领取）禁用；提示区固定显示只读原因；不提供任何绕过入口。队伍面板的定位切换沿用 S4。面板内所有数据只读当前玩家权威快照，不在 UI 内自行计算伤害/属性/装等/奖励。
- 界面约束：1920×1080（16:9）下面板居中，元素位于 5% 安全区内、互不遮挡；1280×720 下可操作、文字不溢出（临时最低要求）；不新增 UMG 资产，继续 C++ Slate 临时界面；简体中文硬编码，保留后续本地化替换点。

### 3.8.2 A 属性页

- 左侧「角色摘要」：英雄与定位、武器名与等级（提示升级在技能页）、荣耀装等框（当前荣耀装等 / 历史最高；说明当前值用于副本要求与 Boss 修正、历史最高只用于宝箱 +2/+4）、定位增益（强攻/对抗/辅助当前效果与说明）、套装效果摘要（两套的词条计数（装备 + 宝石）与各阈值解锁状态）、示例/说明文字。
- 右侧「属性明细」：19 行属性表，列 `属性 | 基础 | 装备与养成 | 定位 | 最终`（百分比属性显示为 `x.x%`，基础取 3.5 默认值，装备与养成为 3.5 汇总值，定位列只对强攻破势强度/辅助治疗强度显示 +15%/+20% 或可由脚注说明，最终 = 基础 + 装备与养成 + 定位）；行分组用浅分隔线区分生存/输出/破势/冷却；表格底部注明默认基准与「终极增伤/治疗强度仅接口与面板」等口径。属性页只读，无操作按钮。

### 3.8.3 B 技能页

- 左侧「武器与技能」：武器卡（名称、所属英雄、`Lv.n / MaxLevel`、攻击力贡献与下一级预览、升级费用、`升级武器` 按钮）；技能列表 4 行（普攻、技能一 Q、闪避、闪避攻击）：名称与 `Lv.n / MaxLevel`、元素与倍率（当前 → 下一级预览）、冷却/耐力/间隔/持续/削韧的关键数值、升级费用、操作按钮；可升级且资源足够时为橙色「升级」；满级或不可升级时为禁用灰按钮并显示「已达上限」/「不可升级」；资源不足时按钮禁用并显示具体原因（例：`金币不足（需要 60，当前 40）`、`精华不足（需要 10，当前 5）`）；技能等级按档案 `skills` 展示，冷却缩减对 Q 的显示按实际冷却计算。
- 右侧「流脉与天赋」：流脉卡（`FlowId · Lv.n / 最高级`、已生效各级 StatBonus 列表、下一级 StatBonus 与「解锁二选一天赋」提示、消耗（金币/精华/训练碎片数量与当前持有）、`流脉升级` 按钮与禁用原因/「已达最高等级」）；固定天赋卡（名称、属性效果、已解锁并生效/未解锁）；二选一天赋卡（两个选项 A/B 的名称与效果；未到 Lv2 时置灰并显示「未解锁（流脉 Lv2）」；解锁后默认 A 高亮，点击另一个选项即切换，按钮可点、免费、即时生效；同一时间仅选中项生效）；说明「流脉按英雄独立、不可重置；二选一可随时切换，不重置流脉等级；副本内只读」。当前英雄取档案已选英雄；英雄切换界面不在 S5。

### 3.8.4 C 装备页与背包/分解

- 左栏「装备槽（5 槽）」：5 行槽位（头甲/上衣/裤子/鞋子/饰品），每行显示槽位徽标、已装备的 `套装·部位 · 荣耀装等 N`（或 `空`）、摘要（宝石名与词条/宝石孔空/无孔）；点击选中槽位；下方「武器（独立，不占 5 槽）」卡显示武器名、等级、攻击力贡献与「升级在技能页」提示；再下方「套装效果」区显示两套套装各自的词条计数（`装备 n + 宝石 m`）、阈值 2/4 的已解锁/未解锁状态与效果文本（实时随穿戴与宝石变化）。
- 中栏「背包（n / 1000）」：筛选按钮 `全部 / 装备 / 宝石 / 铭文`、当前页/总页数与上一页/下一页；每页 10 条列表项（名称与荣耀装等或数量、类别标签、选中高亮）；材料/金币/精华/钥匙不在背包列出；空状态显示「背包为空」；选中列表项在右栏显示详情。
- 右栏「装备详情与操作」：显示选中物品的名称（`套装·部位（荣耀装等 N）` 或 `旧版宝箱装备（荣耀装等 N）`、宝石名/铭文名）、套装/部位/无稀有度、基础属性、固定词条（类型 + Lv + 数值）、宝石孔（空可镶嵌/已镶嵌宝石名与追加词条/无孔）、套装词条计数与 2/4 件解锁状态、分解产出提示（仅背包装备）与当前荣耀装等/历史最高。操作按钮随选中项与位置变化：背包装备显示 `装备`、`镶嵌宝石`（有孔且空且背包有宝石时）、`分解`；已穿戴装备显示 `卸下`、`镶嵌宝石`（同上）、`卸下宝石`（已镶嵌时）；无孔装备不显示/禁用镶嵌；宝石/铭文显示对应操作说明（宝石镶嵌通过装备详情进入，铭文在 D 页操作）。按钮在副本内全部禁用并提示只读原因。
- 操作顺序与提示：装备替换先移除背包新装备再放回旧装备（3.2）；卸下/卸下宝石/铭文卸下在背包已满时拒绝并提示；每次操作成功后立即刷新详情、套装计数、荣耀装等、属性、资源栏与提示；失败时给出 3.8.1 列举的可读原因且不改状态。
- 弹窗：`镶嵌宝石` 打开宝石选择弹窗（列出背包中宝石：名称、词条效果、`计入所在套装词条 +1`；`镶嵌` / `取消`；无可用宝石时提示「背包中没有可镶嵌的宝石」）；`分解` 打开二次确认弹窗（标题「分解确认」，正文「确认分解「名称（荣耀装等 N）」？分解后获得 合成材料 ×1，不可恢复；已装备物品需先卸下。」，按钮「确认分解」/「取消」；确认后执行 3.6 分解）；弹窗打开时鼠标释放，`F4` 关闭弹窗（不执行）或按取消；渲染为 C++ Slate 模态（沿用 S4 `STrainConfirmModalWidget` 思路）。

### 3.8.5 D 铭文页

- 左栏「铭文槽（3 槽）」：槽位 1/2/3，已装备显示 `铭文名`、属性效果与 `卸下` 按钮；空槽显示「空槽（可从背包选择铭文装备）」；下方「铭文规则」说明（独立物品、不占装备槽、不与宝石/装备词条联动、不计入套装、任意槽位、同名唯一、副本内只读）与当前铭文属性合计。
- 中栏「背包 · 铭文（n）」：筛选「铭文」下的未装备铭文列表（名称与属性效果、槽类型 Any）；分页同 3.8.4；空状态「背包中没有未装备的铭文」。
- 右栏「所选铭文」：名称、属性效果、槽类型；「装备到」三个槽位按钮（已占用槽位禁用并标注「已占用」；空槽可点）；属性变化预览（例：`暴击率 9.0% → 12.0%`）；说明「装备后背包 -1；卸下需背包有空格；副本内只读」；点击后按 3.3 结果刷新并提示（例：`已装备「悟纹」到槽位 3；暴击率 9.0% → 12.0%`、`同名铭文已装备`、`铭文槽已满，请先卸下`、`背包已满，无法卸下铭文`）。

### 3.8.6 邮件视图、开箱结果与 HUD

- 邮件视图（角色界面内）：从角色界面右上「邮件（N）」进入；顶部 `邮件（N）· 系统邮件` 与 `返回角色`；列表按邮件逐封显示主题、发件人（系统）、时间（`createdAt` 可读时间；过期规则见 3.6）、正文、附件列表（物品名与装等/数量）、`领取` 按钮；底部说明容量/过期/领取规则与旧版迁移说明；空状态「暂无邮件」；`F4` 关闭整个角色界面。领取后刷新列表与资源栏并提示；失败只提示不改状态。
- 开箱结果提示：沿用 S4 的开箱交互（宝箱前按 F，每人一次），结果逐条显示：`获得 炽焰·头甲（荣耀装等 12）`、`获得 霜誓·鞋子（荣耀装等 14）`、`获得 炎晶 ×1`、`获得 金币 ×105`、`获得 精华 ×16`、`获得 训练碎片 ×2`（数量与随机结果以实际为准）；背包满时附 `背包已满，N 件物品已发送到邮件`；背包与邮件均满时 `背包与邮件均已满，无法领取宝箱奖励`；无钥匙/已开启/存档失败沿用 S4 文案（3.6）。
- HUD：保留 S1 A–E 与 F1/F2/F3、S3/S4 的队伍/Boss/倒计时/复活/倒地/预警分区；构建标识改为 `demo-s5`；新增/调整的提示仅有：屏幕提示或 F 区/提示条加入 `Esc 角色界面` 键位说明、资源栏或 F 区显示 `邮件（N）` 未领取提醒（N > 0 时显示）、开箱结果多行提示；其余 HUD 布局与行为不得回归 S1–S4。角色界面/邮件打开时沿用面板输入规则（释放鼠标、暂停本地输入、不暂停多人游戏）。

### 3.9 日志、联机同步与测试开关

- 新增日志前缀 `[TrainGrowth]`：用于档案迁移（`[TrainGrowth] 档案迁移 v2→v3：...`）、装备/卸下/镶嵌/卸下宝石/分解/武器/技能/流脉/天赋选择/邮件领取/属性重算。沿用 `[TrainLoot]`：宝箱开箱、钥匙、物品、金币/精华/材料、溢出邮件、旧版装备。日志示例：
  - `[TrainGrowth] 装备：Profile=Host Eq-a1b2c3d4 Ember_Head（荣耀装等 10）→ Head；当前荣耀装等 8→10`
  - `[TrainGrowth] 属性重算：Profile=Host 生命=1290 攻击=155 防御=14 暴击率=0.09 暴击伤害=0.25 火增伤=0.16 追击率=0.04 英勇=0.07 技能增伤=0.05 破势强度=0.0(+0.15) 冷却缩减=0.0 治疗强度=0.0`
  - `[TrainGrowth] 镶嵌：Eq-a1b2c3d4 ← Gem_Flame（火增伤 +5%）；炽焰套装词条 4→5（解锁 4 件效果）`
  - `[TrainGrowth] 分解：Eq-e5f6a7b8 Frost_Chest → SynthesisShard ×1`
  - `[TrainGrowth] 邮件领取：Mail-0001 → 背包 2 件；邮件数 2→1`
  - `[TrainLoot] 开箱装备：Profile=Host Chest_S4_Equip1 → Ember_Head 荣耀装等=12 词条等级=2 词条值=0.06`
  - `[TrainLoot] 开箱：Profile=Host 宝石=Gem_Flame 金币=105 精华=16 训练碎片=2 精华碎片=0 背包=8/1000 邮件=0`
  - 伤害日志沿用 `[TrainDungeon]` 的 Boss 字段并补充：`攻击力=... 技能倍率=... 伤害类型增伤=... 英勇=... 元素增伤=... 暴击=0/1 暴击乘区=... 防御减伤乘区=... 追击=0/1 最终=...`（保持原有 Boss/技能/基础/虚弱乘区/装等乘区/削韧字段可检索）。
- 联机同步（沿用 S3/S4）：每个玩家只写自己的本地档案；房主端不直接读写客户端文件。房主世界内：客户端在进入世界、属性/技能/装备/流脉/天赋变化、进入副本前向房主上报自己的养成摘要（至少包含：`profileId`、攻击力、防御力、19 项属性、普攻/Q 技能等级、当前/历史最高荣耀装等）；房主端将该摘要存入该玩家 `PlayerState` 的复制字段与内部缓存，用于该玩家在房主世界/副本中的伤害、承伤、削韧、破势、冷却、装等修正与 HUD/面板显示；伤害仍只在服务器结算并复制结果。客户端发起养成操作时：在个人世界本机直接校验/执行/保存并上报；在房主世界先发 RPC 给房主，房主校验（大世界允许、副本内拒绝并提示只读、请求玩家的会话/档案一致）后广播批准，客户端在本机执行并保存，再上报新属性快照；保存失败则客户端回滚、不改变已上报快照并提示。不引入账号、云存档、服务器存储或跨机档案读取。副本内角色界面只读因此不存在副本内换装/升级写入。
- 测试开关：`-TrainGrantS5Kit` 见 3.1（不传不生效、每个档案仅发一次、不参与 S1–S4 回归）；`-TrainNoWorldMobs`、`-TrainAutoEnterPersonalWorld`、`-ProfileId=`、`-TrainS4Unit` 等既有开关保持原义。新增无头测试沿用 S4 约定：`Source/train/TrainS5Test.h/.cpp`（单进程，`-TrainS5Unit`，脚本 `Tools/ue/run_s5_unit_test.ps1`）与 `Source/train/TrainS5RoomTest.h/.cpp`（联机 3 进程：房主 + 客户端 + 被拒/观察，脚本 `Tools/ue/run_s5_room_test.ps1`）。
- 性能/渲染/音频与手感不在本规格的无头验证范围（见第 5 节与验收记录模板）。

## 4. 界面线框

以下五张线框只约定布局、分区、信息层级与主要行为，不约定最终字体、图标、动画和美术表现；界面为 C++ Slate 临时实现与灰盒占位体，后续可整体替换。线框文件位于 `Docs/assets/`。

### 4.1 图 1：角色界面 · 属性页

![图 1 S5 角色界面属性页（16:9，非最终美术）](assets/s5_character_attr_wireframe.png)

图 1 展示 `Esc` 打开的角色界面默认页：顶栏含英雄/定位/荣耀装等/资源栏与邮件入口，页签 A 激活；左栏为角色摘要（荣耀装等规则、定位增益、套装效果摘要），右栏为 19 项属性的 `基础 + 装备与养成 + 定位 = 最终` 明细；示例状态为 5 件炽焰（荣耀装等 10）+ 流脉 Lv2（选 A 锐意）+ 强攻定位。属性页只读。

### 4.2 图 2：角色界面 · 技能页

![图 2 S5 角色界面技能页（16:9，非最终美术）](assets/s5_character_skill_wireframe.png)

图 2 展示页签 B：左栏为武器卡与 4 个技能行（普攻/Q 可升级、闪避与闪避攻击不可升级的禁用态、费用与数值预览），右栏为流脉（Lv1/2、已生效与下一级、消耗与材料不足禁用示例）、固定天赋「铁心」与二选一天赋组（未解锁态示例及解锁后 A/B 切换说明）；底部提示给出失败提示与分析。实际运行中流脉 Lv2 解锁后二选一按钮可点击切换。

### 4.3 图 3：角色界面 · 装备页

![图 3 S5 角色界面装备页（16:9，非最终美术）](assets/s5_character_equip_wireframe.png)

图 3 展示页签 C：左栏 5 个装备槽（含宝石孔状态与武器卡、套装效果计数 `装备 + 宝石` 与阈值解锁），中栏背包（筛选、分页、条目、旧版宝箱装备示例），右栏所选装备详情（基础属性、固定词条、宝石孔、套装词条与阈值状态、分解产出）与操作按钮（装备/镶嵌宝石/分解；已装备时为卸下/镶嵌宝石/卸下宝石）；底部提示给出成功提示与限制说明。弹窗示例见图 5。

### 4.4 图 4：角色界面 · 铭文页

![图 4 S5 角色界面铭文页（16:9，非最终美术）](assets/s5_character_rune_wireframe.png)

图 4 展示页签 D：左栏 3 个铭文槽（战纹/守纹已装备、槽位 3 空）与铭文规则；中栏背包中的未装备铭文（悟纹）；右栏所选铭文的属性、槽类型、装备到槽位按钮（已占用禁用/空槽可点）与属性变化预览；底部提示给出成功与失败示例。铭文与宝石、装备词条互不影响。

### 4.5 图 5：邮件视图与弹窗示例

![图 5 S5 邮件视图与弹窗（系统邮件/领取、宝石镶嵌选择、分解二次确认、开箱真实奖励提示）（16:9，非最终美术）](assets/s5_mail_overflow_wireframe.png)

图 5 展示角色界面右上「邮件（N）」进入的邮件视图（2 封系统邮件：背包满溢出奖励与旧版迁移邮件、附件与领取按钮、容量/过期/领取规则说明），右侧并排给出宝石镶嵌选择弹窗、分解二次确认弹窗与开箱真实奖励逐条提示示例；底部提示说明入口与 F4 关闭。

### 4.6 界面约束

- 所有界面元素在 1920×1080（16:9）下位于 5% 安全区内、互不遮挡；1280×720 下至少可操作、文字不溢出（临时最低要求）。
- 纯鼠标完成四页签切换、装备/卸下/镶嵌/卸下宝石/铭文/升级/二选一切换/分解确认/邮件领取/翻页筛选；`Esc` 打开、`F4` 关闭；副本内只读；面板与弹窗打开时释放鼠标并暂停本地角色输入，关闭后恢复。
- 不新增正式美术/音频/本地化表；S5 文本简体中文硬编码，保留后续本地化替换点；UI 只读权威状态，不自行计算伤害、属性、荣耀装等、掉落/宝石/装备随机结果、套装解锁、邮件内容或资源扣除。
- 数值与条目表格采用与 S2–S4 一致的清晰卡片/列表样式；长列表（背包 1000 格、邮件 50 封）用分页或滚动承载，不一次渲染全部。

## 5. 验收清单

| 编号 | 操作 | 通过标准 |
| --- | --- | --- |
| S5-01 | 加载 18 张数据表并由 UTrainGameData 查询 | 18 表 86 行加载成功且 0 错误 0 警告；Equipment 10 行（2 套×5 部位、4 孔/套、词条区间与宝石孔正确）；Sets 2 行阈值/效果正确；Gems 2 行；Runes 3 行；Flows 4 行；Attributes 19 行（含 MaxHealth、4 元素增伤、4 伤害类型/通用增伤）；Skills 扩列与 4 行值；Heroes StartingWeaponId/FlowId；Weapons 2 行；Talents 6 行；GameRules 5 行；Drops 7 行宝箱行 |
| S5-02 | 数据校验负向用例（缺表/缺列/缺必需行/重复 ID/未知属性键/非法 Slot/套装件数不符/阈值非法/天赋组不是 2 行/UnlockNode 引用错误/非数值/非法 DropChance/非法 ItemType/非连续流脉等级/非法 GameRules 区间） | 启动时给出 `[TrainData] 数据表校验失败：<表名> <原因>`，不进入世界，不崩溃、不用脏数据；非必需可选行按警告处理 |
| S5-03 | 档案 v3 与迁移（新档；v0/v1/v2→v3；`ChestEquip:<N>` 与旧邮件迁移；初始铭文补发一次；武器/技能/流脉字段补齐；版本过新/坏档/保存失败） | 新档默认正确（装备 5 空、背包空、铭文 3 件在槽、武器初始 Lv1、流脉 0/选 A、钥匙 5、荣耀 0/0）；v2 旧物品转旧版宝箱装备不丢失、旧邮件转系统邮件、补发只发生一次；v0/v1 逐级迁移保留既有字段；保存失败回滚；`.bak` 保留；版本过新/坏档按既有规则拒绝 |
| S5-04 | 属性汇总 | 基础 + 装备基础属性 + 固定词条 + 宝石词条 + 铭文 + 流脉累加 + 固定/选中天赋 + 已解锁套装效果逐项断言（20+ 项）；强攻/对抗/辅助定位增益在战斗结算叠加且不并入面板；生命上限变化时当前生命同步规则；所有变化后 ASC/复制快照即时更新；旧版装备贡献 0 |
| S5-05 | 伤害公式与乘区 | 未养成默认：普攻 100、Q 250、闪避攻击 130、Q 冷却 6.0s；攻击力提升后按倍率缩放（如 155 时普攻 155、Q 387.5→显示 388）；英勇/技能增伤/普攻增伤/通用增伤/火增伤/冰增伤/物理增伤进入对应括号；暴击按 CritRate 判定且乘区 1+CritDamage、上限 1.0；防御减伤 = Defense/(Defense+500)；追击仅普攻/闪避攻击触发、追加同额一次、不递归、不额外削韧、Q 不触发；冷却缩减 = ×(1−min(CR,0.5))；破势效率/强度与定位叠加后削韧/虚弱乘区正确；装等修正只影响 Boss；治疗强度接口断言；日志字段完整 |
| S5-06 | 5 槽装备与词条 | 10 件装备可正确装入对应槽；替换时旧装备回背包且顺序正确；卸下/背包满拒绝；同套同部位基础属性与词条类型固定；词条等级 1–3、数值按公式落区间；不允许跨槽；装备实例 ID 唯一；旧版装备可装备/卸下且贡献 0 属性 |
| S5-07 | 套装效果 | 词条计数 = 已穿戴件数 + 已镶嵌宝石数（含跨件/宝石归属）；阈值 2/4 解锁与效果计入属性；卸下装备/卸下宝石/替换/分解后计数与效果即时回退；背包中装备不计入；两套可同时解锁各自阈值；旧版装备不计入 |
| S5-08 | 宝石 | 宝箱可获得 2 种宝石；有孔装备可镶嵌（宝石从背包移入孔位）；无孔/已镶嵌被拒并提示；卸下回背包（满包拒绝）；镶嵌后追加 1 条词条并计入所在套装；宝石不改固定词条与荣耀装等；旧版装备不可镶嵌 |
| S5-09 | 铭文 | 新档/迁移后 3 件初始铭文在槽 1–3；可卸下回背包并装备到空槽；满槽/同名重复/背包满卸下被拒；属性仅来自铭文 Stat/Value；不计入套装词条、不影响宝石孔与装备；界面槽位按钮状态与属性预览正确 |
| S5-10 | 荣耀装等重算与边界 | 当前 = ceil(Σ5 槽/5)（空槽 0）：空/1 件/部分/5 件/旧版装备/不等装等组合断言；历史最高只增不减（换低装等/卸下/空槽不降）；装备/卸下/迁移后落盘读回一致；S4 副本入口与 Boss 修正取当前值、宝箱取开箱时历史最高 +2/+4 规则保持；历史最高不参与准入与修正 |
| S5-11 | 宝箱真实奖励与幂等 | 每次开箱 2 件随机套装装备（定义随机、荣耀装等 = 历史最高 +2/+4 各 50%、词条等级/数值合法、gem=null）+ 1 颗随机宝石 + 金币 80–120 + 精华 10–20 + 训练碎片 1–2 + 精华碎片 0/1（50%）；不再产生 `ChestEquip:<N>`；各玩家独立、各耗各钥匙、重复/无钥匙拒绝、未开箱退出不补发；背包满 1 件/多件溢出到 1 封系统邮件且提示；背包与邮件均满时开箱失败整体回滚（不扣钥匙/不写入）；存档失败回滚；奖励落盘读回一致 |
| S5-12 | 分解、背包分页与邮件领取 | 分解仅背包装备且需确认（取消不变；确认后物品移除、合成材料 +1）；已装备不可直接分解；宝石/铭文无分解；重复分解拒绝不重复产出；金币/精华/钥匙不变；背包 1000 格边界（满包新增进邮件）与分页筛选逻辑；邮件领取成功附件入包并移除邮件、背包不足/邮件已领取/过期/容量上限规则正确；`F4` 关闭行为与角色界面一致 |
| S5-13 | 武器/技能/流脉/天赋 | 武器 Lv1→2 扣 100 金币+10 精华、攻击 +10、满级拒绝、不足拒绝不扣；普攻/Q Lv1→2 扣对应费用、倍率 +10%、冷却/削韧等不变、满级拒绝、不足拒绝；流脉 0→1→2 按行扣金币/精华/训练碎片、StatBonus 累加、Lv1 解锁固定天赋、Lv2 解锁二选一默认 A；材料/金币/精华不足不扣并提示；二选一仅 Lv2 可切换（A↔B 免费、只生效一个、不重置等级）；流脉不可重置；Hero01/Hero02 流脉互不串；副本内全部拒绝 |
| S5-14 | 角色界面与输入行为 | `Esc` 打开（默认/上次页签）、`F4` 关闭；与 T/P 面板及邮件视图的打开/替换/关闭顺序正确；面板/弹窗打开释放鼠标并暂停本地输入、关闭恢复；四页签内容与示例/按钮禁用条件一致；副本内只读且所有写按钮禁用并提示；提示文案覆盖成功/不足/满包/满级/只读/重复/存档失败；1080p 安全区与 720p 不溢出（用户 PIE/渲染验收项） |
| S5-15 | S5 联机（房主 + 客户端）与快照同步 | 双客户端/房主各自档案独立读写；客户端在个人世界与房主世界完成装备/宝石/铭文/升级/分解/开箱，仅改自己档案；房主世界内客户端属性/技能/荣耀快照上报后，房主端按其攻击力/增伤/暴击/追击/破势/防御/冷却结算伤害与承伤并向其他客户端显示一致结果；副本内养成请求被拒绝且不改档；客户端开箱独立形成真实奖励并写自己档案；离开/被移出/房主离开不损坏档案；不引入账号/服务器存储；联机测试覆盖房主+客户端至少各一条完整养成与战斗数值用例 |
| S5-16 | 全量无头自动化、回归与文档 | 编译通过；S5 单进程与 S5 联机全部 PASS 并输出断言统计与日志路径；S1/S2/S3/S4 既有单进程/联机/房间脚本全部 PASS（仅按 3.7 同步表数/行数/档案版本/宝箱奖励/荣耀夹具断言，玩法与数值断言保持不变）；S5 验收记录（含命令、日志路径、断言数、偏差与未验证项）生成；规格/线框/验收记录 DOCX/PDF 与文档索引更新；真实 PIE/渲染/音效/帧率等未验证项在验收记录列明 |

## 6. 实现顺序

1. **数据表与校验**：填实/扩列 Equipment、Sets、Gems、Runes、Flows、Attributes、Skills、Heroes、Drops；新增 Weapons、Talents、GameRules（表 16/17/18）；实现 `UTrainGameData` 校验与 `TrainTableRows.h` 新行结构；同步 `TrainS2Test`/`TrainS3Test` 表数/行数/schema 断言与 Drops 行断言；S5-01/S5-02 先通过。
2. **档案 v3 与迁移**：结构化物品/邮件/武器/流脉选择；v0/v1/v2→v3 迁移与 `ChestEquip`/旧邮件转换、初始铭文补发、回滚；`TrainS2Test`/`TrainS3Test` 迁移断言同步；S5-03 通过。
3. **属性汇总与伤害公式接入**：19 项属性、聚合 GE 与快照；攻击力/增伤/英勇/元素/暴击/防御/追击/冷却缩减/破势/装等/治疗接口接入 `UTrainCombatLibrary` 与相关能力路径；补齐日志字段；**S1–S4 回归（默认未养成）先全部保持通过**；S5-04/S5-05 通过。
4. **装备/宝石/铭文/分解/背包/邮件数据操作**：装备替换/卸下、镶嵌/卸下宝石、铭文装备/卸下、分解（确认由 UI 层）、背包分页筛选数据、邮件领取、荣耀装等重算、存档回滚与 `[TrainGrowth]` 日志；S5-06～S5-10、S5-12（数据侧）通过。
5. **武器/技能/流脉/天赋操作**：升级扣除与拒绝、流脉累加、固定天赋、二选一切换与属性重算；S5-13 通过。
6. **宝箱奖励升级与测试包**：用 7 行 Drops 与真实物品替换 `ChestEquip` 占位、溢出邮件/邮件满回滚、金币/精华/材料入档、幂等与提示；`-TrainGrantS5Kit`；同步 S4 宝箱相关断言；S5-11 通过。
7. **角色界面四页签与邮件视图**：C++ Slate 角色面板（属性/技能/装备/铭文、背包、弹窗、邮件视图）、`Esc`/`F4` 输入与互斥、副本只读、HUD `demo-s5` 与提示；S5-14 通过（真实输入/渲染由用户 PIE 验收）。
8. **联机同步与房主权威**：客户端养成摘要上报、房主端复制快照与伤害/承伤/削韧/冷却接入、房主世界内客户端养成请求批准流、副本内拒绝；S5-15 通过。
9. **测试与全量回归**：新增 `TrainS5Test` / `TrainS5RoomTest` 与脚本；复跑 S1–S4 单进程/联机/房间全部脚本；修复回归；S5-16 通过。
10. **验收记录与文档**：生成 S5 验收记录（md/docx/pdf）、更新规格/线框版本与文档索引、在 `HANDOFF_CombatSliceB.md`/`S4_实现进度` 等追加 S5 状态与下一步；present 给用户验收，等待 PIE 实机结果。实现中如需改变本规格的规则、字段、默认值或界面分区，先更新规格与线框并说明原因。

## 7. 待用户确认事项（含建议默认）

本规格按 D-14「先规格与线框、用户确认后再实现」编写；以下事项需用户确认（或改选），确认后固化到 v0.2 作为实现与验收依据：

1. **里程碑与切片拆分**：S4 之后下一里程碑定为 M3「成长与掉落」，并拆成 S5（本规格：角色养成与装备）与 S6（大世界掉落/自动拾取、掉落经济、装备/宝石合成 P1 等）。**建议：接受拆分，先做 S5。** 备选：把大世界掉落与自动拾取并入 S5 一次做完（规格与工作量将明显增大）。
2. **伤害公式是否纳入 S5**：建议 S5 一并接入主文档 v0.4 3.3 的完整公式（攻击力、伤害类型/通用增伤、英勇、元素增伤、暴击独立乘区、防御减伤曲线 K=500、追击、冷却缩减上限 50%、破势与装等），保持默认未养成状态与 S1/S4 数值完全一致。备选：S5 只接入攻击力与冷却缩减，暴击/元素/追击/防御留后续（但 FR-16/17/18 与 AC-03 将继续延后）。
3. **新增 3 张表与表数/属性行数**：新增 `Weapons.csv`（16）、`Talents.csv`（17）、`GameRules.csv`（18），总表数 15→18、行数 86；`Attributes.csv` 11→19 行（删除 `ElementBonus`，新增 `MaxHealth`、4 个元素增伤、4 个伤害类型/通用增伤）；Skills 扩 7 列、Heroes 填 StartingWeaponId/FlowId。**建议：接受。** 备选：武器/流脉/天赋并入现有表（不新增表）或把 GameRules 常量写死在代码中。
4. **宝箱奖励升级与旧档兼容**：S5 起每次开箱固定产出 2 件随机套装装备（各自 +2/+4）+ 1 颗随机宝石 + 金币 80–120 + 精华 10–20 + 训练碎片 1–2 + 50% 精华碎片 1；旧档 `ChestEquip:<N>` 迁移为可装备/可分解的旧版宝箱装备，旧溢出邮件迁移为系统邮件。**建议：接受。** 备选：每次 1 件装备（降低单次产出，PIE 验证更慢）。
5. **初始铭文与测试包**：新档/迁移档案一次性发放 3 件初始铭文并置于槽位 1–3；新增 `-TrainGrantS5Kit` 一次性发放测试养成包（10 件荣耀装等 10 的装备、两种宝石各 2、金币 500、精华 100、训练碎片 10、精华碎片 3、钥匙 +5）用于 PIE 快速验收。**建议：保留测试包开关，普通启动不生效。**
6. **升级数值与费用**：武器 Lv2 攻击 +10 / 100 金币 + 10 精华；普攻 Lv2 倍率 +10% / 60 金币；Q Lv2 倍率 +10% / 100 金币 + 10 精华；闪避与闪避攻击不可升级；流脉 Hero01/Hero02 均为 Lv1 攻击 +5（100 金币/10 精华/训练碎片 2）、Lv2 生命 +100（150 金币/20 精华/训练碎片 3）；固定天赋与二选一天赋数值见 3.4。**建议：按上述初值（均为 Demo 起点，可后续调表）。**
7. **套装效果与装备数值**：炽焰（2 件攻击 +12；4 件火增伤 +10%、暴击伤害 +15%）、霜誓（2 件防御 +15；4 件生命 +150、破势效率 +10%）及 3.2 表内 10 件装备基础属性/词条类型/区间/宝石孔（每套 4 件有孔、鞋子无孔）。**建议：按 3.2 表执行。**
8. **分解产物**：背包中未装备装备（含旧版）分解为 `SynthesisShard`（合成材料）×1，S5 只累积不消耗（合成 P1 留 S6/后续）。**建议：接受。**
9. **角色界面交互细节**：`Esc` 打开角色界面（替换已打开的 T/P 面板）、`F4` 关闭；背包嵌入 C 装备页（筛选+分页 10 条/页），邮件为顶栏「邮件（N）」二级视图；弹窗（宝石选择、分解确认）用 C++ Slate 模态并遵循 `F4` 关闭；副本内只读。**建议：按 3.8 执行。** 备选：邮件独立快捷键/独立面板、背包独立面板。
10. **邮件与背包默认参数**：背包 1000 格（沿用），邮件容量 50 封、过期天数 0（永不过期），背包与邮件均满时开箱整体回滚；测试包发放遇背包满走溢出/邮件满跳过。**建议：按上述默认。**
11. **大世界掉落与 S6 边界**：FR-44 大世界击杀掉落与自动拾取、击杀金币/精华/材料产出、装备/宝石合成（FR-39 P1）明确留到 S6；S5 的装备/宝石/货币/材料来源为宝箱 + 测试包 + 初始铭文。**建议：接受。**
12. **回归适配授权**：S5 需同步修改 S2/S3/S4 测试中表数/行数/schemaVersion/空表/宝箱奖励/荣耀夹具断言（仅适配数据与夹具，不改玩法与数值断言），并保留 `ChestEquip` 旧档迁移；请在实现前确认该回归适配口径。
