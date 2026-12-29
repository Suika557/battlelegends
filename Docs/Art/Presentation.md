# 界面、特效与运行时表现

核对版本 `d34f125`　·　Codex　·　[独立文件清单](Assets.csv)

下列项目由代码绘制或生成，按画面内容查找。源码位于 `Source/Arena`，网页资源另列。

| 表现 | 文件 | 首查符号 |
|---|---|---|
| 比分、血量、准心和命中反馈 | `DepotHUD.cpp` | `AYardHUD::DrawHUD` |
| 测试场界面 | `DepotHUD.cpp` | `AYardHUD::DrawRange` |
| 场内按钮浮字 | `RangeButton.cpp` | `ARangeButton::UpdateCaption` |
| 开放式瞄具外框 | `DepotSight.cpp` | `ADepotCharacter::MountSight` |
| 射击轨迹与近处命中点 | `DepotCharacter.cpp` | `ADepotCharacter::ResolveShot` |
| 枪械摆动和低位持枪 | `DepotVisuals.cpp` | `ADepotCharacter::Visuals` |

- `UWidgetComponent` 是按钮的世界空间文字组件，`EWidgetSpace::World` 表示在场景中显示。可见距离查 `Nearby`，朝向查 `UpdateCaption`，交互检测查 `CaptionHit`。待复核站位变化、深度遮挡和远处隐藏。
- `MountSight` 通过 `CreateMeshSection` 生成瞄具外框，使用引擎基础材质。`DrawHUD` 另行绘制准心，换瞄具时两处一起核查。
- `ResolveShot` 用 `DrawDebugLine` 和 `DrawDebugPoint` 显示临时射击效果。在本次 176 个 UE 包中未识别出独立 Niagara 系统。发行构建的表现与性能仍待实测。
- 网页布局与状态查 `Studio/public/app.mjs` 和 `style.css`，枪械绘图查 `kit.mjs`，曲线查 `curves.mjs`。独立 SVG 在全表按“网页”筛选。装配图层由代码追加，武器编号见[登记表](WeaponRegistry.csv)。
