# 交接：战斗验证切片 B（致 ArpgGame）

- 交接日期：2026-12-23
- 目标会话：ArpgGame（同一工作区 `F:\UE_5.9\tutorial\train`）
- 当前状态（2026-12-23 更新）：**编码已完成；按 `Docs/游戏架构与框架方案_v0.2.md` 完成架构重构（BaseCharacter/BaseHero/BaseEnemy 继承树、玩家 ASC/属性集迁至 PlayerState、敌人自带 ASC、Ability/Equipment/Rune 组件、统一伤害管线、GameState Enemies 注册表），旧 `TrainCharacter.{h,cpp}` 已删除。无头编译通过；单进程冒烟 70/70；双进程无头联机复制测试服务器 32/32、客户端 39/39 通过。** 2–4 人 PIE、HUD 真实画面与鼠标/战斗按键手感、60 fps 与 10 分钟稳定性尚待用户 PIE 验收。详细实现与测试见 [`S1_验收记录.md`](./S1_验收记录.md)（3.5 节为本次架构重构回归）。无头联机测试可用 `powershell.exe -NoProfile -ExecutionPolicy Bypass -File 'Tools/ue/run_net_smoke.ps1'` 复跑。以下“编码尚未开始”“环境阻塞”等描述为交接时的历史记录，已过时（Git 已安装并初始化，UBT 在 `danger-full-access` 下可正常编译）。
- S2 状态（2026-12-23 追加）：按 `Docs/S2_数据与会话骨架_内容与界面规格_v0.1.md` 完成 S2 数据与会话骨架（12 张 CSV 数据表运行时加载、本地档案子系统、低/中/高画质档、启动/加入界面、个人世界与 Listen Server 最小会话闭环、队伍/会话面板、HUD F 区与入口提示）。无头验证全部通过：S2 单元测试 151/151（含 PIE 槽位自动档案用例）；S1 单进程冒烟 70/70；S1 联机冒烟 32/39；S2 会话流程房主 21 / 客户端 14；4 人满员 + 第 5 人拒绝、房主强杀、端口占用均通过。详见 [`S2_验收记录.md`](./S2_验收记录.md)、`Tools/ue/run_s2_session_test.ps1`、`Tools/ue/run_s2_room_test.ps1`。PIE 界面/2–4 人战斗交互与真实 FPS 仍未验证（尚无实测帧率数据）。
- PIE 档案修复（2026-12-23）：此前在 PIE 客户端（尤其非房主实例）`UTrainProfileSubsystem::Initialize` 时 `UE::GetPlayInEditorID()` 返回 -1，档案未解析，导致客户端提示“请选择或新建档案”、无法上报档案、无法主动离开/结束队伍、被移出后无法再创建队伍。现改为世界就绪后在 `UTrainSessionSubsystem::WorldReady`、`ATrainGameMode::BeginPlay/PostLogin`、`ATrainPlayerController::BeginPlay` 中调用 `ResolveStartupProfile(World)`，按 `FWorldContext::PIEInstance`（包名 `UEDPIE_<id>_` 兜底）自动分配/复用 `PIE-0..PIE-3`；本地档案 ID 在单人/房主/客户端均上报 `PlayerState`。请在 PIE 中复测：客户端应自动得到自己的 `PIE-<id>` 档案，按 F 可创建队伍，T/Esc 面板内可主动离开/结束队伍，被移出后可自行创建队伍。
- S3/S4 状态（2026-12-25 追加）：S3 联机模型与组队（房主存档共享进度、档案 v2、虚影代理、本地模拟组队平台、AI 队友与相互复活、第 13 张表 `Companions.csv`）与 S4 副本与 Boss 验证切片（15 张 CSV 表、定位与准备校验、大世界 3 类小怪/复活点/障碍、3 波副本/检查点/团灭/超时、2 只 Boss 招式/预警/破韧/虚弱、倒地救援/自救/大世界死亡 F 复活、荣耀装等修正、通关宝箱/钥匙/邮件/手动退出与中途放弃、HUD/面板增补）均已实现。2026-12-25 首次无头验证全部通过（合计 855 条断言）；2026-12-26 按用户 PIE 复测完成 3 轮修复后最终验证：S4 单进程 196/196；S4 联机 3 进程 183/183（HOST 141/141、CLIENT 38/38、REJECTED 4/4）；S1 单进程 71/71、S1 双进程 32/32 与 39/39；S2 单元 163/163、会话 22/22 与 15/15、Room/Kill/Busy 全通过；S3 单元 91/91、联机 23/23、10/10、3/3、4/4（日志见 `Saved/Tools/`：`build_s4_fix5.log`、`s4_unit_final.out`、`room_final.out`、`s4reg_*.log`、`reg_*.out`）。详见 [`S4_验收记录.md`](./S4_验收记录.md)、`Docs/S4_实现进度_暂停存档.md`、`Tools/ue/run_s4_unit_test.ps1`、`Tools/ue/run_s4_room_test.ps1`；S1–S3 回归需带 `-TrainNoWorldMobs`（已写入各脚本与 `Saved/Tools/run_s4_regression.ps1`）。
- S5 状态（2026-12-26 完成编码与无头验证）：按 [`S5_装备与角色养成_内容与界面规格_v0.1.md`](./S5_装备与角色养成_内容与界面规格_v0.1.md)（v0.1，已按用户确认内容实现；5 张线框 `Docs/assets/s5_*.png`、构建/校验脚本 `Docs/tools/build_s5_spec_doc.py`、`make_s5_wireframes.py`、`verify_s5_spec_doc.py`）完成数据表 18 张 86 行、档案 v3 与迁移、`TrainGrowth.h/.cpp` 养成逻辑、5 槽装备/2 套套装/宝石/铭文/武器/技能/流脉/天赋、19 项属性与伤害公式接入、荣耀装等与真实宝箱奖励、分解/背包/邮件、`TrainCharacterUI.h/.cpp` 角色界面四页签与邮件视图、Esc/F4/T/P 面板互斥、联机快照同步与副本只读。无头验证全部通过：S5 单进程 358/358、S5 联机 3 进程 123/123（HOST 75、CLIENT 44、REJECTED 4）、S1–S4 全量回归 905/905，合计 1386 条断言 0 失败（日志 `Saved/Tools/s5_unit_test.log`、`s5_room_*.log`、`s5reg_*`；脚本 `run_s5_unit_test.ps1`、`run_s5_room_test.ps1`、`run_s5_regression.ps1`）。详见 [`S5_验收记录.md`](./S5_验收记录.md)、`Docs/S5_实现进度_暂停存档.md`。M3 剩余部分（大世界掉落与自动拾取、击杀掉落经济、装备/宝石合成 P1）建议列为 S6，另行出规格；真实 PIE/鼠标键盘交互/1080p·720p 布局/渲染/音效/帧率与第 4 节未验证项仍需用户实机验收。S5 已完成项已随提交 `d8172cc` 入库，角色界面打开键按项目红线改为 `B`、黑色按钮文字改为浅色，S5 单测与联机/全量回归通过。
- S6 状态（2026-12-26 完成编码与无头验证）：按 [`S6_大世界掉落与合成_内容与界面规格_v0.1.md`](./S6_大世界掉落与合成_内容与界面规格_v0.1.md)（v0.1 已确认 · 全员掉落修订，`Docs/S6_大世界掉落与合成_内容与界面规格_v0.1.docx/.pdf`、4 张线框 `Docs/assets/s6_*.png`、构建/校验脚本 `Docs/tools/build_s6_spec_doc.py`、`make_s6_wireframes.py`、`verify_s6_spec_doc.py`，校验 21 页/4 图/7 章通过）完成：数据表 19 张 98 行（新增第 19 表 `Recipes.csv` 4 行，`Drops.csv` 7→15 行，`WorldKill` 8 行）、`TrainDrop.h/.cpp`（大世界 3 类小怪被真人击杀时世界内所有真人玩家各自独立掷点入档、逐条获得提示、背包满溢出 1 封「掉落奖励（背包已满）」邮件、背包与邮件均满整体回滚、存档失败回滚、事件 ID `WorldKill:<ProfileId>:<SpawnId>:<KillSeq>` 幂等）、房主服务器权威结算并对在场客户端走 `ClientApplyWorldKillReward`/`ServerReportWorldKillRewardResult` RPC、`TrainGrowth` 新 op `Synthesize` 与 `CanSynthesize`、角色界面第 5 页签 `E 合成` 与确认合成弹窗、HUD `demo-s6`、回归适配（表数/行数 19 表 98 行、S4 击杀计数器适配 WorldKill 事件）。无头验证全部通过：S6 单进程 229/229（`-TrainS6Unit`）、S6 联机 3 进程 138/138（HOST 64/64、CLIENT 66/66、OBSERVER 8/8，`-TrainS6RoomRole=Host/Client/Observer`）、S1–S6 全量回归 1754 条断言 0 失败（脚本 `Tools/ue/run_s6_unit_test.ps1`、`run_s6_room_test.ps1`、`run_s6_regression.ps1`，日志 `Saved/Tools/s6_unit_test.log`、`s6_room_*.log`、`s6reg_*`、`s6_regression.out` 中 `OVERALL = True`）。详见 [`S6_验收记录.md`](./S6_验收记录.md)。不升 schemaVersion 3、不新增按键、不绑定不拦截 `Esc`。S6 改动尚未 git 提交（按规则等待用户明确要求）；真实 PIE/鼠标键盘交互/1080p·720p 布局/渲染/音效/帧率与第 4 节未验证项仍需用户实机验收。
- 仍未验证（需用户 PIE 实机验收）：真实 PIE/独立进程的鼠标键盘界面交互（含 Listen Server 房主端 F4 关闭面板、客户端跨图重连、端口重绑后的实际重连、AI 移动位移观感）、真实渲染画面与 Boss 地面范围指示、1920×1080 与 1280×720 布局、正式音效、游戏帧率与性能（无头命令 `-nullrhi` 无 GPU 数据）。
- 权威顺序：**本文件与用户最新确认的 Q1-B 范围** ＞ `Docs/四人联机ARPG_需求方案_v0.4.md`（长期需求基线） ＞ `Docs/首个战斗切片_内容与界面规格_v0.1.md`（旧单机版本，冲突处已作废）。

