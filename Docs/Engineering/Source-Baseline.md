# Godot 源工程基线与复跑记录

源路径：Z:/WSW/spirit-codex，提交 987c87d5a0298ba64bef40f56f95c486b1f2f1ea。本次用 git archive HEAD 建临时副本，先 headless --import，再分别执行脚本。引擎：Godot 4.7.2.stable.official.ed1daf0bf。以下不是 UE 测试，也不是设备性能认证。

## 阅读范围与证据

目录盘点：src 有 373 个 GDScript、63 个场景；data 有 141 个 JSON、50 个场景；tests 有 98 个 GDScript。不是逐行人工审完所有脚本或第三方素材。架构审读从 STATUS/HANDOVER 追到领域与服务、调用点和测试。下面的路径均相对源提交。

| 主题 | 可追溯入口 | 影响的 UE 决策 |
|---|---|---|
| 游戏装配、遭遇、预备技 | src/views/game/game_root.gd、src/services/encounter_service.gd、src/domain/combat/reserve_buff_rules.gd | 宿主拆开；B1/B2 只读同一份战前快照 |
| 状态与行动 | src/domain/combat/buff_rules.gd、action_value_timeline.gd、battle_session.gd（后两者同目录） | 五种期限口径、旧叠层字段兼容、插入队列独立 |
| 世界与时间 | docs/systems/世界时间.md、src/services/world_time_service.gd、tests/world_time_smoke.gd | 值时钟、显式暂停、休息作为同步事务 |
| 数据与存档 | docs/engineering/模块化存档规范.md、src/services/save_service.gd、各 VM 的 register_subsystem | 逻辑注册与物理块分离、队列屏障、清单最后发布 |
| UI | src/services/ui_router_service.gd、tests/ui_stack_smoke.gd、docs/ui/组件目录.md | 转场排队、基底保护、原子换栈 |
| 工程占位 | docs/STATUS.md、native/combat_core、src/domain/roguelike | 不把预留目录当作已实现的原生库或玩法 |

## 复跑

在独立副本与测试用户目录运行，不对真实玩家档操作。PowerShell 示例（当前目录为副本）：

```powershell
$env:APPDATA = Join-Path $PWD 'userdata'
$g = 'Z:\Godot\Godot_v4.7.2-stable_win64_console.exe'
& $g --headless --path . --import
& $g --headless --path . --script res://tests/world_time_smoke.gd
```

批次以每个脚本单独进程运行，65 秒超时。摘要：{"有 ERROR，待分类":14,"断言通过":73,"失败/超时":1,"无标准结束标记":10}。ERROR 列是以 ERROR:/SCRIPT ERROR: 开头的日志行数，未抵扣预期故障注入，也不等价于官方验收器结论。缺标准结束标记的压测需按指标判定。reserve_skill 首轮出现退出阶段 RID/resources 泄漏，不能只按退出码放行。源仓 tools/verify_acceptance.py 的错误白名单与指标判定仍应作为正式验收依据。原始批次日志位于本机临时目录（不是长期归档）：C:\Users\ADMINI~1\AppData\Local\Temp\scbaseline.03QfWn\auditlogs。

