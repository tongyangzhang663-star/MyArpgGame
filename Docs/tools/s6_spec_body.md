## 1. 目标与边界

本规格是主文档《四人联机共斗 ARPG 求职 Demo 需求方案》v0.4 第 7 章里程碑「M3 成长与掉落」的开工规格，也是 **S6「大世界掉落与合成验证切片」** 的实现与验收依据（S6 = M3 第二切片，以下简称 S6）。S5 已经闭合「打副本→开箱→换装/镶嵌/装铭文→升级→属性变化→再进本」的养成闭环，并在规格 1.2 中把「大世界击杀掉落与自动拾取（FR-44）、击杀掉落经济产出、装备/宝石合成（FR-39，P1）」明确留到 S6。S6 把这些遗留接口实装为可演示的闭环：**大世界击杀小怪→自动拾取掉落（金币/精华/材料/装备/宝石）→分解获得合成材料→按配方合成装备与宝石→角色属性变化**。

S6 不推翻 S1–S5 已确认口径；未收窄的长期规则仍以主文档 v0.4 与架构方案 v0.2 为准，收窄默认见 3.x 与第 7 节。S6 不升档案版本：沿用 `schemaVersion = 3`，不新增持久化字段；掉落与合成均复用既有 `Bag`、`Materials`、`Currencies`、`Mailbox`、`ProcessedRewardIds`（仅宝箱使用）字段。

### 1.1 本切片做什么

- **大世界击杀掉落与自动拾取（FR-44）**：大世界（非副本世界）的 3 类小怪（近战 `Mob_Melee`、远程 `Mob_Ranged`、突进 `Mob_Charge`）被真人玩家击杀时，由房主/本地权威按 `Drops.csv` 的 `SourceType=WorldKill` 行**为世界内所有真人玩家（击杀者本人、房主与在场客户端，不含 AI 队友）各自独立掷出一份奖励（金币、精华、材料、装备、宝石）**，奖励**直接进入各自玩家的本地档案**并在各自 HUD 给出「获得 …」提示；不生成地面掉落物实体、不需要靠近或按键拾取。训练假人、副本内小怪与 Boss 不掉落；AI 队友或非玩家来源击杀不掉落。
- **掉落溢出与失败回滚（FR-46 / FR-47 / FR-48）**：背包装不下的装备/宝石溢出为 1 封系统邮件（主题「掉落奖励（背包已满）」）；背包与邮件均满时整次掉落结算失败并回滚（不发放任何物品/货币、不产生部分结果），提示「背包与邮件均已满，无法拾取掉落」；档案保存失败同样回滚并提示「存档失败：…」。
- **装备与宝石合成 P1（FR-39）**：新增第 19 张表 `Recipes.csv`（4 条配方：2 条装备配方、2 条宝石配方）。角色界面新增第 5 个页签 `E 合成`，列出配方、消耗（持有/需求）、产物预览与「合成」按钮；点击后弹出二次确认，确认后通过养成操作 `Synthesize` 扣除材料/宝石/金币/精华并产出一个新物品实例（装备按配方固定定义、荣耀装等、词条等级并插值词条值；宝石为新实例）。副本内沿用只读拒绝；存档失败回滚；金币/精华/材料/背包不足均给出可读提示且不扣除。
- **HUD 与界面（FR-50 / FR-43 沿用）**：构建标识改为 `demo-s6`；沿用 S5 的 `B` 打开角色界面、`F4` 关闭最上层、`T` 队伍面板、`P` 组队平台互斥与输入规则，不新增按键，不绑定也不拦截 `Esc`。角色界面页签从 4 个扩为 5 个（A 属性 / B 技能 / C 装备 / D 铭文 / E 合成），邮件视图与既有弹窗保持不变。击杀掉落提示写入 HUD 既有日志/提示区，不新增常驻分区。
- **联机权威与同步（FR-48 沿用并扩展）**：个人世界由本地玩家权威结算；房主大世界内由房主服务器权威为世界内每个真人玩家（击杀者、房主与在场客户端）各自独立掷出一份击杀掉落，并把各人自己的奖励结果发回其客户端，由客户端写入自己的本地档案并上报应用结果；房主不直接读写客户端文件。同一玩家同一击杀事件的重复 RPC 不重复发放；断线/离开不补发。
- **数据表与回归适配**：`Drops.csv` 新增 8 行 `SourceType=WorldKill` 掉落（7 → 15 行）；新增第 19 张表 `Recipes.csv`（4 行）；合计 **19 表 98 行**。同步更新 S2/S3/S4/S5 自动化中表数/行数/`Drops` 行数断言；S1–S5 的玩法与数值断言保持不变。
- **测试与文档**：新增 S6 单进程自动化（`-TrainS6Unit` + `Tools/ue/run_s6_unit_test.ps1`）与 S6 联机 3 进程自动化（`-TrainS6RoomRole=Host/Client/Observer` + `Tools/ue/run_s6_room_test.ps1`），复跑 S1–S5 全量回归，生成 S6 验收记录与进度文档。

### 1.2 本切片明确不做

- 不做新的小怪、Boss、副本、波次、地图或生成点；沿用 S4 的 3 大世界小怪与重生规则（`RespawnDelay` 8s、`-TrainNoWorldMobs` 时不生成）。
- 不做副本内掉落（副本小怪/Boss 仍无掉落，装备/宝石/材料只来自通关宝箱与 S6 合成）、不改 S5 宝箱规则与数值。
- 不做地面掉落物实体、拾取范围/朝向/交互键、自动吸附动画、掉落物存在时间/消失/归属锁定等世界动态掉落状态（主文档 3.11：世界动态状态不存档）。
- 不做装备强化、稀有度、随机词条类型、重铸、交易、拍卖、商店、付费货币、任务奖励；不做新英雄/新技能/新套装/新宝石/新铭文。
- 不做合成队列/批量合成/取消合成/配方解锁条件/熟练度；配方全部从一开始可用；每次合成产出 1 件（不堆叠产出）。
- 不做新按键：角色界面继续用 `B` 打开（`F4` 关闭），不绑定也不拦截 `Esc`。
- 不做账号、云存档、专用服务器、跨机档案读写、主机迁移、断线重连补偿或离线补发。
- 不做正式音频/BGM、正式美术/动画、UMG、字符串表、本地化；界面仍为 C++ Slate 中文硬编码。
- 不把 `Content/ExtractedUI`、`Content/TrainFX` 等未确认授权资源带入可分发构建。