---

## 1. 必读文件

按这个顺序读，读完再动手：

1. [`agent.md`](../agent.md)：项目唯一硬规则是**默认使用无头模式**（`UnrealEditor-Cmd.exe`、命令行自动化等），**不要使用 unrealMCP**；只有用户明确要求时才用 unrealMCP。
2. [`Docs/四人联机ARPG_需求方案_v0.4.md`](./四人联机ARPG_需求方案_v0.4.md)：项目长期基线，含已确认的 D-01～D-16、FR/NFR/AC 与数值规则。需要核对规则时读它；本轮不要实现整份文档。
3. [`Docs/首个战斗切片_内容与界面规格_v0.1.md`](./首个战斗切片_内容与界面规格_v0.1.md)：旧的第一切片规格，**单人、含 Q/E/R/T、无网络**，只在数值和 HUD 布局上作参考。它必须按 Q1-B 更新为 v0.2。
4. [`Docs/assets/hud_s1_wireframe.png`](./assets/hud_s1_wireframe.png)：旧 HUD 线框。信息分区 A～E 可参考，但图中包含 E/R/T 和终极技能槽，v0.2 需要删减。
5. 工具脚本（只在更新文档时用）：`Docs/tools/first_slice_body.md`、`Docs/tools/build_first_slice_doc.py`、`Docs/tools/verify_first_slice_doc.py`、`Docs/tools/make_hud_wireframe.py`。

