# Battle Legends

本仓库保存 UE 5.9 工程 Arena。当前版本是 Windows 单机原型，玩家与四名队友对战五名 AI，先达 100 杀获胜。

## 在本机运行

- 已编译时双击 Play.bat。编辑关卡时打开 Arena.uproject。
- 新克隆的工程不含二进制文件。安装 UE 5.9 和 Visual Studio 的 C++ 游戏开发工具后，在项目目录使用 PowerShell 编译。引擎安装目录不同可设置环境变量 UE_ROOT，指向包含 Engine 文件夹的目录。

```powershell
$env:UE_ROOT = "$HOME\Epic Games\UE_5.9"
& "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat" ArenaEditor Win64 Development "-Project=$PWD\Arena.uproject" -WaitMutex
.\Play.bat
```

WASD 移动，Shift 冲刺，移动速度足够时按左 Ctrl 滑铲，低速时按住左 Ctrl 蹲伏。空格跳跃，左键开火，右键瞄准，R 换弹。比赛结束按 Enter 重开。

## 贴墙与瞄准

玩家射击与低位收枪共用画面正中心的检测结果。贴墙时仍能开火、移动及按右键缩放。只有准星指向近处的场景障碍物才会压低枪口。靠近其他角色不触发收枪。枪身模型即使被矮墙挡住，也能射中准星看得到的墙后目标。连续射击时后坐力会改变下一发的准星方向。

在 DA_Infantry 的 Low Ready 分类调整参数。Lower Start 默认 105 厘米，Lower Full 默认 52 厘米。Lower Seconds 和 Raise Seconds 分别为 0.15 和 0.18 秒。View Drop Degrees 和 Body Drop Degrees 分别控制第一人称和第三人称的下压角度。第三人称使用 Manny 的 upperarm_l 和 upperarm_r 骨骼，替换其他骨架后需验证姿势。

## 更换模型与配置

以下路径均从内容浏览器的 Content 开始。先把资源导入自己的目录，保留原始素材，修改后保存并重新开始对局。

| 资产 | 编辑方式 |
| --- | --- |
| FPS/Data/DA_Infantry | First Person 为第一人称模型，Blue Body 和 Red Body 为两队体模。Rifle 选择骨骼网格体。Grip 和 Grip Offset 调整握持，Sight 分类调整开放式瞄具。更换自带材质的步枪时清空 Rifle Finish。 |
| FPS/Blueprints/BP_Player | 类默认值中修改 Loadout、Sprint Speed、Slide Speed 和 Slide Duration。 |
| FPS/Blueprints/BP_Bot | 默认和玩家共用 DA_Infantry。如需单独调整 AI 武器，复制配置并在此指定。 |
| FPS/Blueprints/BP_TeamDeathmatch | 调整 Team Size、Kill Limit 和 Respawn Seconds。 |
| FPS/Maps/L_Deathmatch | 在场景大纲中展开 Depot，编辑掩体、灯光、导航范围和出生点。 |

第一人称使用由 UE Manny 副本提取的 SKM_DepotArms，第三人称使用完整人形。两者共用骨架和动画资源。新模型应兼容现有动画或先做重定向。检查右手 HandGrip_R 插槽、隐藏骨骼 neck_01 和材质向量参数 Paint Tint。专用手臂可把 Hide Bone 设为 None。现阶段全身动作使用动画序列，第一人称使用持枪和换弹序列加程序化摆动。

### 第一人称持枪调校

在 DA_Infantry 的 Sight 分类里，Open Sight 启用开放式瞄具，关闭时改用 Hip Offset、Aim Offset。以下参数以厘米和角度为单位。

- Sight Center 是枪械局部空间中的瞄窗中心，默认枪管沿本地 +Y。更换枪械后先对齐挂点和瞄具，再调整姿势。
- Hip Window 是腰射瞄窗相对镜头的位置，X 向前、Y 向右、Z 向上。Hip Angles 控制枪身角度，Support Adjustment 校准双手相对枪身的握姿。
- Sight Distance 控制开镜后瞄窗的视觉距离，系统会按视场角和第一人称模型缩放进行补偿，缩短会放大瞄具。Raise To Aim Seconds 控制举枪时间。瞄准完成后，红点与画面中心一致。近墙时保留原有低位收枪。
- 运行 -DepotTest 对比同一站位的前两张截图。日志中的 ADS window 表示瞄窗中心相对摄像机的位置，开镜后 Y 和 Z 应接近零。

## 搭建地图

建议先复制 L_Deathmatch 再编辑。在世界设置保留 BP_TeamDeathmatch。复制 DepotStart，Team 设为 0 或 1，每队至少放与队伍人数相同数量的出生点。留出胶囊空间，蓝队朝向红队。移动 NavMeshBoundsVolume 覆盖所有可行走地面，按 P 检查导航区域。掩体开启碰撞并阻挡 Visibility 射线。新地图设为默认地图后再从 Play.bat 测试。

## 验证和协作

- 仅在独立编辑器测试进程使用下列命令。它会模拟按键、移动测试角色并加速比赛。在 Saved/Logs/Arena.log 查找 DepotTest、Final score 和重开后的 Depot ready。截图在 Saved/Screenshots/WindowsEditor。
```powershell
& "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\Arena.uproject" -game -unattended -windowed -ResX=960 -ResY=540 -DepotTest -BENCHMARK -FPS=45 -seconds=95
```
- 回退点为 pre-phase1。可用 git worktree add --detach ..\battlelegends-baseline pre-phase1 在另一目录查看基线，避免覆盖当前工作。
- 参阅 [协作指南](AGENTS.md)、[任务](TODO.md) 和 [日志](CHANGELOG.md)。