### 1.3 运行前提

- 系统与引擎：Windows 10/11 64 位、Unreal Engine 5.9、C++ 模块 `train`；键鼠；不要求手柄。
- 显示与语言：验收分辨率 1920×1080、16:9；1280×720 下至少可操作、文字不溢出；简体中文；硬编码文本沿用 S2–S5。
- 世界与端口：大世界 `/Game/Dev/L_CombatGym`；副本 `/Game/Dev/L_CombatDungeon`；独立进程房主端口 7777；沿用 S2–S4 的 PIE 端口与限制。
- 默认启动路径：独立进程冷启动显示启动界面，PIE / `-TrainAutoEnterPersonalWorld` 跳过启动界面直接进入个人世界。
- 档案：`schemaVersion = 3` 不变，不新增持久化字段；v0/v1/v2 迁移、`.bak`、原子保存、失败回滚、`LoadProfileById` 只读加载沿用 S5。
- 数值口径：S6 新增数值（击杀掉落 8 行与合成配方 4 行）全部来自 CSV 与规格显式常量；S1–S5 已确认数值不变。
- 规则硬约束：默认 Headless 运行 Unreal（`UnrealEditor-Cmd.exe`、命令行自动化），不使用 unrealMCP；静默运行不抢焦点（见 `agent.md`）。

## 2. 最小内容清单

| 对象 | 数量 | S6 形态 | 通过标准 |
| --- | --- | --- | --- |
| 大世界击杀掉落 | 3 类小怪 × 8 行掉落 | `Drops.csv` 新增 `SourceType=WorldKill` 的 8 行（`SourceId` 为 `Mob_Melee/Mob_Ranged/Mob_Charge`）；掷点由房主/本地权威为世界内每个真人玩家各执行一次 | 击杀后世界内所有真人玩家（击杀者与在场队友）各自直接结算并提示；掉落数值落在 Min/Max/概率区间；每类小怪可产出金币与材料，装备/宝石为低概率掉落；同一死亡每人只结算一次，重生后再次击杀重新结算；训练假人/AI 击杀/副本内不掉落 |
| 自动拾取与溢出邮件 | 1 套 | 奖励直接进背包/货币/材料字段，不生成地面实体；装备/宝石装不下时溢出为 1 封系统邮件；背包与邮件均满时整体回滚 | 无需靠近/按键；溢出邮件主题「掉落奖励（背包已满）」、正文与附件完整；邮件满整次失败且无部分发放；保存失败回滚；重复结果 RPC 不重复发放 |
| 合成配方 | 4 条（2 装备 + 2 宝石） | 第 19 张表 `Recipes.csv`：`Recipe_Equip_EmberHead`、`Recipe_Equip_FrostBoots`、`Recipe_Gem_Frost`、`Recipe_Gem_Flame` | 配方可查、校验通过；输出装备/宝石实例字段完整（定义、荣耀装等、词条等级与插值、宝石孔空）；消耗材料/宝石/金币/精华正确扣除；不足/背包满/未知配方拒绝且不扣除；存档失败回滚 |
| 合成操作与界面 | 1 个页签 | 角色界面第 5 页签 `E 合成`：配方卡片、消耗持有/需求、产物预览、金币/精华费用、「合成」按钮与二次确认弹窗；副本内只读禁用 | 配方全部列出；按钮仅在可用时点击；弹窗确认/取消正确；`F4` 先关弹窗再关面板；`B` 打开/`F4` 关闭与 T/P 互斥沿用；提示文案完整；1080p 不遮挡、720p 不溢出 |
| 击杀掉落提示与 HUD | 1 套 | 构建标识 `demo-s6`；击杀掉落多行提示写入既有 HUD 日志/提示区（「获得 金币 ×N」等）；不新增分区与按键 | HUD 显示获得物品/货币/材料、溢出提示、失败提示；其余 HUD 布局与行为不回归 S1–S5 |
| 联机权威与同步 | 1 套 | 个人世界本地权威；房主大世界服务器权威为世界内每个真人玩家掷掉落，并把各自结果 RPC 给对应客户端写入其本地档案，客户端回报应用结果 | 世界内每位真人玩家（击杀者与在场队友）档案各自获得一份奖励；AI 队友/不在场玩家无奖励；房主自己本地入包；重复 RPC 幂等；存档失败客户端回滚并提示；断线不补发 |
| 数据表与回归 | 19 表 98 行 | `Drops.csv` 7→15 行；新增 `Recipes.csv` 4 行；`TrainGameData` 校验新增规则 | 19 表 98 行加载 0 错误 0 警告；坏表按规则报告；S2/S3/S4/S5 表数/行数断言同步且其他断言不变 |
| 自动化与测试包 | 1 套 | `TrainS6Test`（单进程）+ `TrainS6RoomTest`（3 进程）+ S1–S5 全量回归 | 全部 PASS 并输出断言统计/日志路径；`-TrainGrantS5Kit` 保持原义；不新增测试包开关 |

新增内容仅复用灰盒与圆柱/方块占位体，不新增正式美术、音乐、配音与关卡内容。

## 3. 最小规则与初始值

### 3.1 数据表增补与校验

- 新增第 19 张表 `Recipes.csv`，列与 4 行初值：

| RecipeId | DisplayName | OutputKind | OutputId | OutputCount | GloryLevel | AffixLevel | Input1Id | Input1Count | Input2Id | Input2Count | GoldCost | EssenceCost | Description |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Recipe_Equip_EmberHead | 合成炽焰·头甲 | Equipment | Ember_Head | 1 | 10 | 2 | SynthesisShard | 3 | TrainingShard | 2 | 150 | 0 | 分解材料合成炽焰套装头甲 |
| Recipe_Equip_FrostBoots | 合成霜誓·鞋子 | Equipment | Frost_Boots | 1 | 12 | 2 | SynthesisShard | 4 | TrainingShard | 3 | 180 | 10 | 分解材料合成霜誓套装鞋子 |
| Recipe_Gem_Frost | 合成霜晶 | Gem | Gem_Frost | 1 | 0 | 0 | SynthesisShard | 2 | Gem_Flame | 2 | 100 | 0 | 炎晶与合成材料合成霜晶 |
| Recipe_Gem_Flame | 合成炎晶 | Gem | Gem_Flame | 1 | 0 | 0 | SynthesisShard | 2 | Gem_Frost | 2 | 100 | 0 | 霜晶与合成材料合成炎晶 |