---

## 2. 用户最新确认的范围：Q1-B

用户原话是“这段也按照你说的做”，即接受下面这条推荐路径。不要重新询问这些已定范围。

### 必须做

- 在现有 UE 5.9 工程中，用 C++ 实现 **GameMode + 第三人称角色**：可见的占位角色、移动、越肩相机。
- 接入 **GAS** 与 **Enhanced Input**，战斗逻辑使用 **服务器权威**。
- 自动锁敌、普攻（鼠标左键）、闪避（Shift 或鼠标右键）、闪避耐力消耗与短暂无敌帧、闪避成功后的闪避攻击、冷却。
- **一个 Q 主动技能**。这是对 Q3 的确认：保留 Q，先沿用旧规格的 **6 秒冷却、250 固定伤害**；不做 E、R、T。
- 一个会周期性攻击的**训练假人**。
- **调试 HUD**（不是正式 UMG；可用 C++ 绘制）。旧的 F1/F2/F3 调试开关和 A～E 分区可参考，但只保留与 B 范围有关的内容。
- **2–4 人 PIE 的状态复制验证**。目标不只是“单人能跑”。

### 明确不做

- 终极技能、E/R/T、破韧/韧性、倒地与复活、UMG、存档、队伍、副本入口、掉落/宝箱、结算。
- 账号、平台邀请、专用服务器、匹配、任务、商店、个人大世界/房主大世界切换（这些属于后续切片或长期文档，不在本轮）。
- 不要按 Q1-C 的范围加内容，也不要顺手把 v0.4 全实现。