| 脚本 | 退出码 | 零失败结束标记 | ERROR 行 | 本批观察 |
|---|---:|---|---:|---|
| attribute_owner_smoke.gd | 0 | 有 | 3 | 有 ERROR，待分类 |
| battle_damage_numbers_smoke.gd | 0 | 有 | 0 | 断言通过 |
| battle_intro_smoke.gd | 0 | 有 | 0 | 断言通过 |
| battle_loading_smoke.gd | 0 | 有 | 0 | 断言通过 |
| battle_rules_smoke.gd | 0 | 有 | 0 | 断言通过 |
| battle_session_smoke.gd | 0 | 有 | 0 | 断言通过 |
| battle_ui_smoke.gd | 0 | 有 | 0 | 断言通过 |
| character_progression_smoke.gd | 0 | 有 | 0 | 断言通过 |
| character_skill_ui_smoke.gd | 0 | 有 | 0 | 断言通过 |
| checkpoint_smoke.gd | 0 | 有 | 4 | 有 ERROR，待分类 |
| chest_smoke.gd | 0 | 有 | 0 | 断言通过 |
| chest_ui_smoke.gd | 0 | 有 | 0 | 断言通过 |
| color_fill_smoke.gd | 0 | 有 | 0 | 断言通过 |
| crouch_lane_smoke.gd | 124 | 无 | 20 | 失败/超时 |
| damage_feedback_smoke.gd | 0 | 有 | 0 | 断言通过 |
| debug_build_gate_smoke.gd | 0 | 有 | 0 | 断言通过 |
| dialogue_monster_pool_smoke.gd | 0 | 有 | 0 | 断言通过 |
| encounter_integration_smoke.gd | 0 | 有 | 4 | 有 ERROR，待分类 |
| equip_ring_smoke.gd | 0 | 有 | 0 | 断言通过 |
| equip_save_smoke.gd | 0 | 无 | 0 | 无标准结束标记 |
| equip_system_smoke.gd | 0 | 有 | 3 | 有 ERROR，待分类 |
| exploration_camera_smoke.gd | 0 | 有 | 0 | 断言通过 |
| exploration_smoke.gd | 0 | 有 | 0 | 断言通过 |
| exp_system_smoke.gd | 0 | 有 | 0 | 断言通过 |
| foot_dust_pool_smoke.gd | 0 | 有 | 0 | 断言通过 |
| gacha_resources_smoke.gd | 0 | 有 | 0 | 断言通过 |
| gacha_smoke.gd | 0 | 有 | 0 | 断言通过 |
| gacha_ui_smoke.gd | 0 | 有 | 0 | 断言通过 |
| game_audio_smoke.gd | 0 | 无 | 0 | 无标准结束标记 |
| game_root_smoke.gd | 0 | 有 | 1 | 有 ERROR，待分类 |
| gm_command_vm_smoke.gd | 0 | 有 | 0 | 断言通过 |
| hud_bottom_bar_smoke.gd | 0 | 有 | 0 | 断言通过 |
| interaction_smoke.gd | 0 | 有 | 0 | 断言通过 |
| inventory_ui_smoke.gd | 0 | 有 | 0 | 断言通过 |
| inventory_vm_smoke.gd | 0 | 有 | 0 | 断言通过 |
| locomotion_smoke.gd | 0 | 有 | 0 | 断言通过 |
| minimap_smoke.gd | 0 | 有 | 4 | 有 ERROR，待分类 |
| mobile_diagnostics_smoke.gd | 0 | 无 | 0 | 无标准结束标记 |
| monster_ai_smoke.gd | 0 | 有 | 0 | 断言通过 |
| monster_balance_smoke.gd | 0 | 有 | 0 | 断言通过 |
| monster_integration_smoke.gd | 0 | 有 | 0 | 断言通过 |
| monster_perception_stress.gd | 0 | 有 | 0 | 断言通过 |
| monster_platform_smoke.gd | 0 | 有 | 0 | 断言通过 |
| monster_restore_smoke.gd | 0 | 有 | 0 | 断言通过 |
| monster_window_smoke.gd | 0 | 有 | 0 | 断言通过 |
| moving_platform_smoke.gd | 0 | 有 | 0 | 断言通过 |
| object_pool_smoke.gd | 0 | 有 | 0 | 断言通过 |
| occlusion_silhouette_smoke.gd | 0 | 有 | 0 | 断言通过 |
| one_way_platform_smoke.gd | 0 | 有 | 0 | 断言通过 |
| overview_ui_smoke.gd | 0 | 有 | 0 | 断言通过 |
| perf_smoke.gd | 0 | 有 | 0 | 断言通过 |
| pillar_smoke.gd | 0 | 有 | 0 | 断言通过 |
| pixelfx_gpu_smoke.gd | 0 | 有 | 0 | 断言通过 |
| platform_assist_smoke.gd | 0 | 有 | 0 | 断言通过 |
| platform_layout_smoke.gd | 0 | 有 | 0 | 断言通过 |
| player_attributes_smoke.gd | 0 | 有 | 0 | 断言通过 |
| player_exploration_smoke.gd | 0 | 有 | 0 | 断言通过 |
| project_ui_font_smoke.gd | 0 | 无 | 0 | 无标准结束标记 |
| prologue_flow_smoke.gd | 0 | 有 | 0 | 断言通过 |
| quiet_lane_jump_smoke.gd | 0 | 有 | 4 | 有 ERROR，待分类 |
| relic_equipment_ui_smoke.gd | 0 | 有 | 0 | 断言通过 |
| reserve_skill_smoke.gd | 0 | 有 | 6 | 有 ERROR，待分类 |
| resource_inventory_smoke.gd | 0 | 有 | 0 | 断言通过 |
| retreat_grace_smoke.gd | 0 | 有 | 6 | 有 ERROR，待分类 |
| richtext_smoke.gd | 0 | 有 | 0 | 断言通过 |
| room_editor_smoke.gd | 0 | 无 | 0 | 无标准结束标记 |
| runtime_log_smoke.gd | 0 | 无 | 0 | 无标准结束标记 |
| run_lane_smoke.gd | 0 | 无 | 4 | 有 ERROR，待分类 |
| save_system_smoke.gd | 0 | 有 | 0 | 断言通过 |
| stamina_smoke.gd | 0 | 有 | 0 | 断言通过 |
| talent_meteor_smoke.gd | 0 | 有 | 0 | 断言通过 |
| team_smoke.gd | 0 | 有 | 0 | 断言通过 |
| tectonic_battle_smoke.gd | 0 | 有 | 0 | 断言通过 |
| tectonic_character_smoke.gd | 0 | 有 | 0 | 断言通过 |
| text_reveal_smoke.gd | 0 | 有 | 0 | 断言通过 |
| touch_controls_smoke.gd | 0 | 有 | 0 | 断言通过 |
| training_waves_smoke.gd | 0 | 有 | 0 | 断言通过 |
| ui_adapt_isolation_smoke.gd | 0 | 有 | 0 | 断言通过 |
| ui_components_smoke.gd | 0 | 有 | 4 | 有 ERROR，待分类 |
| ui_design_smoke.gd | 0 | 有 | 0 | 断言通过 |
| ui_geometry_smoke.gd | 0 | 有 | 0 | 断言通过 |
| ui_key_badge_smoke.gd | 0 | 有 | 0 | 断言通过 |
| ui_motion_smoke.gd | 0 | 有 | 0 | 断言通过 |
| ui_navigation_smoke.gd | 0 | 有 | 0 | 断言通过 |
| ui_perf_smoke.gd | 0 | 有 | 0 | 断言通过 |
| ui_stack_smoke.gd | 0 | 有 | 0 | 断言通过 |
| ui_tokens_smoke.gd | 0 | 有 | 0 | 断言通过 |
| weapon_detail_smoke.gd | 0 | 有 | 4 | 有 ERROR，待分类 |
| world_backdrop_smoke.gd | 0 | 无 | 0 | 无标准结束标记 |
| world_coin_pickup_smoke.gd | 0 | 无 | 0 | 无标准结束标记 |
| world_devices_smoke.gd | 0 | 无 | 0 | 无标准结束标记 |
| world_hint_smoke.gd | 0 | 有 | 0 | 断言通过 |
| world_loading_smoke.gd | 0 | 有 | 4 | 有 ERROR，待分类 |
| world_seamless_smoke.gd | 0 | 有 | 4 | 有 ERROR，待分类 |
| world_streaming_smoke.gd | 0 | 有 | 0 | 断言通过 |
| world_time_smoke.gd | 0 | 有 | 0 | 断言通过 |
| zodiac_abilities_smoke.gd | 0 | 有 | 0 | 断言通过 |
| zodiac_wheel_smoke.gd | 0 | 无 | 0 | 无标准结束标记 |
