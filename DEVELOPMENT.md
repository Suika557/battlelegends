# Battle Legends · 运行与开发指南

[返回策划作品集](README.md)　·　[本机运行](#在本机运行)　·　[武器数值工作台](#武器数值工作台)　·　[独立测试场](#独立测试场)　·　[验证和协作](#验证和协作)

本文按主分支的 Windows 单机原型整理，工程文件为 `Arena.uproject`，运行模块为 `Arena`。角色与 4 名 AI 队友对抗 5 名 AI，先达 100 次团队击杀获胜。单独使用工作台无需编译 UE 工程。

```text
只看数值 → 启动 Studio → 对比配置
体验游戏 → 编译 ArenaEditor → 正式对局或独立测试场
核对伤害 → 保存工作台配置 → 测试场重新加载 → 核对命中记录
```

开发分支的 v2 数据迁移与本文的主分支 v1 有差异。使用同一检出版本的工作台与游戏，切换分支前导出个人配置。旧版读取器不能直接使用 v2 文件。

## 在本机运行

- 已编译时双击 Play.bat。编辑关卡时打开 Arena.uproject。
- 新克隆的工程不含二进制文件。安装 UE 5.9 和 Visual Studio 的 C++ 游戏开发工具后，在项目目录使用 PowerShell 编译。引擎安装目录不同可设置环境变量 UE_ROOT，指向包含 Engine 文件夹的目录。

```powershell
$env:UE_ROOT = "$HOME\Epic Games\UE_5.9"
& "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat" ArenaEditor Win64 Development "-Project=$PWD\Arena.uproject" -WaitMutex
.\Play.bat
```

角色支持移动、冲刺、跳跃、瞄准、射击和换弹。移速足够时可滑铲，低速时可蹲伏。比赛结束后可重开。主分支的操作绑定见 [DepotCharacter.cpp](Source/Arena/DepotCharacter.cpp) 中的 `Tick`、`InputFrame`，测试场交互见 [DepotRange.cpp](Source/Arena/DepotRange.cpp) 中的 `HandleInput`。

## 武器数值工作台

启动方式任选其一。服务只在本机运行，访问 [本地工作台](http://127.0.0.1:47831/)。需要 Node.js 20 或更新版本，无需安装 npm 依赖。启动脚本优先使用本机 Codex 运行时，也可使用 PATH 中的 `node.exe`。

- `Studio.bat` 启动服务并打开浏览器。
- `StudioToggle.bat` 切换后台服务。未运行时启动，运行中再次执行会停止。脚本不打开浏览器，也不设置开机自启动。停止前先保存网页中的改动。

### 编辑与应用

1. 在「武器配置」复制标准步枪，调节伤害、后坐力、开镜时间等参数。在「配件库」编辑共享配件，回到武器页装配并比较结果。修改配件会影响所有装有它的武器。
2. 在「游戏分配」选择测试场的三个武器槽，分别指定正式对局玩家和 AI 的武器。点击「保存配置」。
3. 双击 `Training.bat` 并切换武器。测试场运行中可重新加载配置，成功后会中止换弹并装满弹匣。正式对局在新一局加载。标准与重型步枪仍共用模型，网页外观与游戏模型需分开核对。

例如给腰射垂直后坐力 0.38° 的武器安装降低 15% 的制退器，最终为 0.323°。同一属性的百分比先相加再乘基础值。伤害、弹量取整数，其他值保留三位小数。射速等于 60000 除以射击间隔毫秒数。理论击杀时间按设定的生命上限、距离和命中部位估算，首发记为 0，连续按最大射速命中，单匣无法击杀时显示「—」。AI 开火间隔取武器间隔和 AI 最小间隔中较长者。

首次保存前游戏使用原始数据资产。工作台的初始值来自 Studio/default.json。保存后，Saved/Balance/active.json 覆盖游戏数值，前一版备份到 Saved/Balance/history。可在「版本记录」载入旧版或初始值，确认后再保存。测试场重新加载失败时保留当前有效配置。个人配置和历史不进 Git，清理 Saved 前请先从网页导出 JSON。

## 射程与伤害对比

1. 在「游戏分配」设定玩家和 AI 共用的生命上限，范围 1 至 1000。默认 100。修改上限后重新加载配置，测试场中存活的角色恢复至新上限，阵亡角色仍需按原规则刷新。只改枪或换枪不会回血。团队胜利目标仍为 100 杀。
2. 在「武器配置 → 基础属性」设置衰减起点、终点和远端伤害保留比例。三项都可以通过配件按百分比修改。配装前后均须满足起点小于终点，距离范围为 0 至 90 米，保留比例为 1% 至 100%。旧版配置自动按 15 米起点、45 米终点、保留 100% 读取，全程伤害不变。
3. 在「数值对比」选择另一把枪，拖动距离滑块或输入米数，切换身体和头部。图中实线为当前武器，虚线为对比武器。表格显示各把枪在该条件下的单发伤害、击杀发数、理论击杀时间和秒伤。距离和部位只影响预览。
4. 保存后在测试场重新加载配置，刷新敌军，开火核对左上角显示的命中部位、距离、伤害与实际扣血。距离从射线起点量到实际命中点，取至 0.1 米。玩家依旧使用画面中心射线。

起点之前使用配装后的身体或头部伤害，起点到终点线性降至指定比例，终点以后维持该比例。最终伤害四舍五入且至少为 1。实际扣血不超过目标剩余生命。示例中，身体伤害 45，起点 10 米，终点 30 米，远端保留 50%，20 米时伤害为 34，击倒 150 生命的目标需要 5 发。

**复现首页的测试配置**　先导出当前配置，复制标准步枪作为测试武器。把生命上限设为 150，身体伤害设为 45，衰减起点和终点设为 10 米与 30 米，保留比例设为 50%，保持无配件。分配到测试场后保存，在游戏里重新加载。刷新静止敌军，按实际命中距离核对 20 米的身体伤害。测试后恢复原配置。自动化用例 [prepare.mjs](Studio/tests/prepare.mjs) 用 8 米基础起点叠加 25% 配件修正，得到相同的 10 米有效起点。

## SKS 射手步枪与配件

- 主分支未应用个人配置时，测试场第二个槽位的 SKS 采用半自动点射，预设装有 3–7 倍光学瞄准镜。开镜后可按 1 倍步长调整倍率。镜内分划线对准画面中心，倍率通过相机视场角实现。卸下倍率镜后按现有配置显示开放式红点。工作台初始配置中三把枪的 `equipped` 均为空。
- 在工作台「武器配置 → 配件装配」中，木托 SKS 可加装枪口和瞄具，安装先进枪身后开放其余常规槽位。先进枪身和长枪管仅适用于 SKS。恢复木托前会提示需同时卸下的配件。倍率镜、垂直握把、战术枪托、消焰器可跨枪使用。没有独立游戏模型的配件仍可调整数值。
- 新增武器时选择类别和原厂枪身，复制 SKS 可保留当前配装。配件库可为新增或复制的配件指定同槽位外观。标注网页预览的外观仅在工作台显示。旧版 JSON 可导入，未指定枪型时沿用原全自动步枪。需要新预设时从「版本记录」载入初始配置，操作前先导出原配置。
- 在 UE 的 FPS/Kit/DA_Kit 中替换部件。Action 是机匣和弹匣，Advanced、Basic 是两种枪身，Long、Barrel 是两种枪管，Tactical、Butt 是两种枪托，Vertical 是握把，Flash 是消焰器。Zoom37 和 Ocular 组成同一套倍率镜，分别负责镜体与目镜。替换时保留原部件的枢轴和朝向。标准和重型步枪安装战术枪托时使用 SKM_Stockless 副本。
- 工程已包含生成的 UE 资产。Tools/BuildKit.py 是原始建模脚本，运行游戏和更换美术资源无需执行。它会重建同名网格和默认配置，手工修改过的资产请先另存。需重建时使用编译过的 ArenaEditor 和 UE PythonScriptPlugin，启用命令行渲染以创建材质。

## 独立测试场

双击 Training.bat 进入 L_TrainingRange。Play.bat 仍进入正式对局。测试场不设击杀上限，初始只有玩家。站在出生点即可对准左右两组按钮或上方的中文浮标执行交互操作，默认交互距离为 3.8 米。

| 左侧蓝色 | 右侧红色 | 作用 |
| --- | --- | --- |
| 刷新友军 | 刷新敌军 | 对应阵营的 3 名角色回到固定位置，恢复生命和弹药。保留开火和移动设置。 |
| 友军开火 | 敌军开火 | 独立切换该队对可见敌人的射击，初始关闭。 |
| 友军移动 | 敌军移动 | 独立切换横向往返与原地停住，初始关闭。 |

- 黄线后为玩家安全区，可向前试射。越过黄线后敌军可以攻击玩家。友军免伤，玩家阵亡会自动回到控制台，AI 阵亡后需手动刷新。
- 准星指向角色时，顶部显示阵营、剩余生命和实际距离。墙上 10、20、30 米标记对应相对玩家出生点的纵深。按钮标牌位于场景中，靠近时朝向镜头，受枪械和场景遮挡。远离、开镜或准星指向角色时隐藏。标牌无碰撞，不参与命中和收枪判定。
- 通过武器选择操作切换三个槽位并装满新弹匣。标准、重型共用步枪外形，SKS 使用独立模型。尚未加入技能。关卡后墙的方靶用于瞄准练习，伤害测试请使用红队角色。

**未应用工作台配置时的测试场预设**

| 武器与数据资产 | 弹量 / 身体伤害 | 射击间隔 / 举枪时间 |
| --- | --- | --- |
| 标准 · `DA_Infantry` | 30 / 36 | 95 / 205 ms |
| SKS · `DA_SKS` | 20 / 54 | 200 / 346.5 ms |
| 重型 · `DA_Heavy` | 15 / 60 | 240 / 310 ms |

未应用工作台配置时，在 FPS/Blueprints/BP_TrainingRange 的 Weapons 中配置三个初始槽位。若要单独调整标准配置，先复制 DA_Infantry，正式对局和 AI 也使用原资产。原来的 DA_Rapid 仍保留。更换模型时需兼容同一套手臂和握把挂点。

在 FPS/Maps/L_TrainingRange 中编辑 Range/Stations 下的 DepotStart，Team 0 是蓝队，1 是红队。Range/Console 下的 RangeButton 可调整 Team、Action 和 Use Distance（厘米）。保留 RangePlayer 出生点标签，黄线位于出生点正前方世界 X 轴 300 厘米处，横移沿世界 Y 轴。

## 贴墙与瞄准

玩家射击与低位收枪共用画面正中心的检测结果。贴墙时仍能开火、移动及开镜缩放。只有准星指向近处的场景障碍物才会压低枪口。靠近其他角色不触发收枪。枪身模型即使被矮墙挡住，也能射中准星看得到的墙后目标。连续射击时后坐力会改变下一发的准星方向。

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

标准与重型步枪默认使用 FPS/Models/SKM_DepotRifle，枪上只安装开放式红点。原始 Weapons/Rifle/Meshes/SKM_Rifle 保留不变。原照门和前准星另存为 FPS/Models/SKM_OriginalSights，共用步枪坐标，可供后续改装使用。尚未提供游戏内改装菜单。

在 DA_Infantry 的 Sight 分类里，Open Sight 启用开放式瞄具，关闭时改用 Hip Offset、Aim Offset。以下参数以厘米和角度为单位。

- Sight Center 是枪械局部空间中的瞄窗中心，默认枪管沿本地 +Y。更换枪械后先对齐挂点和瞄具，再调整姿势。
- Hip Window 是腰射瞄窗相对镜头的位置，X 向前、Y 向右、Z 向上。Hip Angles 控制枪身角度，Support Adjustment 校准双手相对枪身的握姿。
- Sight Distance 控制开镜后瞄窗的视觉距离，系统会按视场角和第一人称模型缩放进行补偿，缩短会放大瞄具。Raise To Aim Seconds 控制举枪时间。瞄准完成后，红点与画面中心一致。近墙时保留原有低位收枪。
- 运行 -DepotTest 对比同一站位的前两张截图。日志中的 ADS window 表示瞄窗中心相对摄像机的位置，开镜后 Y 和 Z 应接近零。

## 搭建地图

建议先复制 L_Deathmatch 再编辑。在世界设置保留 BP_TeamDeathmatch。复制 DepotStart，Team 设为 0 或 1，每队至少放与队伍人数相同数量的出生点。留出胶囊空间，蓝队朝向红队。移动 NavMeshBoundsVolume 覆盖所有可行走地面，检查导航区域。掩体开启碰撞并阻挡 Visibility 射线。新地图设为默认地图后再从 Play.bat 测试。

## 验证和协作

- 仅在独立编辑器测试进程使用下列命令。它会模拟按键、移动测试角色并加速比赛。在 Saved/Logs/Arena.log 查找 DepotTest、Final score 和重开后的 Depot ready。截图在 Saved/Screenshots/WindowsEditor。

```powershell
& "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\Arena.uproject" -game -unattended -windowed -ResX=960 -ResY=540 -DepotTest -BENCHMARK -FPS=45 -seconds=95
```

- 测试场自动验证使用固定 45 帧。日志需出现 RangeTest completed，且无断言失败。

```powershell
& "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\Arena.uproject" /Game/FPS/Maps/L_TrainingRange -game -unattended -windowed -ResX=1600 -ResY=900 -RangeTest -BENCHMARK -FPS=45 -seconds=21
```

- 工作台测试使用独立的 Saved/StudioTest 目录。编译后运行下列命令，在日志中检查 StudioTest passed 和断言结果。RangeTest 和 DepotTest 始终使用原资产数值。

```powershell
node --test Studio/tests/balance.test.mjs
node Studio/tests/prepare.mjs
& "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\Arena.uproject" /Game/FPS/Maps/L_TrainingRange -game -unattended -windowed -ResX=1280 -ResY=720 -StudioTest -BENCHMARK -FPS=45 -seconds=10
```

- 回退点为 pre-phase1。可用 git worktree add --detach ..\battlelegends-baseline pre-phase1 在另一目录查看基线，避免覆盖当前工作。
- 参阅 [协作指南](AGENTS.md)、[任务](TODO.md) 和 [日志](CHANGELOG.md)。