### 之后才做的整理

1. 先按 Q1-B 把 `Docs/首个战斗切片_内容与界面规格_v0.1.*` 更新为 **v0.2**（保留 v0.1 作历史），同步改 HUD 线框。
2. 更新完成后继续编码；用户已经确认 B 范围，不需要再为已确认项停下来重问。

---

## 3. 已确认的合作方式

- **分阶段实现**；每步保持可编译，逐步验证。
- **C++ 为主**；Blueprint/UMG 只做轻量资产装配。本轮 B 范围不要新增 UMG 功能。
- **允许直接改工程配置，并用无头工具验证**（UBT、`UnrealEditor-Cmd.exe`、无头自动化/地图命令）。
- **禁止操作图形窗口**：不打开 Rider、不启动会占焦点的 UE 编辑器、不用 unrealMCP。需要图形界面时由用户执行。
- **Git**：用户已同意初始化 Git，并按里程碑提交；目前被环境阻塞（见第 5 节）。可用后按“一个已验证的步骤一个提交”执行，不要主动强推或重写历史。
- **局部歧义**：按默认值推进并记录；影响范围或规则的变更先问用户。
- **测试分工**：
  - ArpgGame：写 C++、跑 UBT 编译、跑无头逻辑测试、准备启动/测试步骤与预期结果。
  - 用户：在 Rider 中执行 PIE，检查画面、操作、2–4 人状态复制并反馈结果。
  - 两边都通过才可宣称本阶段完成；没有用户 PIE 结果时，不要报“完成”。
- **地图分工**：由 ArpgGame 用无头编辑器脚本生成最小灰盒地图 `/Game/Dev/L_CombatGym`；生成失败再退回现有 `Content/TrainFX/Cube/L_CubeScene.umap`。不要先让用户手做地图。

---

## 4. 工程基线

- 工程：`F:\UE_5.9\tutorial\train\train.uproject`，Unreal Engine 5.9。
- 模块名：`train`，源码只有：
  - `Source/train/train.Build.cs`
  - `Source/train/trainGameModeBase.h`
  - `Source/train/trainGameModeBase.cpp`（空 GameModeBase）
  - `Source/train/train.h/.cpp`