- 字段含义：`OutputKind ∈ {Equipment, Gem}`；`OutputId` 必须存在于 Equipment 或 Gems 表；`OutputCount` 必须为 1（P1 不堆叠）；装备配方 `GloryLevel > 0`、`AffixLevel ∈ [1,3]`，合成实例的 `AffixValue = ComputeAffixValue(Data, OutputId, AffixLevel)`、`Gem` 为空；宝石配方 `GloryLevel = 0`、`AffixLevel = 0`。`Input1Id` 必须为 Material（`SynthesisShard/TrainingShard/EssenceShard`）或 Gem ID，`Input2Id` 可为空（为空时 `Input2Count` 必须为 0）；`Input1Count > 0`、`Input2Count ≥ 0`；`GoldCost ≥ 0`、`EssenceCost ≥ 0`；`DisplayName` 非空；`RecipeId` 唯一。
- `Drops.csv` 新增 8 行 `SourceType = WorldKill`（`SourceId` 为 `Enemies.csv` 的 EnemyId），初值：

| SourceType | SourceId | ItemType | ItemId | MinCount | MaxCount | Weight | DropChance | Description |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| WorldKill | Mob_Melee | Currency | Gold | 8 | 14 | 1 | 1.0 | 近战小怪金币 |
| WorldKill | Mob_Melee | Material | TrainingShard | 1 | 1 | 2 | 0.6 | 近战小怪训练碎片 |
| WorldKill | Mob_Ranged | Currency | Gold | 6 | 10 | 1 | 1.0 | 远程小怪金币 |
| WorldKill | Mob_Ranged | Material | EssenceShard | 1 | 1 | 3 | 0.25 | 远程小怪精华碎片 |
| WorldKill | Mob_Ranged | Gem | SetGem | 1 | 1 | 4 | 0.08 | 远程小怪小概率宝石 |
| WorldKill | Mob_Charge | Currency | Gold | 12 | 18 | 1 | 1.0 | 突进小怪金币 |
| WorldKill | Mob_Charge | Material | TrainingShard | 1 | 2 | 2 | 0.8 | 突进小怪训练碎片 |
| WorldKill | Mob_Charge | Material | EssenceShard | 1 | 1 | 3 | 0.10 | 突进小怪小概率精华碎片 |

- `Drops` 校验新增：`SourceType=WorldKill` 时 `SourceId` 必须为 `Enemies.csv` 中 `Behavior ∈ {Melee,Ranged,Charge}` 的行，且 `ItemType/ItemId` 合法（`Currency` 仅 `Gold/Essence`，`Material` 仅已定义材料，`Gem` 的 `ItemId` 为 `SetGem` 或具体 Gem ID，`Equipment` 的 `ItemId` 为 `SetEquip` 或具体装备 ID）；`DropChance ∈ [0,1]`、`MinCount ≥ 1`、`MaxCount ≥ MinCount`、`Weight > 0`。`TrainingDummy`/`Mob` 占位行不允许配置 `WorldKill` 掉落（报告「掉落来源不存在或不支持掉落」类错误）。`Chest` 校验规则不变。
- `TrainTableRows.h` 新增 `FTrainRecipeRow`；`TrainGameData` 新增 `FindRecipe(RecipeId)`、`GetRecipeIds()`（列名以 `Recipes.csv` 表头为准，字段与上表一致）；`GetTotalRowCount()` 变为 98。
- 合计 **19 表 98 行**：Attributes 19、Bosses 2、BossSkills 6、Companions 3、Drops 15、Dungeons 1、Enemies 5、Equipment 10、Flows 4、GameRules 5、Gems 2、Heroes 2、Recipes 4、Roles 3、Runes 3、Sets 2、Skills 4、Talents 6、Weapons 2。S2/S3/S4/S5 回归中的表数、行数、`Drops` 行数与空表断言同步更新为 19 表 98 行、`Drops` 15 行、`Recipes` 4 行；S5 宝箱 7 行断言保持兼容（按 `SourceType=Chest` 过滤仍为 7 行）。

### 3.2 大世界击杀掉落与自动拾取

- **触发范围**：仅非副本世界（`!IsDungeonWorld`）且 `Behavior ∈ {Melee,Ranged,Charge}` 的大世界小怪被击杀时触发；训练假人（`TrainingDummy`）、副本内小怪/Boss、`Mob` 占位行不触发掉落。`-TrainNoWorldMobs` 时不生成小怪，因此不产生击杀掉落；S1–S5 回归脚本继续传该开关。
- **击杀归属（2026-12-26 用户修订）**：触发条件仍为「大世界小怪被真人玩家击杀」（服务器记录的最后一次来自玩家英雄的伤害来源）；一旦触发，**世界内所有真人玩家（含击杀者本人、房主与在场客户端，不含 AI 队友、离线/断线玩家）均获得奖励**，不再是仅击杀者独得。每名玩家各自独立掷出一份完整奖励结果，分别写入各自的本地档案并各自提示；奖励不再跨玩家共享同一份随机结果。AI 队友、非玩家来源、环境伤害造成的击杀不触发掉落、不提示、不写日志的「获得」行。每只小怪每次死亡对每名玩家最多结算 1 次；`RespawnDelay` 后重生的小怪再次死亡时重新结算（不写入永久 `ProcessedRewardIds`）。`ProcessedRewardIds` 继续只用于宝箱与测试包。
- **权威与流程**：
  - 个人世界（单人或本地房主仅自己）：世界内仅本地真人玩家一人，本地服务器直接掷掉落并应用到本地档案。
  - 房主大世界多人：击杀发生时由房主服务器为世界内每个真人玩家（`ATrainPlayerState::GetProfileId()` 非空、非离线/断线玩家）各掷出一份完整奖励结果（每个掉落条目的 `ItemType/ItemId/Count` 与物品实例字段），并为每人生成唯一奖励事件 ID（形如 `WorldKill:<ProfileId>:<EnemySpawnId>:<KillSeq>`，仅在本次会话内存中记录）；房主本地玩家的结果直接本地应用，其余每个客户端的结果分别发送给对应客户端。客户端收到属于自己 `ProfileId` 的结果后应用到自己的本地档案并保存，再向房主回报应用成功/失败；客户端内存中记录已处理事件 ID（按玩家自身档案与事件 ID），重复 RPC 直接忽略。房主不读写客户端档案文件，也不保存/补发离线结果；客户端离开或断线则该次结果不补发。AI 队友不参与结算。
