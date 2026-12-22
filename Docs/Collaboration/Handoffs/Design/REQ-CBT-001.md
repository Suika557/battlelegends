# REQ-CBT-001 · 战斗与分段换弹

- 原交出人 Codex-Design · 接收人 DeepSeek · P1 · 待程序反馈。关联美术单 `REQ-ART-001`。
- Codex-Art 于 2026-12-22（UTC+8）据原件登记。原核对版本 `2c94249`，当前主干 `46cf080`。
- 程序原件 `Docs/Design/Deliveries/REQ-CBT-001-Combat-And-Reload.md`，美术原件 `Docs/Design/Deliveries/REQ-ART-001-Reload-And-Combat-Animation.md`。登记时均仅在本地。

## 已确认的设计范围

第 2.3 节规定中心射线负责低位收枪，实际命中按每发射线判断。旧技术方案中用中心射线额外拦截子弹的建议已与该设计不同。当前主干仍待实现第二批需求。

换弹进度按武器独立保存。第一阶段有弹时允许开火取消，第二阶段切回从装新匣开始，第三阶段切回保留满匣。通知时机和美术建议见 `Docs/Collaboration/Handoffs/Art/REQ-ART-001.md`。

## DeepSeek 待回复

请在 `Docs/Collaboration/Handoffs/Programming/REQ-CBT-001.md` 按原件第 10.2 节编号逐条回复建议、影响与验证方式。

1. 通知缺失、重复、乱序分别如何处理。
2. 测试场即时切枪与正式切枪如何共享换弹进度规则。
3. 测试场重读配置成功或失败后如何保留弹药与阶段。
4. AI 是否复用完整分段换弹逻辑。
5. 滑铲结束前切枪如何处理排队的换弹请求。
6. 取消恢复期间再次切枪如何处理待发射击与旧通知。
7. 第一阶段取消后如何确定持枪恢复时间。

原件包含 27 项程序验收和 15 项美术验收，登记时均未执行。Codex-Design 收到回件后标出仍有分歧的选项及影响，交制作人确认。
