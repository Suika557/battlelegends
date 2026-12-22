# 地图、场景与材质

核对版本 `d34f125`　·　Codex-Art 维护　·　制作人负责地图摆放　·　[查资产全表](Assets.csv)

| 地图 | 包内模式线索 | 用途 |
|---|---|---|
| `L_Deathmatch` | `BP_TeamDeathmatch` | 正式对局 |
| `L_TrainingRange` | `BP_TrainingRange` | 独立测试场 |

路径为 `Content/FPS/Maps` 与 `Content/FPS/Blueprints`。默认入口查 `Config/DefaultEngine.ini`。测试场包中也有正式地图路径，该字符串未证明两张地图同时加载。关卡引用、灯光与实际摆放需在获准的编辑器会话中确认。

## 材质与依赖

| 资源 | 关联线索 | 核对事项 |
|---|---|---|
| `MI_Blue`、`MI_Red`、`MI_Steel` | 两张地图 | 改色时检查两图 |
| `MI_Sand`、`MI_Plaster` | 正式对局 | 掩体辨识度 |
| `MI_RangeChalk`、`MI_RangeFloor` | 测试场 | 地面与标记 |
| `MI_RangeGold`、`MI_RangeInk` | 测试场 | 分区与对比度 |
| `M_Graphite` | 武器配置 | 颜色与法线贴图 |
| `M_Kit` | SKS 与通用部件 | 多部件共享材质 |
| `M_DepotSleeve` | 两个袖套实例 | 核对实际绑定 |

场景实例在 `Content/FPS/Materials`，套件材质在 `Content/FPS/Kit`。角色材质与纹理在 `Content/Characters/Mannequins`。步枪源模型与依赖在 `Content/Weapons/Rifle`。

全表可查 6 份材质、15 份材质实例和 16 张纹理。类型取自包内类型标识。具体材质作用的表面还需在关卡中确认。

保护制作人摆放的对象和另存资产。改共享材质前按“引用它的包”列出受影响对象。检查地图时先记录当前关卡和获准操作，不擅自切图或保存。