- **奖励掷点**：对 `Drops.csv` 中 `SourceType=WorldKill` 且 `SourceId=EnemyId` 的每行独立判定：`DropChance ≤ 0` 跳过；`DropChance < 1` 时按概率触发；`Count = RandRange(MinCount, MaxCount)`（含两端）；`Weight` 字段保留用于未来权重表，当前按行独立判定，不参与「只掉一件」的互斥抽取。行产出：
  - `Currency`：`Gold` 加至 `Currencies.Gold`、`Essence` 加至 `Currencies.Essence`；
  - `Material`：按 `ItemId` 加至 `Materials`（`SynthesisShard/TrainingShard/EssenceShard`）；
  - `Equipment`：`ItemId=SetEquip` 时从 `EquipmentIds` 随机取定义；`ItemId` 为具体装备 ID 时使用该定义；`GloryLevel = Data.Glory.Highest + (0 或 2 或 4 各按配置随机，默认 +2/+4 各 50%)`；`AffixLevel = RandRange(1,3)`；`AffixValue = ComputeAffixValue(Data, DefinitionId, AffixLevel)`；`Gem` 为空；
  - `Gem`：`ItemId=SetGem` 时从 `GemIds` 随机取定义；否则使用具体 Gem ID；新实例加入背包或溢出邮件。
- **应用与溢出**：货币与材料直接入档；装备/宝石先尝试放入背包。若背包容纳不了，全部溢出物品合并为 **1 封系统邮件**：主题 `掉落奖励（背包已满）`、正文 `背包已满，以下物品由系统邮件补发。`、`CreatedAt = NowUtcSeconds()`、`ExpiresAt = (MailExpireDays > 0 ? CreatedAt + MailExpireDays*86400 : 0)`（默认 0，永不过期）。若溢出时 `Mailbox.Num() >= GetMailboxCapacity(Data)`（默认 50），整次掉落结算失败并完整回滚（不发放任何货币/材料/物品、不产生邮件、不写 `ProcessedRewardIds`），提示 `背包与邮件均已满，无法拾取掉落`；档案保存失败同样整次回滚并提示 `存档失败：<原因>`（沿用 S5 保存失败消息前缀口径）。
- **成功提示**：按实际结果逐条拼接：`获得 金币 ×N`、`获得 精华 ×N`、`获得 训练碎片 ×N`、`获得 精华碎片 ×N`、`获得 合成材料 ×N`、`获得 <装备显示名>（荣耀装等 G）`、`获得 <宝石显示名> ×N`；有溢出邮件时追加 `背包已满，N 件物品已发送到邮件`。HUD 在既有日志/提示区显示该多行文本（行数多时按既有日志滚动规则处理），不弹独立全屏面板。
- **日志**：新增前缀 `[TrainDrop]`：`[TrainDrop] 击杀掉落：Profile=<Id> Enemy=<EnemyId> 事件=<EventId> 金币=+N 精华=+N 训练碎片=+N 精华碎片=+N 物品=<名称×数量,...> 邮件=<0/1>`、`[TrainDrop] 溢出邮件：Profile=<Id> 附件=N 邮件数=a→b`、`[TrainDrop] 掉落失败：Profile=<Id> 原因=<背包与邮件均已满/存档失败：...>`；客户端应用结果日志 `[TrainDrop] 客户端应用：Profile=<Id> 事件=<EventId> 成功/失败 原因=...`；沿用 `[TrainLoot]` 风格可检索。

### 3.3 合成规则与操作

