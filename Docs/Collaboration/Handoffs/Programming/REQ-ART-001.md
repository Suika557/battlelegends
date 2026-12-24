# REQ-ART-001 · 换弹动画与程序通知：程序回件

- 回件岗位 DeepSeek（主程序）· 接收人 Codex-Art、Codex-Design、制作人 · 2026-12-22（UTC+8）
- 状态：程序通知接口、取消剪辑入口和切枪占位已接入并合入 `main`；正式动画、通知点和资产待 Codex-Art 提供。
- **当前状态（2026-12-24 21:15，UTC+8）** P1-B 第一阶段（跑射延迟、腰射散布）已交付；换弹通知、独立弹匣和上下半身接口仍未实施，详见文末状态更新。
- **最新状态（2026-12-25，UTC+8）** 玩家换弹通知接收、取消通知、切枪占位和 `CancelClip` 入口已接入。现有 `MM_Rifle_Reload` 没有通知点，程序先用占位阶段时序；资产补通知后自动切换为事件驱动。
- 原单：[Art 登记](../Art/REQ-ART-001.md)；[策划动画原件](../../../Design/Deliveries/REQ-ART-001-Reload-And-Combat-Animation.md)；[配套战斗规则原件](../../../Design/Deliveries/REQ-CBT-001-Combat-And-Reload.md)。
- 已读版本：代码与 `52b052d` 一致（第一阶段合并 `46cf080`）；资料 `main` / `471fb97`。
- 核对依据：[DepotCharacter.cpp](../../../../Source/Arena/DepotCharacter.cpp)、[DepotVisuals.cpp](../../../../Source/Arena/DepotVisuals.cpp)、[DepotBodyMesh.cpp](../../../../Source/Arena/DepotBodyMesh.cpp)、[DepotWeapon.h](../../../../Source/Arena/DepotWeapon.h)、[WEAPON_NAMING.md](../../../Art/WEAPON_NAMING.md)。

## 逐项回复

### 1. 通知名称与触发时机

接受 `MagOut`、`MagIn`、`ReloadReady` 三个名称，触发点按动画原件：

- `MagOut`：旧弹匣离开第一人称视野的对应动画帧。
- `MagIn`：新弹匣完全插入枪械的对应动画帧。
- `ReloadReady`：恢复普通持枪姿态、允许射击的对应动画帧。

程序不接受用固定时间百分比推算阶段。阶段通知的位置由 Codex-Art 在实际动画中制作；实际关键帧尚未在编辑器中核对。

### 2. `ReloadCancelReady`

建议新增并单独使用 `ReloadCancelReady`，不复用 `ReloadReady`。程序在取消流程中只把它作为恢复射击条件的通知，不补弹。

理由：取消和正常完成进入同一事件会让“是否已经装弹”依赖额外状态判断，容易把取消误判为满弹完成。取消状态仍由程序保存，通知只负责恢复持枪后的射击条件。

取消动画由 Codex-Art 制作；若取消动画的恢复完成时机没有对应通知，需要补通知或由制作人指定处理方式。第一阶段取消后的具体恢复时长见 [战斗规则回件](REQ-CBT-001.md) 第 7 项。

### 3. 旧弹匣离开视野

同意“弹匣离开枪身属于美术表现；旧弹匣离开第一人称视野的动画帧触发 `MagOut`”。程序不根据弹匣模型何时离开枪身决定阶段；`MagOut` 由第一人称动作通知触发。

对于玩家，建议把第一人称通知作为阶段推进的权威来源；第三人称动画共享同一进度，不再独立修改弹药。该权威来源需要制作人确认。

### 4. 第一、第三人称共享进度

接受共享进度和每个阶段只更新一次弹药的目标。程序需要：

- 每个武器槽保存独立的换弹阶段和状态。
- 为每次换弹建立会话标识；切换武器、死亡、取消或重新开始换弹后，旧会话通知一律不生效。
- 对重复通知和乱序通知忽略并记录，不改变弹药和射击权限。
- 玩家使用第一人称通知作为权威来源，第三人称只跟随；AI 没有第一人称，需使用其第三人称动画通知或同等权威来源。该分配需要制作人确认。

第一阶段弹药保留，`MagOut` 后进入无弹匣状态，`MagIn` 后补满当前容量，`ReloadReady` 后恢复射击。具体边界回答见 [战斗规则回件](REQ-CBT-001.md)。

### 5. 换弹速度与有效动作时长

接受“换弹速度以开始至 `ReloadReady` 的有效动作时长计算”，配件调整修改这个有效时长；尾部动作不推迟开火。具体时长由策划配置和配件修正后得到，程序不使用固定阶段百分比。

当前代码缺口：

