# PlayerWorkbench · 玩家工作台（第一版）

独立于策划调参工作台 Studio 的本地玩家网页，使用 Node 原生模块与原生 HTML/CSS/JS，无第三方依赖。端口 `47832`，地址 `http://127.0.0.1:47832/`。

## 启动与入口

- `PlayerWorkbench.bat`：与 `StudioToggle.bat` 相同的后台启停切换。未运行时在后台启动服务（不自动打开浏览器）并输出地址；服务已在运行时停止。启动后访问 `http://127.0.0.1:47832/`。脚本沿用 Studio 的 Node 查找方式，并额外兼容本机 `.dsh` 运行时路径。
- `PlayerWorkbenchServe.bat`：前台启动并自动打开浏览器，对应策划工作台的 `Studio.bat`；关闭控制台窗口即停止服务。
- 策划调参仍使用 `Studio.bat`（`47831`）。两个工作台都不提供运行中手动应用，`F6` 不会恢复；只在测试场或正式对局开启时读取当前生效数据。
- 玩家工作台没有存档重置入口。存档损坏时必须从 Studio「游戏分配 → 玩家资料 → 重置玩家资料」触发，且需要两次确认。
- 节点服务与客户端均只监听 `127.0.0.1`；POST 请求校验 Origin 和 Content-Type。

## 数据文件

- 玩家主档：`Saved/Player/profile.json`
- 上一份有效备份：`Saved/Player/profile.backup.json`
- UE 装备接口：`Saved/Player/equipment.json`
- 每件物品尺寸配置：`PlayerWorkbench/sizes.json`
- 调参来源：优先 `Saved/Balance/active.json`，不存在或校验失败时回退 `Studio/default.json`。

主档、备份都用「同目录临时文件 + fsync + rename」原子写入。每次成功操作写入新主档前，原主档先成为备份。启动时主档损坏会自动用备份恢复并重写主档；主档、备份都不可用时保持错误状态、不覆盖文件，由 Studio 重置。重置会把主档和备份都写成初始空档，因此旧备份不会复活。重置只改玩家资料，不改调参配置。

`profile.json`（版本 1）的主要结构：

```json
{
  "version": 1,
  "balance": 100000,
  "items": [
    {"id": "itm-…", "defId": "gun:standard", "kind": "gun", "equipped": ["itm-…"], "location": null},
    {"id": "itm-…", "defId": "part:mag-ext", "kind": "part", "location": {"type": "installed", "gunId": "itm-…"}}
  ],
  "equipment": ["gun-instance-id-or-null", "gun-instance-id-or-null"],
  "favorites": ["gun:standard", "part:optic-37"],
  "plans": {
    "standard": [
      {"name": "方案1", "parts": {"body": null, "muzzle": null, "barrel": null, "grip": null, "rearGrip": null, "stock": null, "mag": "part:mag-ext", "optic": null}}
    ]
  },
  "transactions": [
    {"time": "ISO 时间", "type": "buy", "name": "扩容弹匣", "quantity": 1, "gold": -1}
  ],
  "sizesSignature": "用于检测尺寸配置变化"
}
```

- 仓库物实例的 `location` 为 `{type:"warehouse", page, x, y}`；已装备枪械 `location: null`；已安装配件 `location: {type:"installed", gunId}`。
- 物品 ID 唯一，配件不堆叠；同型号两把枪是不同实例，各自保存 `equipped`。
- 交易记录数组为最新在前，最多 100 条；`type` 为 `buy` / `sell`，界面显示购买 / 出售。
- 方案按基础枪 ID（`standard` / `heavy` / `sks`）共享，每型号固定 5 套；组合值为 `part:<partId>` 或 `null`。删除方案 = 清空组合并恢复默认名称，始终保持 5 套。方案不引用物品实例，不占库存，不改变实际安装，应用时才生效。

### 尺寸配置 `PlayerWorkbench/sizes.json`

```json
{
  "version": 1,
  "guns": {"standard": [5, 2], "heavy": [5, 2], "sks": [5, 2]},
  "slots": {"body": [2, 1], "barrel": [2, 1], "stock": [2, 1], "muzzle": [1, 1], "grip": [1, 1], "rearGrip": [1, 1], "mag": [1, 1], "optic": [1, 1]},
  "parts": {"某个配件 ID": [宽, 高]}
}
```

