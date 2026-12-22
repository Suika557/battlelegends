# 角色、手臂与动画

核对版本 `d34f125`　·　Codex　·　[查资产全表](Assets.csv)

| 目标 | 首查资源 | 关联字段或入口 |
|---|---|---|
| 玩家与机器人 | `BP_Player`、`BP_Bot` | `DA_Infantry` |
| 第一人称手臂 | `SKM_DepotArms` | `FirstPerson` |
| 第三人称角色 | `SKM_Manny_Simple` | `BlueBody`、`RedBody` |
| 另一套角色 | `SKM_Quinn_Simple` | 待核对实际配置 |
| 角色骨骼 | `SK_Mannequin` | 物理资产 `PA_Mannequin` |
| 队伍色 | `Paint Tint` | `SetupMeshes` |

`Source/Arena/DepotCharacter.h` 的 `UDepotLoadout` 定义美术字段。`Source/Arena/DepotVisuals.cpp` 的 `ADepotCharacter::SetupMeshes` 设置手臂和角色网格，并给动态材质写入颜色。手臂网格包中有 `MI_Manny_01_New` 和 `MI_Manny_02_New` 的路径。未确认 `MI_DepotSleeve0`、`MI_DepotSleeve1` 这两个袖套实例已绑定到当前手臂。

## 动画

`Content/Characters/Mannequins/Anims` 按目录有步枪 39、手枪 29、徒手 28、死亡 6，共 102 个资源包。包含 97 个动画序列、2 个瞄准偏移、1 个蒙太奇、1 个动画蓝图和 1 个混合空间。

| 武器配置中的动作路径线索 | 用途 | 配置字段 |
|---|---|---|
| `MF_Rifle_Idle_ADS` | 持枪待机 | `Idle` |
| `MF_Rifle_Walk_Fwd` | 前向行走 | `Walk` |
| `MF_Rifle_Jog_Fwd` | 前向跑步 | `Run` |
| `MM_Rifle_Reload` | 换弹 | `ReloadClip` |

上述资源名出现在四份武器配置包中，字段按名称和代码归类。逐字段绑定须核对数据资产实际值。

```text
Visuals 选择动作
  ├─ 角色网格 → 待机、走、跑或换弹
  └─ 第一人称手臂 → 非换弹时取待机，换弹时取换弹片段
                           ↓
                  手部姿势与视角变换
```

- `ADepotCharacter::Visuals` 在 `Source/Arena/DepotVisuals.cpp` 选动画。不能根据目录中的走跑素材推断第一人称手臂也播放同一段动画。
- `UDepotBodyMesh::FinalizeBoneTransform` 在 `Source/Arena/DepotBodyMesh.cpp` 处理姿势。查垂直握把与左手位置时从这里开始。`ADepotCharacter::AlignViewModel` 处理第一人称视角变换。换模前核对 `Grip`、`GripOffset`、`HideBone` 和左右手骨骼名称。
- 待实机复核　队伍颜色、近距离手臂截断、移动与换弹过渡、瞄具中心、左手与握把接触，以及两个视角的遮挡。写实角色替换未在本轮验收。