- `train.Build.cs` 当前依赖只有 `Core`、`CoreUObject`、`Engine`、`InputCore`；没有 GAS、Enhanced Input、UMG 等模块。
- `train.uproject` 当前只启用了 `ModelingToolsEditorMode` 插件。
- `Config/DefaultEngine.ini` **没有配置默认地图和默认 GameMode**；GAS 与地图都需要接入。
- 默认渲染设置偏高端（Lumen、VSM、Substrate、RayTracing 等）；目标验收硬件按 v0.4 的 D-16：RTX 3060 / 16 GB / 1080p 60 fps，开发机较弱时可用低画质，最终需在目标机复测。
- 内容资产只有 `Content/TrainFX`（特效展示）和 `Content/ExtractedUI`（参考贴图）。没有可用的战斗地图。`Content/TrainFX/Cube/L_CubeScene.umap` 仅作为生成地图失败时的备用点。
- 资产规则：`ExtractedUI`、`TrainFX` 仅在**内部参考**使用；公开或可分发构建只使用授权明确、原创、CC0 或已购买资源；P0 允许灰盒/引擎默认占位，不能把未确认授权的资源带入发布物。
- 没有 `AGENTS.md`，只有根目录的 `agent.md`。
- 没有 `.git`。

---

## 5. 已知环境阻塞（尚未解决）

这两条必须如实带给 ArpgGame；不要假装基线已经通过。

### 5.1 Git 不可用

- 工程没有 `.git`。
- `git --version` 找不到命令；常见安装路径中也没有找到 Git。
- 因此“初始化 Git + 按里程碑提交”目前无法执行。需要先安装 Git、让它在 PATH 中可用，或找到可用的 Git 后再初始化。不要伪造提交。

### 5.2 UBT 基线编译被沙箱拒绝

已执行的命令与结果：

```text
Build.bat trainEditor Win64 Development -Project=F:\UE_5.9\tutorial\train\train.uproject -WaitMutex -FromMsBuild
```

- 结果：退出码 1，没有给出编译错误；实际是 UBT 无法写日志备份。
- 直接调用 bundled dotnet + `UnrealBuildTool.dll` 后看到：

```text
System.UnauthorizedAccessException: Access to the path 'C:\Users\19616\AppData\Local\UnrealBuildTool\Trace-backup-2026.12.21-08.06.08.uba' is denied.
```

- 加 `-Session=local` 后，trace 问题绕过，但换成：

```text
UnauthorizedAccessException: Access to the path 'C:\Users\19616\AppData\Local\UnrealBuildTool\Log-backup-2025.03.21-04.31.35.txt' is denied.
```

- 再加 `-NoLog` 后，UBT 把该调用当作递归调用，报：

```text
UBA executor is not expected to be invoked from a recursive UBT call.
```

- 结论：**`-Session=local` / `-NoLog` 不是解决方案**。需要让 UBT 对 `%LOCALAPPDATA%\UnrealBuildTool` 有写删权限（例如用户批准更宽的文件访问，或在沙箱外的终端运行构建），或改用等价且被允许的日志路径方案。解决前无法声称 C++ 改动可编译。

当前没有后台任务、没有运行中的构建，也没有打开 GUI。

---

## 6. 旧规格仍需沿用的默认值

下面这些来自 S1 v0.1 的单机建议，用户本次确认的是 Q1-B 范围与分工，**未逐条重新确认**；可以继续作为初始配置，但应在 v0.2 规格里标明是默认值，改动时记录。

| 项目 | 旧规格默认值 |
|---|---|
| 移动速度 | 500 cm/s；越肩相机，FOV 90（70–100 可调） |
| 自动锁敌 | 假人存活且在 20 m 内时自动选中；目标死亡后清空 |
| 普攻 | 鼠标左键；100 伤害；同一目标间隔 0.6 s |
| Q 主动技能 | 250 伤害；6 s 冷却（本轮已确认保留 Q 和此初始值） |
| 闪避 | Shift 或鼠标右键；消耗 25 耐力；0.3 s 无敌帧；耐力 100，停手 1 s 后每秒恢复 20 |
| 闪避攻击 | 闪避成功后 3 s 内，仅第一次鼠标左键普攻变为闪避攻击 130；该次攻击触发后状态立即结束，未触发则 3 s 自动结束（不叠加；E/R/T 本轮不做） |
| 命中距离 | 普攻与 Q 共用 4 m 简化判定 |
| 训练假人 | 10000 生命；玩家在 3 m 内时每 5 s 攻击一次；1.0 s 前摇；命中造成 50 伤害 |
| 调试 HUD | 目标生命、自机生命/耐力、Q 冷却、闪避攻击状态、事件日志、F1/F2/F3 调试开关（无终极槽） |

