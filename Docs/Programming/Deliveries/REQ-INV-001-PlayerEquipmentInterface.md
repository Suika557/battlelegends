# REQ-INV-001 玩家装备与 UE 数据接口

2026-12-25（UTC+8）· DeepSeek

本文件约定独立玩家工作台与 UE 之间的最小接口，作为 REQ-INV-001、REQ-MKT-001、REQ-MOD-001 的第一版实现依据。正式物品目录和界面稿未到位前，物品目录先使用现有三把枪和 Studio 配件，界面使用现有武器图和占位样式。

## 运行方式

- 玩家工作台独立于策划调参工作台 Studio，使用 `PlayerWorkbench/` 目录和独立端口 `47832`。
- 启动入口为 `PlayerWorkbench.bat`：与 `StudioToggle.bat` 相同的后台启停切换，不自动打开浏览器；启动后访问 `http://127.0.0.1:47832/`。需要前台启动并自动打开浏览器时使用 `PlayerWorkbenchServe.bat`。
- 存档位于 `Saved/Player/profile.json`，上一份有效备份位于 `Saved/Player/profile.backup.json`。
- 玩家工作台保存后更新 `Saved/Player/equipment.json`；测试场和正式对局在开启时读取该文件。
- 两套工作台都不提供运行中手动应用，F6 不恢复。
- 策划调参工作台保存、重置玩家数据和玩家资料保存后，都要重新生成 `Saved/Player/equipment.json`。

## 物品目录

- 现有三把枪作为枪械物品：`standard`、`heavy`、`sks`，每把占 5×2 格。
- Studio 的 `parts` 作为额外配件物品；`body`、`barrel`、`stock` 槽占 2×1 格，`muzzle`、`grip`、`rearGrip`、`mag`、`optic` 槽占 1×1 格。
- 枪自带原厂件包含在枪械本体中，不单独出售；额外配件单件保存，不堆叠。
- 所有枪械和额外配件的购买价和出售价均为 1 金币。新角色 100000 金币，仓库和主武器槽为空。
- 物品定义从当前生效的策划配置读取；物品 ID 使用 `gun:<weaponId>` 和 `part:<partId>`。

## 存档结构（第一版）

- `balance`：当前金币。
- `items`：物品实例集合；枪械记录已安装的额外配件实例 ID，配件记录所在位置（仓库页、横纵坐标或安装的枪械实例）。
- `equipment`：主武器 1 和主武器 2 的枪械实例 ID。
- `favorites`、`plans`、`transactions`：收藏、每型号五套方案和最新 100 条交易记录。
- 每次成功操作自动保存，主档损坏时从上一份有效备份恢复；策划工作台二次确认重置会清空玩家资料并恢复初始值，不修改调参配置。

## `Saved/Player/equipment.json`

```json
{
  "version": 1,
  "primary": [
    {
      "instance": "gun-instance-id",
      "weapon": "standard",
      "name": "标准步枪",
      "equipped": ["mag-ext", "optic-37"],
      "visuals": ["Zoom37"],
      "stats": {
        "damage": 32,
        "head": 60,
        "mag": 39,
        "reserve": 90,
        "interval": 0.068182,
        "reload": 1.848,
        "ads": 0.224,
        "runToFireDelay": 0.12,
        "kick": 0.45,
        "aimKick": 0.28,
        "yaw": 0.06,
        "speed": 380,
        "aimSpeed": 225,
        "aiInterval": 0.32,
        "spread": 2.2,
        "falloffFirst": 30,
        "falloffSecond": 45,
        "retentionNear": 100,
        "retentionMid": 90,
        "retentionFar": 75,
        "hipSpreadBase": 2,
        "hipSpreadPerShot": 0.2,
        "hipSpreadMax": 5,
        "hipSpreadRecoveryDelay": 0.15,
        "hipSpreadRecoverySpeed": 12
      }
    },
    null
  ]
}
```

- `primary` 固定两项，对应主武器 1、主武器 2；空槽写 `null`。
- `instance` 是物品实例 ID；同型号两把枪使用不同实例 ID。
- `weapon` 是枪械基础 ID，用于外观映射和 AI/分工判断；`equipped` 是已安装额外配件的定义 ID。
- `visuals` 仅收集额外配件中带 `visual` 标记的外观名；Studio 的 `preview` 预览标记不进入该数组。该数组供 `UDepotStats::Parts` 使用，`preview` 只属于调参工作台预览。
- `stats` 是该枪 `weapon.base` 叠加玩家实例已安装额外配件后的最终数值；不继承 Studio 武器配置里的 `equipped` 调参预设。`interval`、`reload`、`ads`、`runToFireDelay`、`aiInterval`、`hipSpreadRecoveryDelay` 使用秒，其余字段与 Studio 配置一致，`reserve` 是备弹上限。
- `stats.breath` 为可选的最终屏息秒数（当前第一版不写入，缺省按 20 秒；写入后 UE 直接采用，不设上限）。
- 玩家工作台每次成功保存、启动初始化、重置和策划配置更新后原子写入该文件。
- UE 在测试场和正式对局开启时读取该文件，运行中不重新读取。AI 继续使用策划配置的工厂武器，不读取玩家装备。