`guns` 逐枪覆盖，`parts` 逐件覆盖，未覆盖配件使用槽位默认值。尺寸签名变化或检测到布局非法（越界/重叠）会让玩家工作台重排全库；在 Studio 保存尺寸时也会立即触发这次整理。可以直接维护此文件，也可以在 Studio 的「物品尺寸」页逐件编辑：页面按当前生效调参配置列出枪械和 Studio 配件，可设宽×高；保存只提交相对当前值发生变化的条目，原子写入该文件，保留槽位默认值和当前配置中未列出的历史项。宽高必须为整数，宽 1–10、高 1–5（页面 10×5）。新添加的枪械/配件需先保存调参配置，再回到该页「重新读取」。

## `equipment.json` 格式

字段与接口文档 `Docs/Programming/Deliveries/REQ-INV-001-PlayerEquipmentInterface.md` 对齐：

- 顶层仅 `version`、`primary`；`primary` 固定两项，空槽为 `null`。
- 条目字段：`instance`、`weapon`、`name`、`equipped`、`visuals`、`stats`。
- `equipped` 是已安装额外配件的 Studio 定义 ID，不含 `part:` 前缀。
- `stats` 是 Studio 当前配置基础值叠加已安装配件后的最终值；`interval`、`reload`、`ads`、`runToFireDelay`、`aiInterval`、`hipSpreadRecoveryDelay` 从毫秒换算为秒（最多 6 位小数），`reserve` 为最终备弹上限，其余字段与 Studio 一致。
- 玩家枪械从 `weapon.base` 与玩家枪实例的已安装额外配件计算；Studio 武器配置里的 `equipped` 调参预设不继承给玩家枪。这些预设只属于 Studio 调参数据、自动化测试夹具和 AI 工厂武器配置，不是玩家在测试场或正式对局的配装。制作人已确认测试场和正式对局都读取玩家两把主武器；测试场不再使用原三把调参预设。默认配置里三把枪的 `equipped` 均为空。
- 玩家工作台保存、启动初始化、Studio 保存、Studio 重置后都会原子更新该文件。
- 每次写入前先比较文本，内容未变时不重复写盘。

**接口核对（已按接口文档修正）**：主代理已更新 `Docs/Programming/Deliveries/REQ-INV-001-PlayerEquipmentInterface.md`，示例与本实现现已一致：

- `visuals` 只收集额外配件带 `visual` 标记的外观名，`preview` 预览标记不进入（示例已改为只保留 `["Zoom37"]`）。
- 示例 `stats` 已改为当前默认配置的实算值：安装 `mag-ext` + `optic-37` 时 `mag: 39`、`reserve: 90`、`interval: 0.068182`、`reload: 1.848`、`ads: 0.224` 等；本实现与测试按这套值核对。
- `stats` 不继承 Studio 武器配置里的 `equipped` 调参预设；接口文档已明确写出。

实现和测试已按修正后的接口文档对齐，无遗留待确认项。

## 功能

### 仓库与装备

- 每页 10×5 格，无限页；枪 5×2，枪身/枪管/枪托 2×1，枪口/前后握把/弹匣/瞄具 1×1。无旋转、无搜索、无分类筛选。
- 购买入库自动寻找第一个空位，现存页都放不下时自动增页；一键整理全部分页，枪优先，配件按槽位类型和型号集中排列并移除多余空页。
- 拖拽放置与交换。目标区域多个物品重叠时无法交换；与单个物品交换时，双方都放得进对方原位置才成功，否则标红并复原，不移动第三件，不改变布局。左右屏幕边缘停留 500ms 翻页（仅在已有页之间；新页由入库自动创建）。
- 点击仓库枪械可装备到主武器 1 或 2；已有枪连同安装配件自动回仓。主武器槽显示已安装配件，「卸下」把枪及配件一起送回仓库。两槽都空合法，但界面会提示正式对局由 UE 端阻止。

### 交易行

- 购买页：名称搜索、收藏筛选、枪械/配件分类；三列纵向滚动商品卡；详情弹窗显示属性、适用枪械、价格、仓库闲置数量（只统计仓库，不含已装备和已安装）和收藏星标。每次确认买 1 件、扣 1 金币入库，弹窗保持打开并刷新余额和闲置数。取消或失败不扣款、不记账。
- 出售页复用仓库实际位置、尺寸和分页，只支持一键整理，无拖拽。主武器须先卸回仓库。整枪「展开」后可勾选枪本体及额外配件（默认全选、可全选取消、实时汇总），原厂件不可拆卖。只卖部分额外配件时剩余件继续安装在枪上；卖出枪本体时未选中的额外配件退回仓库。批量勾选仅限当前页，翻页或整理清空；批量选中整枪时自动包含其全部已安装额外配件。二次确认显示枪/配件数与总收入。
- 交易记录逐件生成，最新在前，最多 100 条，每页 20 条，无筛选。取消或失败不生成记录。

