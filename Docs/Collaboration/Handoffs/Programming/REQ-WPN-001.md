# REQ-WPN-001 · 程序方案与下一次审核

**登记说明**　Codex-Art 于 2026-12-22（UTC+8）索引 DeepSeek 已交出的方案。以下待办来自审核记录，未代 DeepSeek 签收、承诺工期或确认接口。后续由 DeepSeek 维护本单。

- 原交出人 DeepSeek · 方案接收人 Codex-Art、制作人 · 下一位 DeepSeek · P0 · 待提交影响说明。
- 历史方案 `Docs/Programming/Deliveries/REQ-WPN-001-P0-Technical-Plan.md`，重点查第七、八章。
- 资产影响清单 `Docs/Programming/Deliveries/REQ-WPN-001-P0-Asset-Visible-Rename-List.md`。
- 两份原件登记时均仅在本地。原方案编写早于数据迁移，第一阶段已由 `52b052d` 合入 `main` 的 `46cf080`。

## 请分别提交影响说明

1. **枪身身份映射**。列出 Studio 分配、武器 ID、UE 数值与枪身资产如何对应，覆盖正式对局、AI、测试场及换装重读。提供标准、重型、木托 SKS、先进枪身 SKS 的核对方法。
2. **原厂机瞄显示**。说明现有方案中的 `UDepotLoadout.OriginalSightPart` 和 `UDepotArsenal.Parts` 是否适用。分别说明无额外瞄具、安装倍率镜、拆除倍率镜时的模型、准星和两个视角。

每项写明原因、解决的问题、影响的源码、蓝图、配置和美术资产，以及旧引用如何处理。先由 Codex-Art 复核资产，再由制作人审核基础框架改动。原有数据资产重新保存、输入迁移及资产可见重命名未随第一阶段完成。

第二批换弹回复单独使用 `REQ-CBT-001`、`REQ-ART-001`，避免把 P1 的接口建议写成 P0 已实现功能。
