# Battle Legends 开发日志

## 第一阶段
- 将 5v5 规则和数据移入 GameMode、GameState 和 PlayerState。角色独立生成，AI 使用导航，双方共享伤害和射击逻辑。爆头区域跟随角色胶囊高度。
- 增加 BP_Player、BP_Bot、BP_TeamDeathmatch、DA_Infantry 和可编辑地图 L_Deathmatch。第一、第三人称模型与枪械组件分离，增加冲刺滑铲和蹲伏。
- 验证通过 ArenaEditor 编译、蓝图保存、10 人开局、9 名 AI 移动、滑铲、开镜、换弹、复活和 100 杀自动对局。一次对局以 100 比 99 结束，模拟 Enter 后再次生成 10 人。
- 目前仍使用 Manny 占位模型与动画序列，未接入专用手臂、行为树、UMG 或联机。自动截图只覆盖部分角度，无法替代玩家手感验收。

## pre-phase1
- 原有单机 5v5、100 杀结算、运行时地图与持枪动画。资源路径写死、玩家管理全部 AI、地图无法直接编辑。