- **入口与状态**：角色界面第 5 个页签 `E 合成`（A 属性 / B 技能 / C 装备 / D 铭文 / E 合成）；进入页签列出 `Recipes.csv` 全部配方（按表顺序）。顶部资源栏补充显示 `合成材料 N`（`Materials["SynthesisShard"]`）及既有金币/精华/钥匙/背包/邮件。配方卡片显示：`DisplayName`、产物预览（装备：显示名 + 荣耀装等 + 词条等级/词条值；宝石：显示名 + 属性）、每个输入项 `显示名 持有/需求`（`Input1Id/Input2Id` 为宝石时按背包中该定义 ID 的宝石实例数量计数）、`金币 X / 精华 Y`、`合成` 按钮。
- **按钮状态**：仅当配方数据有效、所有输入数量足够、金币与精华足够、且背包有空位（`Bag.Num() < 1000`）时按钮可点；否则按钮禁用态并在卡片内给出首要原因文案（`材料不足：<显示名> 持有/需求`、`金币不足（需要 X，当前 Y）`、`精华不足（需要 X，当前 Y）`、`背包已满，无法合成`）。副本内沿用只读禁用与提示 `副本内不可更换装备、武器、铭文或升级技能/流脉`（不改变 S5 文案）。
- **二次确认**：点击「合成」打开合成确认弹窗：标题 `确认合成`、正文列出产物与全部消耗（含持有→扣除后数量提示）、按钮 `确认` / `取消`；取消不改变任何数据；`F4` 先关闭该弹窗（顶层模态），再次 `F4` 关闭角色界面（沿用 S5 弹窗层级规则）；弹窗打开时 `B`/`T`/`P` 不切换或新建面板。
- **执行**：确认后调用既有养成请求入口（`UTrainSessionSubsystem::RequestGrowthOp`）提交操作 `Synthesize`，参数 `SlotIndex = 0`、`Argument = RecipeId`。`TrainGrowth::IsKnownGrowthOp("Synthesize") == true` 且纳入 `ExecuteGrowthOp` 白名单，因此自动具备：副本内只读拒绝、联机房主批准流、存档失败回滚、`[TrainGrowth]` 日志与 `SyncGrowthSnapshot()` 刷新属性快照。
- **校验与顺序**（`Synthesize` 实现）：① 档案/数据表可用（否则 `存档失败：数据表未加载或档案不可用` 等沿用 S5 文案）；② `RecipeId` 存在于 `Recipes`（否则 `配方不存在`），且配方数据合法（`OutputKind`、`OutputId` 存在、`OutputCount==1`、装备 `GloryLevel>0`/`AffixLevel 1..3`；否则 `配方数据无效`）；③ 输入检查：`Input1Id/Input2Id` 的持有数量（材料取 `Materials`，宝石取 `Bag` 中 `Kind=="Gem"` 且 `DefinitionId` 匹配的实例数）足够，否则 `材料不足：<显示名> <持有>/<需求>`；④ 金币/精华检查（不足文案沿用升级：`金币不足（需要 %d，当前 %d）`、`精华不足（需要 %d，当前 %d）`）；⑤ 宝石输入在背包中按实例顺序消耗指定数量的匹配实例；材料从 `Materials` 扣除；金币/精华从 `Currencies` 扣除；⑥ 背包容量检查：扣除输入后若 `Bag.Num() >= 1000` 则失败 `背包已满，无法合成`（不扣除任何东西；实现按备份回滚）；⑦ 生成输出：`Equipment` → `MakeEquipmentInstance(Data, OutputId, GloryLevel, UsedIds)` 并把 `AffixLevel` 设为配方值、`AffixValue = ComputeAffixValue(Data, OutputId, AffixLevel)`、`Gem` 为空；`Gem` → `MakeGemInstance(Data, OutputId, UsedIds)`；加入背包；⑧ `RecomputeGlory`（背包物品不影响当前/历史荣耀装等）；⑨ `CommitOrRollback(Profile, Backup, OutMessage)`；保存失败回滚并输出 `存档失败：<Err>`；成功输出 `已合成「<DisplayName>」`（其中 `DisplayName` 使用配方行显示名，或物品显示名——以实现时统一为物品显示名并在测试中按物品显示名校验为准，规格要求显示名可读且包含产物名）。
- **幂等与状态**：每次点击确认只执行一次；重复请求在材料不足时自然拒绝且不重复扣除；合成不写入 `ProcessedRewardIds`；合成装备进入背包不自动穿戴，不改变当前荣耀装等，需玩家在 `C 装备` 页手动装备；合成宝石在 `C 装备` 页按 S5 规则镶嵌。`E 合成` 页签的选中状态与页签记忆沿用 S5 的 0–4 页签索引规则：`GetCharacterTab()/SetCharacterTab()` 范围调整为 `0..4`，`CloseCharacterPanel()` 记忆最后页签（含 4 = 合成）。

### 3.4 属性、伤害与既有规则影响

- S6 不修改 19 项属性汇总公式、伤害公式、套装/宝石/铭文/流脉/天赋/升级/宝箱/荣耀装等/邮件/分解规则与文案；合成与掉落产出的装备/宝石/SynthesisShard 直接进入既有物品模型与养成链路（可装备、镶嵌、分解、作为合成材料消耗）。
- `SynthesisShard` 在 S5 仅累积；S6 起作为装备/宝石配方输入可被消耗：消耗后 `Materials["SynthesisShard"]` 减少，分解装备仍 +1。
- 击杀掉落装备的荣耀装等以击杀时 `Data.Glory.Highest` 为基准（+2/+4 各 50%），与 S5 宝箱规则一致但独立实现；测试断言使用区间与合法性校验而非固定随机值。

### 3.5 日志、联机与测试开关

- 日志前缀：`[TrainDrop]`（击杀掉落/溢出邮件/失败/客户端应用）与 `[TrainGrowth]`（`Synthesize` 成功/失败/属性重算沿用 S5 日志格式，补充 `[TrainGrowth] 合成：Recipe=<RecipeId> → <产物>；背包 N/1000` 示例）。日志需能区分个人世界与房主世界、所属 `ProfileId`、事件 ID；多人世界一次击杀由房主对每个真人玩家各输出一条 `[TrainDrop] 击杀掉落`（各带自己的 `ProfileId` 与事件 ID）。
- 联机同步：沿用 S5 模式——每个玩家只写自己的本地档案；掉落结算由房主服务器为世界内每个真人玩家掷点并把各自结果发送给各自客户端（新增 RPC 名称与载荷在实现时确定，建议 `ClientApplyWorldKillReward` 与 `ServerReportWorldKillRewardResult`），客户端应用后调用 `SyncGrowthSnapshot()` 上报新属性快照用于房主端伤害/承伤结算；合成走既有 `ServerRequestGrowthOp`/`ClientGrowthOpResult`/`ClientRequestGrowthSync` 流；副本内只读不变。
- 测试开关沿用：`-TrainNoWorldMobs`、`-TrainAutoEnterPersonalWorld`、`-ProfileId=`、`-TrainGrantS5Kit` 保持原义；新增 `-TrainS6Unit`（单进程测试，脚本 `Tools/ue/run_s6_unit_test.ps1`，日志 `Saved/Tools/s6_unit_test.log`，匹配 `[S6Unit] RESULT: PASS`）与 `-TrainS6RoomRole=Host|Client|Observer`（3 进程联机测试，脚本 `Tools/ue/run_s6_room_test.ps1`，日志 `Saved/Tools/s6_room_host.log/.client.log/.observer.log`，匹配 `HOST/CLIENT/OBSERVER RESULT: PASS`）。测试 ProfileId 约定 `Test_S6Unit`、`Test_S6RH`、`Test_S6RC1`、`Test_S6RO`，脚本清理 `Test_S6*`。
- 性能/渲染/音频与手感不在本规格的无头验证范围。

### 3.6 界面分区与行为

