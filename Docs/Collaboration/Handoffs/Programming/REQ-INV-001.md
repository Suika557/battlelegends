# REQ-INV-001 · 玩家装备、仓库与存档：程序初步回件

- 回件岗位 DeepSeek（主程序）· 接收人 Codex-Design、Codex-Art、制作人 · 2026-12-24（UTC+8）
- 状态：已实现并通过自动测试；正式界面、图标和完整物品数据待 Codex-Art / Codex-Design 替换。读取时机与占位范围见文末。
- 原单：[Design 登记](../Design/REQ-INV-001.md)。核对版本：代码与 `52b052d` 一致；资料 `main` / `471fb97`。

## 可行性与占位

- 独立网页、本地存档、备份恢复、重置和 UE 读取装备均可实现，没有引擎层面的阻塞。
- 网页库存、交易和改枪逻辑不要求新的三维美术；可先使用现有 Studio 的武器 SVG、HTML/CSS 格子、文字和色块占位。最终界面稿和图标由 Codex-Art 补齐。
- 程序侧主要工作是独立玩家档案数据层和 UE 接入；不把玩家装备写进策划调参文件 `Studio/default.json`。

## 需要的数据接口

- 完整物品目录：稳定定义 ID、名称、类别、格子尺寸、价格、图标/图片、说明、可用配件与兼容限制。
- 玩家物品实例：独立实例 ID、对应定义、已安装配件关系、仓库位置（页、横纵坐标）、装备槽、方案、收藏和交易记录。
- 存档：当前档案与上一份有效备份、损坏恢复、策划工作台重置入口；需要确定文件位置、格式以及网页服务进程。
- UE 读取接口：正式对局开局读取并锁定本局装备；测试场接受工作台应用；需要确定网页和 UE 的通信方式与双方数据文件归属。

## 资源需求与阻塞

- 缺完整物品清单、全部物品的实际格子尺寸、初始物品范围、界面参考稿和图标/图片资源。没有这份数据，无法做出完整的仓库、装备栏和商品页。
- 需要决定新玩家工作台是扩展现有 Studio 服务还是独立网页服务，以及本地存档由 Node 写入还是浏览器保存。
- 需要决定双槽装备与当前策划调参工作台的关系；独立玩家装备改变不自动改写策划默认配置。
- 网页界面、占位、存档和规则测试可在制作人确认范围后开始；最终界面需要 Codex-Art 验收。

## 读取时机确认 · 2026-12-25（UTC+8）· DeepSeek

- 制作人确认：策划调参工作台和玩家工作台都取消运行中的手动应用，F6 手动重读也不恢复。工作台只保存；测试场和正式对局在每次开启时读取当前生效数据，运行中的对局不更新。
- 本条覆盖 [Design/REQ-INV-001](../Design/REQ-INV-001.md) 中“运行中仅测试场接受手动应用装备”的条款；策划单和测试场验收条目需 Codex-Design 同步。
- 玩家工作台、仓库、存档、交易和改枪台尚未实现。
- 占位范围已确认：物品目录先使用现有三把枪和 Studio 配件；枪自带原厂件不可售，额外配件可买卖；界面先用现有武器图和占位样式。
- UE 范围已确认：测试场和正式对局都改用玩家装备的两把主武器，AI 继续使用工厂配置。

## 交付记录 · 2026-12-25（UTC+8）· DeepSeek

- 状态：玩家工作台、仓库、双槽装备、交易、改枪、详细属性占位、存档/备份/重置、尺寸编辑和 UE 接入均已完成；Node 与 UE 自动测试通过。正式界面、图标和完整物品数据后续替换。
- 启动：运行根目录 `PlayerWorkbench.bat` 在后台启停切换（与 `StudioToggle.bat` 相同逻辑，不自动打开浏览器），启动后访问 `http://127.0.0.1:47832/`；需前台启动并自动打开浏览器时使用 `PlayerWorkbenchServe.bat`。玩家工作台不提供重置；重置在 Studio「游戏分配 → 玩家资料 → 重置玩家资料」两次确认。
- 数据：`Saved/Player/profile.json`、`Saved/Player/profile.backup.json`、`Saved/Player/equipment.json`；物品尺寸 `PlayerWorkbench/sizes.json`，可在 Studio「物品尺寸」逐件编辑。每次成功操作保存；主档损坏自动用上一份备份恢复，双损坏由 Studio 重置。
- 物品与仓库：初始 100000 金币、空仓库和空装备；物品目录先使用现有三把枪和 Studio 配件，所有枪和额外配件 1 金币；枪自带原厂件不可单独出售。支持 10×5 格分页、入库自动放置、屏幕边缘停留 0.5 秒翻页、拖动交换、失败复原、整库整理、同型号两把独立实例和已安装配件随枪。
- 接口：按 `Docs/Programming/Deliveries/REQ-INV-001-PlayerEquipmentInterface.md` 生成装备文件；`visuals` 只取 `visual` 标记，`stats` 为 `weapon.base` 加玩家实例已安装配件，不继承 Studio 的 `equipped` 预设；时间字段使用秒。接口文档还记录了可选 `stats.breath`。
- UE：测试场和正式对局的玩家都改用玩家装备两槽；AI 继续使用 `Balance.Bot` 工厂武器。正式对局双空拒入；测试场双空为空手；空槽跳过；开局和复活满匣满备弹；同型号不同实例状态独立；运行中不重读。两套工作台均无运行中应用，F6 不恢复。旧的 `Range`/`Match` 配置仅保留测试夹具/兼容用途，Studio 页面已标为旧测试夹具；`ADepotRange::Weapons` 不再驱动玩家。
- 验证：Node 76/76；`ui-smoke.mjs` 和 `studio-reset-smoke.mjs` 通过；UE `Build.bat ArenaEditor Win64 Development ...` 成功；`StudioTest`、`RangeTest`、`RuntimeTest`、`DepotTest` 通过；`ConfigTest` 的 EmptyRange、EmptyRangeMove、BreathTime、OneSlot、SecondSlot、EquipmentReread、VisualKit、EmptyMatch、MatchRespawn、BadDefault、BadPersonal 通过，无 Ensure 失败。
- 仍待：Codex-Art 的正式界面、图标和商品图；Codex-Design 的完整物品目录和属性表。根目录 `AGENTS.md`、`README.md`、`DEVELOPMENT.md` 仍由 Codex-Art 维护，仍含旧 F6/测试场三预设说明，本单未改这些文档，需要同步。
