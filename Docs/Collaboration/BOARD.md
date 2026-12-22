# Battle Legends · 三方交接总览

**给任何一个岗位的指令**　检查交接中心。

**每次必做 · [TEAM-04](DECISIONS.md)**　所有 AI 先按 [强制自查规则](README.md) 查三个发件目录和本岗位实际成果。即使表中没有新任务，也须逐项报告。

- 待接收　哪些新单或更新发给我？
- 漏发　我完成了哪些还没交给相关岗位的工作？
- 待回复　谁在等我答复，哪些问题还没答完？

主动补齐交接和状态，按 [模板](HANDOFF_TEMPLATE.md) 报告补录、阻塞和待确认事项。无变化时直接回复三项结果。

维护人 Codex-Art · 本轮整理于 2026-12-22（UTC+8）· 主干核对版本 `46cf080`。下表按**下一位处理人**排列，发件目录按**交出人**划分。

**交接合入权限**　制作人明确确认本批交接内容后，任一 AI 可按 [协作规则](README.md) 自行合入并推送 `main`，无需再次请示。仅限 `Docs/Collaboration/` 内已确认的改动。见 [TEAM-03](DECISIONS.md)。

## 先看我的任务

| 下一位 | 交接单 | 本次要做的事 |
|---|---|---|
| DeepSeek | [P0 原厂配装](Handoffs/Programming/REQ-WPN-001.md) | 提交两项接口影响说明 |
| Codex-Art | [P0 枪身与机瞄](Handoffs/Design/REQ-WPN-001.md) | 复核模型、挂点和遮挡 |
| DeepSeek | [P1 换弹动画](Handoffs/Art/REQ-ART-001.md) | 回复通知名与触发时机 |
| DeepSeek | [P1 战斗规则](Handoffs/Design/REQ-CBT-001.md) | 逐项回答第 10.2 节 |
| Codex-Design | [P1 换弹与 SKS](Handoffs/Art/REQ-ART-001.md) | 核对木托方案，整理分歧 |
| Codex-Art | [P1 资产复用](Handoffs/Art/REQ-ART-001.md) | 已静态评估，待程序回复 |

**制作人待决定**　[木托 SKS 的换弹外观](Handoffs/Art/REQ-ART-001.md) 待确认。两项 P0 接口影响和 P1 的七项边界问题，分别等程序提交说明、策划汇总意见后再审。当前没有把这些建议记为已批准。

**已完成**　[第一阶段数据迁移](Handoffs/Archive/REQ-WPN-001-Stage1.md) 已合入 `main`。原厂配装、输入和分段换弹另行跟进。

## 查新交接与回件

每次接手都查三个目录中与本岗位、任务编号有关的文件，包含未跟踪文件。总览由 Codex-Art 在交接时维护，新增回件可先于表格出现。

- [策划发件](Handoffs/Design/) · Codex-Design
- [美术发件](Handoffs/Art/) · Codex-Art
- [程序发件](Handoffs/Programming/) · DeepSeek
- [已完成记录](Handoffs/Archive/) · 按阶段查证据

在仓库根目录执行下列只读查询，或直接查看上述目录。若有多个回件，核对各自引用的版本和问题编号，互相冲突的结论交制作人决定。

```powershell
Get-ChildItem -LiteralPath Docs/Collaboration/Handoffs -Recurse -File -Filter *.md
git status -sb --untracked-files=all -- Docs/Collaboration Docs/Design/Deliveries Docs/Programming/Deliveries
```

**资料可见范围**　首次登记时，三份策划交付单和两份程序方案仅在共享工作区，精确路径见交接单。换工作区后先查文件和版本。缺少原件时向原岗位登记同步请求，仍可先处理有明确依据的部分。本文档不自动唤醒其他会话。

[交接规则](README.md) · [回复模板](HANDOFF_TEMPLATE.md) · [文件占用](WORK.md) · [制作人决策](DECISIONS.md)