- **HUD（大世界）**：保留 S1 A–E、F1/F2/F3、S3/S4 队伍/Boss/倒计时/复活/倒地/预警与 S5 资源提示；构建标识 `demo-s6`；新增内容仅限：击杀掉落结果以多行文本形式追加到既有日志/提示区（或复用 `ShowBanner` 短提示），例如 `获得 金币 ×12`、`获得 训练碎片 ×1`、`获得 炎晶 ×1`、`背包已满，1 件物品已发送到邮件`；失败时 `背包与邮件均已满，无法拾取掉落` / `存档失败：…` 可读提示。角色界面键位提示写 `B 角色界面`（不出现 `Esc` 绑定说明）。
- **角色界面**：页签栏 5 项 `A 属性 / B 技能 / C 装备 / D 铭文 / E 合成`；右上资源栏显示 `英雄 · 定位 · 当前荣耀装等（历史最高 G）`、`金币 N · 精华 N · 副本钥匙 N · 背包 n/1000`、`合成材料 N`、`邮件（N）` 按钮；其余页签布局与行为沿用 S5；`E 合成` 页签见 3.3。
- **合成弹窗**：确认弹窗与既有宝石选择/分解确认弹窗同层级（模态）；标题 `确认合成`；正文列出产物与消耗摘要；`确认`/`取消` 按钮；`F4` 关闭；弹窗打开时释放鼠标并暂停本地输入，关闭后恢复（沿用 S2–S5）。
- **输入与互斥**：`B` 打开角色界面（默认页签为上次记忆页签，首次为 A）、`F4` 关闭最上层（先弹窗、后角色面板）；`T` 队伍面板、`P` 组队平台互斥关系沿用 S5（打开任一面板会关闭其他面板/角色面板）；副本内角色界面只读。不新增按键，不绑定不拦截 `Esc`。
- **邮件视图**：新增掉落溢出邮件在既有邮件视图显示，主题/正文/附件/领取规则与 S5 一致；领取成功按 S5 消息 `已领取 N 件物品`；满包拒绝 `背包已满，无法领取，请先清理背包`；重复/过期沿用 S5。

## 4. 界面线框

以下四张线框只约定布局、分区、信息层级与主要行为，不约定最终字体、图标、动画和美术表现；界面为 C++ Slate 临时实现与灰盒占位体，后续可整体替换。线框文件位于 `Docs/assets/`。

### 4.1 图 1：大世界击杀掉落与自动拾取（HUD）

![图 1 S6 大世界击杀掉落与自动拾取（16:9，非最终美术）](assets/s6_world_drop_wireframe.png)

图 1 展示 `L_CombatGym` 大世界中击杀近战小怪后的 HUD 状态：右侧既有日志/提示区显示 `获得 金币 ×12`、`获得 训练碎片 ×1`、`获得 炎晶 ×1`、`背包已满，1 件物品已发送到邮件` 等多行结果；击杀后无地面掉落物实体；HUD 构建标识 `demo-s6`；底部/角落保留 `B 角色界面 · F4 关闭 · T 队伍 · P 组队平台` 键位提示；资源条显示金币/精华/钥匙/背包/邮件变化。

### 4.2 图 2：角色界面 · 合成页（E 合成）

![图 2 S6 角色界面合成页（16:9，非最终美术）](assets/s6_synthesis_tab_wireframe.png)

图 2 展示角色界面第 5 页签 `E 合成`：顶栏资源条含 `合成材料 N`；主体 4 张配方卡片纵向/网格排列（2 装备 + 2 宝石），每张显示产物预览（名称、荣耀装等/词条或宝石属性）、输入项 `持有/需求`、金币/精华费用与 `合成` 按钮（可点/禁用态示例：材料不足、金币不足、背包已满、副本只读禁用）；右上保留 `邮件（N）` 入口；底部提示说明合成规则与副本只读。

### 4.3 图 3：合成确认弹窗与结果提示示例

![图 3 S6 合成确认弹窗与结果提示（16:9，非最终美术）](assets/s6_synthesis_modal_wireframe.png)

图 3 左侧展示合成确认弹窗（标题 `确认合成`、产物预览、消耗清单与持有→扣除后数量、`确认`/`取消` 按钮、`F4` 关闭说明）；右侧展示成功提示 `已合成「合成炽焰·头甲」`、材料不足 `材料不足：合成材料 2/3`、金币不足 `金币不足（需要 150，当前 90）`、背包已满 `背包已满，无法合成`、副本只读提示等示例；底部说明取消不改数据、保存失败回滚。

### 4.4 图 4：掉落溢出邮件与满邮箱回滚示例

![图 4 S6 掉落溢出邮件与满邮箱提示（16:9，非最终美术）](assets/s6_drop_overflow_mail_wireframe.png)

图 4 左侧展示角色界面邮件视图新增邮件：主题 `掉落奖励（背包已满）`、正文 `背包已满，以下物品由系统邮件补发。`、附件 `训练碎片 ×1`、`炎晶 ×1`、`领取` 按钮与容量 `邮件（50/50）`；右侧展示 HUD 失败提示 `背包与邮件均已满，无法拾取掉落` 与 `存档失败：无法写入临时文件` 示例；底部说明背包与邮件均满时整次回滚不发放任何东西。

### 4.5 界面约束

- 所有界面元素在 1920×1080（16:9）下位于 5% 安全区内、互不遮挡；1280×720 下至少可操作、文字不溢出（临时最低要求）。
- 纯鼠标完成页签切换、合成确认/取消、邮件领取、装备/镶嵌/分解等既有操作；`B` 打开角色界面、`F4` 关闭；副本内只读；面板与弹窗打开时释放鼠标并暂停本地角色输入，关闭后恢复；不新增按键，不绑定不拦截 `Esc`。
- 不新增正式美术/音频/本地化表；S6 文本简体中文硬编码，保留后续本地化替换点；UI 只读权威状态，不自行计算掉落随机结果、合成扣除、属性、荣耀装等或邮件内容。

## 5. 验收清单

