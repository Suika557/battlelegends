# 武器与配件对照

实现核对 `2c94249`　·　Codex-Art　·　[按名称查路径与引用](Assets.csv)

先查[命名规范 V1.0](WEAPON_NAMING.md)和[编号登记表](WeaponRegistry.csv)。本页记录当前分支的实际资源和调用位置。编号对应的独立模型与挂点需另行验收。

| 枪身 | 网页侧视图 | UE 首查资源 |
|---|---|---|
| AR001 标准步枪 | `rifle.svg` | `DA_Infantry` |
| AR002 重型步枪 | `heavy.svg` | `DA_Heavy` |
| DMR001 SKS 木托 | `sks.svg` | `DA_SKS`、`SM_Basic` |
| DMR001 + BDY001 | `sks-advanced.svg` | `DA_Kit`、`SM_Advanced` |

网页文件在 `Studio/public`。UE 武器配置在 `Content/FPS/Data`，共享部件在 `Content/FPS/Kit`。`DA_Rapid` 为保留的旧配置。`BP_TrainingRange` 包中能查到 `DA_Infantry`、`DA_SKS`、`DA_Heavy`。

```text
网页　武器和已选配件 → platform / advanced → profile → 枪身 SVG 和附加图层
游戏　配置和配件标识 → MountRifle → FirstGun 或 WorldGun
```

## 看到的枪不同时先查哪里

1. `Studio/public/model.mjs` 的 `platform` 选基础枪型，`advanced` 检查先进枪身，`openSlots` 定可用槽位。`Studio/public/kit.mjs` 的 `profile` 叠加配件。网页标准与重型各固定一张图。
2. `Studio/default.json` 中 SKS 的 `equipped` 为空。木托版仅开放枪口、瞄具。选先进枪身后有七个常规槽位，前后握把独立，枪身另列。
3. 在 `2c94249`，`Source/Arena/Yard.cpp` 的 `AYardMode::LoadStartupBalance` 先读 `Studio/default.json`，正常游戏再应用有效个人配置。三把枪原厂的 `equipped` 均为空。`UDepotWeapon::Configure` 已移除 SKS 六件套预设。数值和实际显示要分别核对。
4. `Source/Arena/DepotVisuals.cpp` 中 `ADepotCharacter::MountRifle` 负责第一、第三人称挂载。标准与重型的配置包均指向 `SKM_DepotRifle`。战术托还涉及 `Original`、`WithoutStock` 和 `SKM_Stockless`。
5. `Tools/BuildKit.py` 中 `Action` 含弧形弹匣，`Basic` 与 `Advanced` 共用主体生成段，`Butt` 单独生成。基础组合与网页一体木托、短弹仓有差异。`Advanced` 与 `Tactical` 独立，不能从沙色图推断战术托已安装。只读核对无需运行重建脚本。

## 有游戏装配入口的配件

| 网页标识 | 部件 | UE 网格 |
|---|---|---|
| `Advanced` | SKS 先进枪身 | `SM_Advanced` |
| `Long` | SKS 长枪管 | `SM_Long` |
| `Vertical` | 垂直前握把 | `SM_Vertical` |
| `Tactical` | 战术枪托 | `SM_Tactical` |
| `Flash` | 消焰器 | `SM_Flash` |
| `Zoom37` | 3–7 倍镜 | `SM_Zoom37`、`SM_Ocular` |

`DA_Kit` 为共享清单，`M_Kit` 为部件材质。基础组合还涉及 `SM_Action`、`SM_Basic`、`SM_Barrel` 和 `SM_Butt`。以上为静态接入证据。

## 仅找到网页外观映射的配件

`Studio/public/model.mjs` 在 `previews` 中登记下列标识。当前 `Source/Arena/DepotWeapon.cpp` 校验 `preview`，仅把非空 `visual` 写入 `FDepotStats::Parts`。

| 标识 | 网页部件 | 核对重点 |
|---|---|---|
| `Brake` | 制退器 | 与消焰器分开 |
| `Short` | 短枪管 | 枪口位置 |
| `Rubber` | 橡胶后握把 | 与前握把独立 |
| `Light` | 轻型枪托 | 原托隐藏 |
| `Extended` | 扩容弹匣 | 换弹动作 |
| `Dot` | 红点与轻量瞄具 | OPT001 与 OPT003 分开登记 |

v2 原样保留前后握把。旧配置恢复查 `Studio/public/model.mjs` 的 `upgrade` 和 `Source/Arena/DepotWeapon.cpp` 的 `Parse`。数值生效和出现独立游戏模型分开验收。

## 瞄具与验收

`Content/FPS/Models/SKM_OriginalSights.uasset` 已保留。`MountRifle` 在未选择倍率镜时调用 `MountSight`，后者在 `Source/Arena/DepotSight.cpp` 根据 `OpenSight` 创建外框。准心绘制另查 `Source/Arena/DepotHUD.cpp`。网页默认机瞄不能证明游戏已挂载该资产。

目标为三把枪原厂只显示机瞄，装瞄具后隐藏机瞄，卸下后恢复。程序生成的开放式瞄具与保留的原机瞄资源分别检查。

实机获准后先互换标准与重型步枪的测试场分配，另查正式对局、AI、复制武器及重载后的数值和外观。再在相同站位记录原厂、单装前握把、装卸倍率镜和切换木托与先进枪身。检查第一人称腰射、开镜、换弹、近墙收枪与第三人称持枪，记录瞄具重复、枪托重叠和手部穿模。附武器 ID、实际读取的配置、运行版本与截图。上述场景本轮未执行。
