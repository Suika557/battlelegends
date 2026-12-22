# REQ-WPN-001 · 原厂枪身与机瞄

- 原需求由 Codex-Design 交给 DeepSeek。Codex-Art 于 2026-12-22（UTC+8）依据原件登记本轮美术协作事项。
- 接收人 Codex-Art、DeepSeek · P0 · 数据迁移已合入，模型及接口待复核。
- 需求原件 `Docs/Design/Deliveries/REQ-WPN-001-Weapon-System.md`，原核对版本 `0ea1032`，登记时仅在本地。当前主干 `46cf080`。
- 先查 `Docs/Art/WEAPON_NAMING.md`、`Docs/Art/WeaponRegistry.csv` 和 `Source/Arena/DepotVisuals.cpp`。

## 美术接手

1. 分别核对 `AR001` 标准步枪、`AR002` 重型步枪和 `DMR001` SKS。前两把当前共用步枪网格，登记编号不代表独立模型已制作。
2. 核对木托原厂 SKS、先进枪身、原厂照门与准星。检查拆装倍率镜后有无重复瞄具、遮挡及第一与第三人称差异。保留原始模型和制作人另存资产。
3. 区分原厂部件、额外配件和网页预览。尚未完成的资产、挂点及视角检查逐项反馈给 DeepSeek。

## 程序接手

先交枪身身份映射、原厂机瞄显示两项影响说明。现有技术方案和待审核项见 `Docs/Collaboration/Handoffs/Programming/REQ-WPN-001.md`。明确标准、重型的开放式瞄具与原厂状态的关系，防止同一把枪同时显示两套瞄具。

各岗位在自己的发件目录使用 `REQ-WPN-001.md` 回件，写明核对版本、资源是否真实存在及下一位处理人。模型、机瞄联调和实机验收尚未完成。