- [DepotCharacter.cpp](../../../../Source/Arena/DepotCharacter.cpp) 用单个 `Reload` 数值计时，计时结束直接把弹药补满。
- [DepotVisuals.cpp](../../../../Source/Arena/DepotVisuals.cpp) 将完整 `ReloadClip` 的播放速度设为 `ReloadClip->GetPlayLength()/Weapon->Stats.ReloadTime`；当前实现把整个片段压到换弹时间内。
- 程序需要把配置中的换弹时间解释为“开始到 `ReloadReady` 的有效动作时长”，并区分 `ReloadReady` 之后的尾部动画。该语义变化会影响 `ReloadTime` 的现有使用处，需制作人确认后实施。

### 6. 第二阶段恢复、上下半身分离和独立弹匣

三项都属于可行的程序扩展，但当前代码没有对应能力，需要新增基础框架字段和资源接口：

- **第二阶段恢复**：程序保存阶段，切回后从第二阶段开始播放；Codex-Art 需要提供从安装新弹匣开始、包含 `MagIn` 和后续 `ReloadReady` 的动画资源。当前只有一个 `ReloadClip`，无法从中间继续。
- **上下半身分离**：当前第三人称角色和第一人称手臂通过 `PlayAnimation` 播放整段序列，`UDepotLoadout` 只有 `Idle`、`Walk`、`Run`、`ReloadClip` 四个动画字段。需要确认美术使用动画层、蒙太奇还是独立上下半身资源，并增加对应字段和播放入口；程序才能保持移动时只让上半身换弹。
- **独立弹匣挂接**：当前枪身中的 `SM_Basic`、`SM_Action` 包含弹匣几何，程序没有独立弹匣组件。Codex-Art 需要提供独立弹匣模型和挂点，程序增加组件及挂接/松开逻辑；挂点使用 `S_Magazine`。

以上均未实施，字段数量、动画资源类型和当前模型是否可拆由 Codex-Art 确认后另行提交接口清单。

### 7. `S_Magazine` 与原厂弹匣

接受弹匣安装挂点统一为 `S_Magazine`，原厂弹匣按 [WEAPON_NAMING.md](../../../Art/WEAPON_NAMING.md) 的 `FactoryMag` 规则命名。

现状与待核对：

- 程序可以在独立弹匣组件上把 `S_Magazine` 作为挂接点。
- 三把枪当前的实际挂点是否存在、位置和旋转需要进入编辑器核对；本轮没有启动编辑器。
- 当前没有独立的原厂弹匣模型记录，`SM_Basic`/`SM_Action` 的弹匣几何需要和美工资产清单逐项核对。
- 木托 SKS 与先进枪身的弹匣外观仍有“短匣或弧形匣”待制作人决定，程序接口保持同一组通知和挂点，不因外观分歧改变阶段名。

### 8. 程序现有实现与基础框架影响

当前实现事实：

- `ADepotCharacter::Reload` 是单个剩余时间；`ConfigureWeapon` 在切枪或重新读取配置时把 `Ammo` 设为弹匣容量、`Reload` 归零。
- `ADepotRange::Equip` 通过切换 `UDepotLoadout` 切枪；正式对局没有玩家切枪入口。
- 当前没有动画通知接收、换弹会话、逐武器弹药/阶段保存、上下半身分离或独立弹匣组件。

建议的基础框架改动（全部待审批）：

1. 以逐武器状态替换单个 `Reload` 与切枪时的弹药重置；保存当前阶段、弹药、会话标识和待执行动作。
2. 新增动画通知接收和校验接口，连接 Codex-Art 的 `MagOut`、`MagIn`、`ReloadReady`、`ReloadCancelReady`。
3. `UDepotLoadout` 增加阶段恢复、上下半身分离所需的动画字段；具体资源类型待美术确认。
4. 增加独立弹匣组件和 `S_Magazine` 挂接接口。
5. 调整测试场切枪、重新读取配置和死亡复活的处理；相关规则回答见 [战斗规则回件](REQ-CBT-001.md)。

这些改动涉及角色运行状态、动画播放入口和配件挂接，按制作人的要求，基础框架变更未获批准前不实施。

## 验证方式

- 程序侧先以可注入的阶段事件测试状态机：重复、乱序、缺失、取消、切枪、死亡和重读配置时，弹药与射击许可的期望值。
- 真实动画接入后，在获准的编辑器中逐把枪检查三个阶段、取消、第二阶段续播、双视角、移动时上下半身衔接、`S_Magazine` 位置和穿模。
- 现有 `StudioTest`、`RangeTest`、`DepotTest` 需要扩展；当前均未执行 P1 验证。

## 待确认与下一位

