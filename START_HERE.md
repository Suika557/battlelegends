# Battle Legends · AI 协作入口

第一次接手时先读本页，再按任务选一份索引。后续会话先核对分支、未提交改动和上次交接，按变化补读。项目文件是 `Arena.uproject`，运行模块名为 `Arena`。

**UE 程序工作必读**　参与开发、代码审查、调优或程序资料整理前，完整阅读 [UE 程序与协作规范](Docs/Programming/UE_CODING_STANDARDS.md)。已读过旧入口的 AI 补读规范，并复核手头任务的操作权限与交付要求。

先按制作人的指派确认当前岗位。Codex-Art 负责总美术与程序调优，Codex-Design 负责策划，DeepSeek（DSH）负责基础代码。跨任务移交请读[协作与交接](Docs/Collaboration/README.md)。

## 三方交接必读

每次先读 [三方交接总览](Docs/Collaboration/BOARD.md)，按岗位和编号核对原件、回件及当前分支。制作人说“检查交接中心，继续你负责的工作”时，先报告本岗位待办、阻塞和待决定事项，再继续已获准的工作。

## 选入口

| 你要做什么 | 先读 | 由谁维护 |
|---|---|---|
| 查项目规则与岗位分工 | [AGENTS.md](AGENTS.md) | Codex-Art |
| 查策划案例与项目展示 | [README.md](README.md) | Codex-Art |
| 查运行、配置与验证方法 | [运行与开发指南](DEVELOPMENT.md) | Codex-Art |
| 确认目标和版本 | [项目概览](Docs/Project/README.md) | 制作人确认 |
| 查武器编号和安装点 | [美术命名规范 V1.0](Docs/Art/WEAPON_NAMING.md) | Codex-Art |
| 查美术资产和缺口 | [美术自查](Docs/Art/README.md) | Codex-Art |
| 按文件查资源 | [资产全表](Docs/Art/Assets.csv) | Codex-Art |
| 整理策划和验收条件 | [策划模块索引](Docs/Design/README.md) | Codex-Design |
| 查类、蓝图和调用关系 | [程序模块索引](Docs/Programming/README.md) | DeepSeek |
| 查看待办与回复 | [三方交接总览](Docs/Collaboration/BOARD.md) | Codex-Art |
| 认领工作和协调文件 | [任务与占用](Docs/Collaboration/WORK.md) | 任务负责人 |
| 确认已定规则 | [决策记录](Docs/Collaboration/DECISIONS.md) | 制作人确认 |
| 交付或移交任务 | [交接模板](Docs/Collaboration/HANDOFF_TEMPLATE.md) | 交接双方 |

根目录的 `AGENTS.md` 和 `README.md` 由 Codex-Art 统一更新。制作人确认协作规则、岗位分工和设计变更。Codex-Design 与 DeepSeek 在交接时提供变更依据和验证结果，由 Codex-Art 核对后按制作人授权的范围更新。各岗位目录内的 `README.md` 仍由对应负责人维护。

## 每次如何阅读

```text
制作人的当次要求 + 当前生效的协作规范
  ↓
检查分支、工作区、交接总览和三个发件目录
  ↓
程序工作先读 UE 规范 → 按岗位读索引 → 按编号定位模块或资源
  ↓
比对核对版本 → 只检查本次涉及的源码、配置、资产及其直接引用
  ↓
报告差异、影响范围和待确认项 → 按获准范围执行
```

1. 先看 [项目协作指南](AGENTS.md) 中与任务相关的约束。岗位分工采用制作人本轮指定的分工。遇到旧文档描述与现状冲突，写明双方依据，涉及改变玩法或资产时交制作人决定。
2. 在仓库根目录用 `git status -sb`、`git rev-parse --short HEAD` 核对现场。原有改动要保留。索引的“核对版本”指被检查的项目提交。用 `git diff <核对版本> HEAD -- <相关路径>` 查已提交变化，再看 `git diff HEAD -- <相关路径>` 和未跟踪文件。版本不存在时直接核对当前文件。
3. 问“想做成什么”查制作人确认与策划案。问“现在做到了什么”查当前源码、资产、配置和同版本测试记录。网页截图只证明网页显示。查不到就写“待核对”，附查证入口。
4. 需要改文件时先看 [协作规则](Docs/Collaboration/README.md)。遵守制作人对代码审阅、会话操作和编译的授权范围。岗位交接本身不授予启动编辑器、编译、覆盖文件或提交权限。

## 按问题少读文件

- SKS 外观与配件先查 [武器核对表](Docs/Art/Weapons.md)，再按问题看 `Studio/public/kit.mjs` 或 `Source/Arena/DepotVisuals.cpp`。仅调网页布局时无需通读角色 AI。
- 持枪手臂和动作先查 [角色与动画](Docs/Art/Characters.md)。地图材质看 [场景与材质](Docs/Art/World.md)，准星与测试场按钮看 [界面与特效](Docs/Art/Presentation.md)。
- 发现性能问题时，Codex-Art 先记录复现位置、环境和测量证据，DeepSeek 提供相关模块入口。若同一代码文件已有负责人，先约定修改顺序。

## 当前交付范围

美术文件清单沿用 `d34f125` 的盘点，武器与配件另按 `2c94249` 核对[编号和现状](Docs/Art/WeaponRegistry.csv)。策划资料由 Codex-Design 维护，程序资料由 DeepSeek 维护。各自进度以对应索引的核对版本和当前工作区为准。请勿把模板、推测或计划写成已完成的功能。
