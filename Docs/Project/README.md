# 项目概览

核对版本 `d34f125`　·　项目文件 `Arena.uproject`　·　工程声明 UE 5.9

Battle Legends 是第一人称团队射击项目。当前目标为单机 5 对 5、先累计 100 次团队击杀的一方获胜。局域网多人为后续方向。玩法目标以制作人确认记录为准，完成情况由对应模块核实。

| 责任人 | 工作范围 | 需要交给谁 |
|---|---|---|
| 制作人 | 方向、优先级、地图与美术选择、验收 | 各负责人 |
| Codex-Art | 总美术、动画表现、程序调优和审查 | 制作人、DeepSeek |
| Codex-Design | 模块规则、数值与验收条件 | 制作人、Codex-Art、DeepSeek |
| DeepSeek | 基础代码、接口与程序架构索引 | 制作人、Codex-Design、Codex-Art |

## 快速定位

- 工程根目录包含 `Arena.uproject`、`Source/Arena`、`Content`、`Studio`。本机主工程为 `D:\UE\fpsdemo`，从其他机器接手时按仓库根目录定位。
- 正式对局查 `Content/FPS/Maps/L_Deathmatch.umap`。测试场查 `Content/FPS/Maps/L_TrainingRange.umap`。默认地图与模式见 `Config/DefaultEngine.ini`。
- 网页预设见 `Studio/default.json`，网页文件位于 `Studio/public`。本机个人配置在 `Saved/Balance`，其中的历史、草稿与截图不作跨设备依据，不提交。
- `Source/Arena` 是运行模块。当前配装涉及网页预览、写入配置、游戏读取和模型装配四项核验。各项分别记录结果。
- 旧资料描述 SKS 默认倍率镜或可在配件区切换枪型时，先查 `Studio/default.json`、`Studio/public/app.mjs` 与 `Source/Arena/DepotWeapon.cpp`。游戏没有读取网页配置时有独立的默认值。

## 本轮工作边界

本轮制作资料入口与美术盘点。功能迭代、项目设置、已有资产和个人数据不在本轮修改范围。策划与程序的首份资料由各自负责人编写。暂未实测的项目写明待验证项。