| 编号 | 操作 | 通过标准 |
| --- | --- | --- |
| S6-01 | 加载 19 张数据表并由 `UTrainGameData` 查询 | 19 表 98 行加载 0 错误 0 警告；`Recipes` 4 行字段与初值正确、`FindRecipe`/`GetRecipeIds` 可用；`Drops` 15 行（宝箱 7 行不变 + `WorldKill` 8 行）；`GetTotalRowCount()==98`；属性/装备/宝石/套装/铭文/技能等既有行数不变 |
| S6-02 | 数据校验负向用例（`Recipes` 重复 RecipeId、未知 OutputKind/OutputId、OutputCount≠1、装备配方 GloryLevel/AffixLevel 非法、输入为未知材料/装备、InputCount≤0、负费用、空显示名；`Drops` WorldKill 的 SourceId 为 TrainingDummy/Mob/不存在、ItemType/ItemId 非法、DropChance 越界、MinCount/MaxCount 非法） | 启动时给出 `[TrainData] 数据表校验失败：<表名> <原因>`，不进入世界、不崩溃、不用脏数据；合法表通过且 `Chest` 既有规则不回归 |
| S6-03 | 大世界击杀掉落触发范围与归属 | 大世界 3 类小怪被真人击杀后，世界内所有真人玩家（击杀者 + 在场其他玩家，不含 AI 队友）各自按 `WorldKill` 行产出并提示；训练假人、副本内小怪/Boss、`Mob` 占位行、AI 队友击杀、非玩家来源不产出、不提示；同一死亡每人只结算一次；重生后再次击杀可再次结算；`-TrainNoWorldMobs` 无掉落 |
| S6-04 | 掉落掷点与随机合法性 | 每行按 `DropChance` 判定（1.0 必出、0 不出、中间概率多次采样可复现边界）；`Count` 落在 `[MinCount,MaxCount]`；装备结果字段完整（定义合法、`AffixLevel∈[1,3]`、`AffixValue==ComputeAffixValue`、`GloryLevel=击杀时 Highest+2/+4`、`Gem` 空、实例 ID 唯一）；宝石定义与数量合法；金币/精华/材料按类型进入正确字段 |
| S6-05 | 自动拾取、溢出邮件与邮箱满回滚 | 奖励直接进入档案对应字段与背包并给出逐条「获得」文案（含 `获得 金币 ×N` 等）；背包满时全部溢出为 1 封 `掉落奖励（背包已满）` 邮件（主题/正文/附件/创建时间/过期时间 0 正确）且提示 `背包已满，N 件物品已发送到邮件`；背包与邮件均满时整次失败回滚（无货币/材料/物品/邮件变化）提示 `背包与邮件均已满，无法拾取掉落`；保存失败注入后整次回滚提示 `存档失败：…`；重复应用同一奖励事件 ID 不重复发放 |
| S6-06 | 合成操作正路与错误路径 | 4 条配方分别成功合成：扣除 `SynthesisShard`/材料/宝石/金币/精华正确；装备产物字段完整（定义、荣耀装等、词条等级与插值、`Gem` 空、入背包、不自动装备、不改变当前/历史荣耀装等）；宝石产物为新宝石实例入背包；未知配方 `配方不存在`；材料不足 `材料不足：<显示名> <持有>/<需求>`；金币/精华不足沿用升级文案；背包满 `背包已满，无法合成`；上述拒绝均不扣除任何资源；保存失败回滚并提示 `存档失败：…` |
| S6-07 | 合成与既有养成链路联动 | 合成装备可在 `C 装备` 页装备、替换、卸下、镶嵌宝石、分解（分解得 `SynthesisShard` ×1）；合成/分解得到的 `SynthesisShard` 可作为配方输入被消耗；合成不写 `ProcessedRewardIds`；合成不改变 S5 宝箱/测试包发放结果与既有物品 |
| S6-08 | 合成页签 UI 状态与确认弹窗 | 角色界面显示 5 个页签 A–E；`E 合成` 列出 4 条配方、产物预览、持有/需求、费用与按钮状态；材料不足/金币不足/精华不足/背包满/只读时按钮禁用并给出原因；点击「合成」打开 `确认合成` 弹窗，`取消` 不改数据、`确认` 执行一次；`F4` 先关弹窗再关面板；`B`/`T`/`P` 互斥沿用；页签记忆支持索引 4 |
| S6-09 | 副本只读与联机养成约束 | 副本内 `Synthesize` 请求被拒绝并提示只读（`只读：副本内不可更换装备、武器、铭文或升级技能/流脉`），不改档；角色界面 `E 合成` 按钮禁用并提示只读；既有装备/镶嵌/分解/升级在副本内仍只读 |
| S6-10 | 联机击杀掉落与权威归属（房主 + 客户端） | 个人世界各自本地权威；房主世界内客户端击杀小怪时，击杀者客户端与房主及在场其他客户端（均属真人）各自获得一份独立掷点的奖励并各自入自己的本地档案，客户端应用后上报，房主端属性快照与伤害结算更新一致；房主本地击杀时房主与在场客户端同样各自入档；奖励事件 ID 重复 RPC 不重复发放；客户端存档失败回滚且不改快照；离开/断线不补发；AI 队友无奖励 |
| S6-11 | 联机合成与快照同步 | 客户端在房主大世界经房主批准流执行 `Synthesize`，仅改自己的本地档案并上报新属性快照；房主端按新属性结算；客户端个人世界合成直接生效并上报；房主与客户端各自档案互不影响；副本内均被拒绝 |
| S6-12 | HUD、键位与界面回归 | 构建标识 `demo-s6`；击杀掉落多行提示显示正确；`B` 打开角色界面、`F4` 关闭、`T`/`P` 互斥与 S5 一致；不绑定不拦截 `Esc`；S1–S5 其余 HUD/面板行为不回归；1080p 安全区与 720p 不溢出（用户 PIE/渲染验收项） |
| S6-13 | 全量无头自动化与回归 | 编译通过；S6 单进程与 S6 联机全部 PASS 并输出断言统计/日志路径；S1/S2/S3/S4/S5 既有单进程/联机/房间脚本全部 PASS（仅按 3.1 同步表数/行数与 `Drops`/`Recipes` 行数断言；S5 宝箱按 `SourceType=Chest` 的 7 行断言保持有效；玩法与数值断言不变）；`-TrainGrantS5Kit` 保持原义 |
| S6-14 | 文档与验收记录 | 生成 `Docs/S6_大世界掉落与合成_内容与界面规格_v0.1.md/.docx/.pdf` 与 4 张线框 `Docs/assets/s6_*.png`、构建/校验脚本；验收记录（命令、日志路径、断言统计、偏差与未验证项）md/docx/pdf 生成；HANDOFF/S5 进度档更新下一步；未验证项（真实 PIE 键鼠/渲染/1080p·720p/音效/帧率/多客户端/真实磁盘满）列明 |