### 改枪台

- 复用 Studio 的 `model.mjs` 与 `kit.mjs`：原厂、八槽、SKS 先进枪身与长枪管开放规则都以模型函数为准；二维侧视图使用现有 SVG。八个槽位卡显示已安装/原厂/不可用原因，选中槽位高亮并绘制指向近似安装位置的八条线/标记。
- 选择槽位查看已安装、仓库闲置、可购买配件；单击候选比较（先扣除被替换件），可安装、卸下、购买并安装、预安装。预安装仅存在于当前页面内存，参与属性/方案计算，不扣款、不占库存；刷新或成功操作后按当前状态清理。
- 购买并安装成功后自动安装，替换件回仓库；其他枪已用的配件不会出现在仓库闲置列表。
- 方案：每型号共享 5 套，默认方案1–5，名称最多 12 个字符，可重命名；覆盖/删除均二次确认。覆盖保存使用当前编辑配装（含预安装）；应用时检查兼容性、当前枪、仓库闲置/已安装件，余额足够时一键购买缺件并整套应用。失败不改金币、库存、记录或实际安装，并保留预安装/候选；余额不足会显示「还差 X 金币」。
- 属性映射集中在 `PlayerWorkbench/public/ratings.mjs`。第一版占位为：

  - 四维：后坐力控制、据枪稳定性、操控速度、腰射精度，每枪基础整数由 Studio 字段公式计算（0–100 截断），每个配件的整数增减只由配件 `mods` 决定，可跨适配枪共享。
  - 15 项细项：头部伤害、胸部伤害、腹部伤害、四肢伤害；腰射垂直后坐力、开镜垂直后坐力、水平后坐力上限；开镜时间、开镜移速、跑射延迟；开镜晃动（占位 0.4°）、受击上抬（占位 1.1°）；腰射基础散布、腰射最大散布、腰射恢复速度。胸/腹/四肢当前用身体伤害。
  - 页内「其他 Studio 参数」补充衰减、换弹、机动等字段，不计入 15 项。
  - 屏息时长为基础 20 秒，配件修正占位为 0；`ratings.breathSeconds()` 预留了配件百分比字段，当前 Studio 没有该字段。
  - 四维变化档位：绝对值 1–3 一格、4–6 两格、7 起三格；其他属性百分比变化档位：至 5% 一格、>5%–10% 两格、>10% 三格。收益绿、削弱红。详情页显示原厂 → 当前及箭头颜色；「初始属性」切换只显示/隐藏原厂白色竖线，进度条仍表示当前值。
  - 五页详情弹窗左侧五页导航，中间评分/细项，右侧人体四区占位图；独立弹窗在改枪台打开。

### 数据与失效定义

- 物品目录来自当前生效调参配置；定义消失后，实例保留并标为「待处理」。仓库里定义缺失的配件不能出售/安装；枪上有定义缺失的已安装配件时，该枪的改装、方案应用和出售会被禁用并给出说明（装备/卸下仍可用）。
- `equipment.json` 生成时跳过定义缺失的配件；枪械定义缺失时对应槽位输出 `null`。不会因为定义消失而崩溃或删除实例。

## 服务 API

全部为同源 JSON，POST 需 `Origin: http://127.0.0.1:<port>` 和 `Content-Type: application/json`。

- `GET /api/state`
- `POST /api/buy`、`/api/favorite`、`/api/move`、`/api/sort`
- `POST /api/equip`、`/api/unequip`
- `POST /api/sell-gun`、`/api/sell-batch`
- `POST /api/install`、`/api/buy-install`、`/api/uninstall`
- `POST /api/plan/save`、`/api/plan/rename`、`/api/plan/delete`、`/api/plan/apply`
- 不存在任何玩家重置路由；`POST /api/reset` 等会返回 404。

失败操作会先克隆存档并在成功后保存，因此金币、物品、交易记录、安装关系不会部分生效。交换失败返回 `SWAP_FAILED`；余额不足返回 `INSUFFICIENT_FUNDS` 并带 `deficit`。

## 策划工作台接入