不要把这些默认值当成用户已逐条确认的范围。与 Q1-B 冲突时以 Q1-B 为准。

---

## 7. 旧 S1 v0.1 与 Q1-B 的冲突清单

更新 v0.2 时必须改掉：

1. 旧规格是单人 PIE；**B 要求 2–4 人 PIE 状态复制**。
2. 旧规格没有要求 GAS；**B 要求接入 GAS 并服务器权威**。
3. 旧规格包含 Q/E/R/T 四个技能与终极能量条；**B 只保留 Q，不做 E/R/T/终极**。
4. 旧规格没有网络权威和多人 HUD 语义；**B 需要为每个客户端显示自机状态，同时共享假人的服务器权威状态**。
5. 旧规格里的“倒地/复活”调试行为不属于 B；不要把它扩展成完整复活系统。

其余数值规则（固定伤害、无元素/暴击/破防/追击等）如果没有新的用户指令，可以继续沿用，但需在 v0.2 中写清楚这是 S1 的收窄默认，不是长期规则。

---

## 8. 开工顺序建议

1. 读完本文件与第 1 节列出的文档。
2. 处理第 5 节的两个环境阻塞，至少让 `trainEditor` 基线编译成功；能初始化 Git 就初始化并做基线提交。
3. 把 `Docs/首个战斗切片_内容与界面规格_v0.1.*` 更新为 v0.2（Q1-B），更新 HUD 线框，并跑 `Docs/tools/verify_first_slice_doc.py`。
4. 按小步实现并每次编译：
   - GameMode + 第三人称角色 + 相机；
   - Enhanced Input；
   - GAS 属性/技能/冷却/效果；
   - 普攻、自动锁敌、闪避与闪避攻击；
   - 训练假人；
   - 调试 HUD；
   - 2–4 人复制验证支持。
5. 增加并运行无头测试/验证；编译失败或被阻塞时如实汇报，不要先让用户开 PIE。
6. 编译与无头测试通过后，给用户一份可直接照做的 Rider PIE 验收清单（启动方式、2–4 客户端步骤、每步预期、需要回传的日志/截图），再等待用户反馈。

---

## 9. 不要做

- 不要用旧 S1 v0.1 的单人范围直接开工；不要实现 E/R/T/终极。
- 不要用 `unrealMCP`，不要操作或抢占 Rider/UE 图形窗口。
- 不要把 `-Session=local` / `-NoLog` 当作 UBT 修复方案；它们已经导致新的错误。
- 不要使用未确认授权的 `Content/ExtractedUI` 或 `Content/TrainFX` 资源进入可分发构建。
- 不要在没有编译结果、没有无损测试、没有用户 PIE 结果时宣称切片完成。
- 不要擅自把范围扩到队伍、副本、存档、账号、商店、大世界等 B 之外的内容。

---

## 10. 给 ArpgGame 的首条消息

```text
先读 Docs/HANDOFF_CombatSliceB.md 和里面列出的文件。按交接文件执行：范围以 Q1-B 为准，旧 S1 v0.1 与它冲突处已作废，开工前先把它更新成 v0.2。先处理交接文件第 5 节的环境阻塞并跑通基线编译，不要打开 UE/Rider/graphical UI，也不要用 unrealMCP。需要我在 PIE 里操作时，先给我完整步骤、预期结果和要回传的证据。
```