## 6. 实现顺序

1. **数据表与校验**：新增 `Recipes.csv` 4 行与 `FTrainRecipeRow`、`UTrainGameData` 查询与校验；`Drops.csv` 追加 8 行 `WorldKill` 与校验；同步 S2/S3/S4/S5 表数/行数断言；S6-01/S6-02 通过。
2. **击杀掉落规则**：实现 `TrainRollWorldKillReward`（按 `Drops.csv WorldKill` 掷点生成奖励结果与提示行）、本地应用函数（入包/货币/材料/溢出邮件/邮箱满回滚/存档失败回滚/幂等事件 ID）与 `[TrainDrop]` 日志；接入大世界小怪死亡回调与击杀归属判定（排除训练假人/副本/AI/非玩家）；S6-03/S6-04/S6-05 通过。
3. **合成数据操作**：`TrainGrowth` 新增 `Synthesize` 白名单与 `ExecuteGrowthOp` 实现、输入扣除、产物生成、消息与存档回滚、`[TrainGrowth] 合成` 日志；`-TrainS6Unit` 自测 S6-06/S6-07。
4. **合成页签 UI**：`STrainCharacterWidget` 扩为 5 页签（`0..4`）、`E 合成` 卡片与按钮状态、确认弹窗模态、`GetCharacterTab/SetCharacterTab` Clamp 同步、`F4` 层级与 `B`/`T`/`P` 互斥保持、HUD 构建标识 `demo-s6` 与击杀掉落提示；S6-08/S6-12 通过（真实输入/渲染由用户 PIE 验收）。
5. **联机同步与权威**：房主服务器掷掉落与 `ClientApplyWorldKillReward`/`ServerReportWorldKillRewardResult` RPC、客户端应用与回报、幂等事件 ID、快照上报；`Synthesize` 通过既有成长 RPC 流批准/执行；S6-10/S6-11 通过。
6. **自动化与全量回归**：新增 `TrainS6Test`（单进程，`-TrainS6Unit`，`Tools/ue/run_s6_unit_test.ps1`）与 `TrainS6RoomTest`（3 进程，`-TrainS6RoomRole=Host/Client/Observer`，`Tools/ue/run_s6_room_test.ps1`）以及 `Tools/ue/run_s6_regression.ps1`；复跑 S1–S5 全部既有脚本并修复回归；S6-13 通过。
7. **验收记录与文档**：生成 S6 验收记录（md/docx/pdf）、更新 `HANDOFF_CombatSliceB.md` 与 `S5_实现进度_暂停存档.md` 的下一步、present 给用户验收并等待 PIE 实机结果。实现中如需改变本规格的规则、字段、默认值或界面分区，先更新规格与线框并说明原因。

## 7. 已确认口径与修订记录（2026-12-26）

本规格按 D-14「先规格与线框」编写；第 1–8 项默认口径已由用户确认，其中第 2 项按用户 2026-12-26 要求修订为**大世界小怪被真人玩家击杀时世界内所有真人玩家均获得奖励**（不再仅击杀者本人）；已固化到 v0.1 作为实现与验收依据：

1. **切片拆分与范围**：S4 之后 M3 剩余项单独列为 S6（大世界击杀掉落与自动拾取、掉落经济、装备/宝石合成 P1），不改动 S1–S5 既有规则。**建议：接受，S6 只做上述三块。** 备选：把合成 P1 拆到 S7（但主文档 AC 中合成项将继续延后）。
2. **掉落来源与归属（已按用户修订）**：仅大世界 3 类小怪被真人玩家击杀时掉落；训练假人、副本内小怪/Boss、AI 队友/非玩家击杀不掉落；**掉落由世界内所有真人玩家共享：击杀发生时每名真人玩家（含击杀者本人、房主与在场客户端，不含 AI 队友与离线玩家）各获得一份独立掷点的奖励**，个人世界本地权威、房主世界由房主服务器为每人掷点并分别下发各自客户端。**按 3.2 执行。**
3. **掉落经济初值**：`Drops.csv` 新增 8 行 `WorldKill`（近战金币 8–14 + 训练碎片 1（60%）；远程金币 6–10 + 精华碎片 1（25%）+ 小概率宝石（8%）；突进金币 12–18 + 训练碎片 1–2（80%）+ 精华碎片 1（10%））。**建议：按 3.1 表执行（均为 Demo 起点，可后续调表）。** 备选：提高产出/提高宝石概率/增加装备掉落。
4. **自动拾取与溢出规则**：无地面掉落物；奖励直接入包/入账并显示 HUD 提示；装备/宝石装不下合并为 1 封 `掉落奖励（背包已满）` 邮件；背包与邮件均满时整次结算失败回滚，不扣任何东西。**建议：按 3.2 执行。**
5. **合成配方与产出**：4 条配方（2 装备 + 2 宝石），具体消耗/费用/产物见 3.1：装备合成产出固定定义、固定荣耀装等 10/12、词条等级 2 与插值词条值；宝石合成为同类互转（炎晶×2 + 合成材料×2 + 金币 100 → 霜晶，反向同理）。**建议：按 3.1 表执行。** 备选：装备合成只消耗 `SynthesisShard`（不消耗 `TrainingShard`）；宝石合成不消耗金币；4 条改 2 条。
6. **合成界面入口**：角色界面扩为 5 页签，新增 `E 合成` 页签 + `确认合成` 二次确认弹窗；不新增按键，不新增独立面板；所有配方一开始全部可见可用。**建议：按 3.3/3.6 执行。** 备选：在 `C 装备` 页加「合成」按钮打开弹窗列表（不加页签）。
7. **数据表与回归适配**：新增第 19 张表 `Recipes.csv`（4 行），`Drops.csv` 7→15 行，合计 19 表 98 行；档案 `schemaVersion` 保持 3、不新增持久化字段；S2–S5 回归仅同步表数/行数断言，玩法/数值断言不变。**建议：接受。**
8. **测试与开关**：新增 `-TrainS6Unit` 与 `-TrainS6RoomRole` 测试开关与对应脚本，不新增测试包开关（继续使用 `-TrainGrantS5Kit`）；S1–S5 回归继续传 `-TrainNoWorldMobs`。**建议：接受。**