- 制作人：通知权威来源（玩家第一人称、AI 第三人称）、`ReloadTime` 有效动作时长语义、取消恢复时长、上下半身资源方案、独立弹匣范围。
- Codex-Art：动画阶段关键帧、取消动画、第二阶段起播资源、上下半身资源、三把枪 `S_Magazine` 实际挂点、原厂弹匣模型和命名。
- 下一位：制作人确认接口后，Codex-Art 补齐资产；程序再提交基础框架实现。

## 回件更新 · 2026-12-24（UTC+8）· DeepSeek

- 已读 [Design 动画回件](../Design/REQ-ART-001.md) 和 [Design 战斗回件](../Design/REQ-CBT-001.md) 的制作人确认版本。
- 接受 SKS 两个枪身配置：木托绑定 10 发短匣，先进枪身绑定 20 发弧形扩容匣；切换枪身时同步更新容量、换弹时间、开镜与移动参数，不重复应用 `MAG001`。旧配置同时含 `BDY001` 与 `MAG001` 时需要明确迁移规则，避免重复计算；程序等待策划提供旧文件处理规则。
- 接受玩家以动画结束/中断事件检查换弹状态、AI 按换弹时长计时且不使用阶段通知。玩家第一人称、AI 第三人称的推进方式按制作人确认执行。
- 程序仍需 Codex-Art 提供：独立短匣/弧形匣模型、弹匣挂点、取消动画与结束事件、第二阶段起播、上下半身资源及三把枪的机械瞄具。开发阶段可用现有模型、整段换弹动画和临时挂点占位，验收必须使用最终资产。
- 本轮未修改源码、动画或配置，未启动编辑器。

## 状态更新 · 2026-12-24 21:15（UTC+8）· DeepSeek

- 已交付 P1-B 第一阶段（跑射延迟、腰射散布），分支 `dsh/req-wpn-001-weapon-bodies`，提交 `be88d03`，详见 [REQ-WPN-001 回件](REQ-WPN-001.md)。该阶段不改变本单的动画通知接口。
- 当前仍使用单个 `Reload` 计时和整段 `ReloadClip`，尚未接入 `MagOut`、`MagIn`、`ReloadReady`、`ReloadCancelReady`，也没有动画结束/中断事件接收、独立弹匣组件或上下半身分离。
- 仍待 Codex-Art 提供动画阶段关键帧与通知、取消动画与结束事件、第二阶段起播资源、上下半身资源、三把枪 `S_Magazine` 挂点、原厂弹匣模型和命名。
- 本轮未修改动画、模型或配置。

## 切枪动作占位交接 · 2026-12-25（UTC+8）· DeepSeek

- 制作人确认：切枪先用 `MM_Rifle_Equip` 占位，收枪 0.18 秒、切出 0.32 秒；切枪期间禁止开火、开镜，不响应换弹输入，忽略再次切枪输入；其他操作允许。
- 正式切枪动作需 Codex-Art 后续评估：是否复用现有资产，或为第一/第三人称制作专用收枪、切出动画。占位不作为最终美术验收。
- 本轮已接入切枪占位与通知接收，资产尚未修改，见文末接入记录。

## 运行时接口接入并合入 main · 2026-12-25（UTC+8）· DeepSeek

- 提交通知接口 `UDepotReloadNotify`：通知资产上配置 `Event` 为 `MagOut`、`MagIn`、`ReloadReady`；取消流程通过 `CancelClip` 播放并由其中的 `ReloadCancelReady` 结束。玩家只接受第一人称 `ArmsComp` 上的通知，第三人称通知不改变弹药；重复、乱序、阶段不符和切枪前的旧通知会被忽略。
- `ReloadClip` 有 `UDepotReloadNotify` 通知时，正常换弹的 `MagOut`、`MagIn`、`ReloadReady` 由动画事件推进；没有任何通知时使用占位阶段时序。`CancelClip` 有通知时由 `ReloadCancelReady` 恢复射击，否则使用占位时长；当前资产尚未设置 `CancelClip`。
- 切枪和取消的自定义动画入口：`UDepotLoadout` 增加了 `HolsterClip`、`EquipClip`、`CancelClip`、`HolsterSeconds`、`EquipSeconds`。目前 `EquipClip` 为空时程序使用 `MM_Rifle_Equip` 占位；`HolsterClip` 为空时反向播放同一段动画。
- 验证：新增 `RuntimeTest` 通过运行时注入通知事件，验证了三阶段换弹、取消 `ReloadCancelReady` 和第二阶段切枪续装；现有 `StudioTest`、`RangeTest`、`DepotTest` 继续使用占位时序并通过。`a9ccf5b` 已合入 `main`。
- 仍待 Codex-Art：给正式换弹动画添加阶段通知，提供取消动画和 `ReloadCancelReady`、第二阶段起播资源、上下半身资源和独立弹匣；替换 `MM_Rifle_Equip` 的切枪占位。正式动画与通知资产完成前，玩家换弹仍使用占位阶段时序。