- `Studio/server.mjs` 新增 `POST /api/player/reset`，要求两次确认（Studio 网页二次弹窗），清空玩家资料并保留调参配置；随后重新生成 `equipment.json`。
- Studio 保存配置成功后同步重算 `equipment.json`。如果玩家主档与备份都损坏，Studio 保存仍成功，但跳过装备同步并在页面提示用「重置玩家资料」处理。
- Studio 新增「物品尺寸」页（设置页「玩家资料」面板也有入口）和 `GET/POST /api/sizes`：
  - `GET /api/sizes` 返回当前 `sizes` 与当前生效配置列出的 `items`（`kind`、`id`、`name`、`slot`、`width`、`height`、`defaultWidth`、`defaultHeight`）。
  - `POST /api/sizes` 接受 `{guns?: {id: [宽, 高]}, parts?: {id: [宽, 高]}}`，只允许枪械/配件条目、合法 ID 和 1–10/1–5 的整数；原子写入 `PlayerWorkbench/sizes.json`，保留槽位默认值和未列出的历史项。尺寸签名变化时立即让玩家工作台重排仓库；玩家主档双损坏时仍保存尺寸，但返回整理警告。
  - 仅真实工程布局 `<root>/Saved/Balance` 提供该接口；隔离的临时 Studio 测试目录返回 409，不触碰真实尺寸文件。
- Studio「游戏分配」现在只把 AI 工厂武器作为有效分配项；`range`/`match` 仍保留在数据结构和页面中，但明确标注为「旧测试夹具（不再用于玩家）」，仅用于旧测试夹具和兼容。玩家测试场与正式对局的两把主武器由 PlayerWorkbench 的 `Saved/Player/equipment.json` 决定。武器页的分配标签也改为「旧测试夹具」与「AI 工厂武器」。
- 只有 Studio 的配置目录为真实工程布局 `<root>/Saved/Balance` 时才碰玩家存档；现有 Studio 测试使用临时目录，不触发也不污染玩家数据。

## 测试

Node 24 环境（本机也可用 `C:\Users\Administrator\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\node\bin\node.exe`）：

```powershell
$node = 'C:\Users\Administrator\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\node\bin\node.exe'
& $node --test `
  PlayerWorkbench/tests/domain.test.mjs `
  PlayerWorkbench/tests/store.test.mjs `
  PlayerWorkbench/tests/equipment.test.mjs `
  PlayerWorkbench/tests/studio.test.mjs `
  PlayerWorkbench/tests/http.test.mjs `
  PlayerWorkbench/tests/ratings.test.mjs `
  PlayerWorkbench/tests/sizes-editor.test.mjs `
  Studio/tests/balance.test.mjs
```

覆盖：初始空档与金币、备份/恢复、双损坏拦截、重置后旧备份不复活、自动入库/增页、拖拽空位与跨页、交换失败布局不变、整理清空页、同型号双枪独立配件、整枪/批售、部分配件出售保留安装、取消/失败不记账、第 101 条挤出最早、20 条分页、五套方案覆盖/重命名/清除/应用缺件/余额差额/兼容失败原子性、尺寸变化触发整理、Studio 尺寸 API 的列表/合并/范围校验/保留槽位默认与未知项/触发玩家整理、失效定义待处理、equipment 字段/秒换算/备弹/visuals、Studio 保存同步与重置、HTTP 权限和错误码。

可选的真实浏览器冒烟（需要 Chrome 或 Edge，脚本自动启动后关闭，不读取真实 `Saved/Player`）：

```powershell
& $node PlayerWorkbench/tools/ui-smoke.mjs
& $node PlayerWorkbench/tools/studio-reset-smoke.mjs
```

`ui-smoke.mjs` 会在临时目录预置玩家数据，验证仓库网格、搜索过滤、购买后余额/弹窗保持、出售页、仓库出售入口、收藏星标、交易记录、改枪台八槽位/四维/五方案/槽位指向线、候选比较、预安装、五页详情、方案应用确认、拖拽与装备、屏幕边缘停留翻页；`studio-reset-smoke.mjs` 验证 Studio 的二次确认重置、旧测试夹具/AI 武器文案、物品尺寸页的列出/保存/保留槽位默认与未知项。截图写入系统临时目录，不进入仓库。

## 第一版未完成或占位

- 改枪台预安装不持久化；刷新页面会丢失。方案保存/应用本身持久化。
- 槽位指向线的安装位置是近似锚点占位；枪图、配件图标和商品图均为现有 Studio SVG/色块/文字。
- 详细属性基础公式、四维整数增减、15 项细项（两处占位）、屏息 20 秒和人体四区图为占位映射，正式属性表与美术稿到位后替换。
- 拖拽翻页只在已存在的页之间；新页只在自动入库放不下时创建。
- 未修改 `Source/Arena` 或任何 UE 运行时/编译代码；未做 Git 提交或推送。
