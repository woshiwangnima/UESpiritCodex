# 全项目 C++ 排版与日志迁移交接

覆盖 `Source/` 中运行时、编辑器、测试和头文件。排版以当前工作树为输入，不重排 include 或枚举值。反射枚举 `ESCOrdinaryMove` 保留类型和逐项中文 ToolTip；原生枚举不加 UMETA。

## 并行集成顺序

先确认共享日志类别及其他已修改文件可写，再在工程根目录对以下补丁依次执行 `git apply --check --ignore-space-change <补丁>` 和 `git apply --ignore-space-change <补丁>`。若上下文已变化，按 hunk 复核，勿强制覆盖。第二份补丁依赖第一份；类别与调用点必须作为同一批合入。未应用的补丁不计为已修改源码。

1. [已有其他改动文件的排版差异](Cpp-Style-Pending/01-owned-format.patch)
2. [共享类别与剩余 LogTemp 调用点迁移](Cpp-Style-Pending/02-log-categories-and-callers.patch)

已落地的联机日志复用 `LogSCCoop`；采集 `CoopHit`、`CoopView` 时启用 `Verbose`。其他日志事件文本保持不变以兼容旧探针。

## 验证与未决项

在实际目标工程刷新工程文件，UBT `-ProjectFiles -Game -Engine -2026` 退出 0；`py -3 Tools/Engineering/check_projects.py` 退出 0（137 个源码项）。这两项不是编译验证。`UESpiritCodexEditor Win64 Development` 构建未通过：报告了 `SCBattleSession.cpp` 的配对头顺序错误，并因共享编辑器开启 Live Coding 拒绝继续。现已将 `SCBattleSession.h` 移至首个 include；未重新验证完整编译、自动化测试或 PIE。请集成负责人在空闲的编辑器构建窗口应用并检查补丁后再验证。

## 文件清单

### 已排版（108）

- `Source/SCTitleEditor/Private/SCTitleAuthorCommandlet.cpp`
- `Source/SCTitleEditor/Private/SCTitleAuthorCommandlet.h`
- `Source/SCTitleEditor/Private/WorldHudAuthor.inl`
- `Source/UESpiritCodex/Private/Data/Definitions/SCProgressionDefinitions.cpp`
- `Source/UESpiritCodex/Private/Data/Persistence/SCNativeAnchorRestSaveAdapter.cpp`
- `Source/UESpiritCodex/Private/Data/Persistence/SCNativeAnchorRestSaveAdapter.h`
- `Source/UESpiritCodex/Private/Data/Persistence/SCPersistenceCodec.cpp`
- `Source/UESpiritCodex/Private/Data/Persistence/SCPersistenceCodec.h`
- `Source/UESpiritCodex/Private/Data/Persistence/SCPersistenceFileBackend.cpp`
- `Source/UESpiritCodex/Private/Data/Persistence/SCPersistenceFileBackend.h`
- `Source/UESpiritCodex/Private/Data/Persistence/SCPersistenceTypes.cpp`
- `Source/UESpiritCodex/Private/Data/Persistence/SCPersistenceTypes.h`
- `Source/UESpiritCodex/Private/Data/Persistence/SCSaveSlotStore.cpp`
- `Source/UESpiritCodex/Private/Data/Persistence/SCSaveSlotStore.h`
- `Source/UESpiritCodex/Private/Data/Persistence/SCWorldPersistence.cpp`
- `Source/UESpiritCodex/Private/Data/Persistence/SCWorldPersistence.h`
- `Source/UESpiritCodex/Private/Domain/BattleSession/SCBattleSession.cpp`
- `Source/UESpiritCodex/Private/Domain/BattleSession/SCBattleSession.h`
- `Source/UESpiritCodex/Private/Domain/ExplorationPlayer/SCExplorationReserve.cpp`
- `Source/UESpiritCodex/Private/Domain/ExplorationPlayer/SCExplorationReserve.h`
- `Source/UESpiritCodex/Private/Domain/PartyLoadout/SCPartyLoadout.cpp`
- `Source/UESpiritCodex/Private/Domain/PartyLoadout/SCPartyLoadout.h`
- `Source/UESpiritCodex/Private/Domain/Progression/SCExperienceCurve.cpp`
- `Source/UESpiritCodex/Private/Domain/Progression/SCExperienceCurve.h`
- `Source/UESpiritCodex/Private/Domain/Progression/SCProgressionAccount.cpp`
- `Source/UESpiritCodex/Private/Domain/Progression/SCProgressionAccount.h`
- `Source/UESpiritCodex/Private/Domain/Progression/SCProgressionSettlement.cpp`
- `Source/UESpiritCodex/Private/Domain/Progression/SCProgressionSettlement.h`
- `Source/UESpiritCodex/Private/Domain/Progression/SCProgressionTypes.cpp`
- `Source/UESpiritCodex/Private/Domain/Progression/SCProgressionTypes.h`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCActionValueTimeline.cpp`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCActionValueTimeline.h`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCBuffDefinition.cpp`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCBuffDefinition.h`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCBuffInstance.cpp`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCBuffRules.cpp`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCBuffRules.h`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCCombatUnit.cpp`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCDamageRules.cpp`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCDamageRules.h`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCShieldRules.cpp`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCShieldRules.h`
- `Source/UESpiritCodex/Private/Domain/Warp/SCWarp.cpp`
- `Source/UESpiritCodex/Private/Domain/Warp/SCWarp.h`
- `Source/UESpiritCodex/Private/Domain/WorldTime/SCWorldClock.cpp`
- `Source/UESpiritCodex/Private/Domain/WorldTime/SCWorldClock.h`
- `Source/UESpiritCodex/Private/Enums/Gameplay/SCGameplayViewModelEnums.h`
- `Source/UESpiritCodex/Private/Game/Adventure/SCAdventureCoordinator.cpp`
- `Source/UESpiritCodex/Private/Game/Adventure/SCAdventureCoordinator.h`
- `Source/UESpiritCodex/Private/Game/Adventure/SCAdventureMode.cpp`
- `Source/UESpiritCodex/Private/Game/Adventure/SCAdventureMode.h`
- `Source/UESpiritCodex/Private/Game/Adventure/SCNetworkAdventure.cpp`
- `Source/UESpiritCodex/Private/Game/Adventure/SCNetworkAdventure.h`
- `Source/UESpiritCodex/Private/Game/AnchorRoom/SCAnchorRoomGameMode.cpp`
- `Source/UESpiritCodex/Private/Game/AnchorRoom/SCAnchorRoomGameMode.h`
- `Source/UESpiritCodex/Private/Services/Coop/SCCoopService.h`
- `Source/UESpiritCodex/Private/Tests/BattleSession/SCBattleSessionTests.cpp`
- `Source/UESpiritCodex/Private/Tests/BattleSession/SCPrologueParityTests.cpp`
- `Source/UESpiritCodex/Private/Tests/Coop/SCCoopServiceTests.cpp`
- `Source/UESpiritCodex/Private/Tests/ExplorationPlayer/SCExplorationPlayerTests.cpp`
- `Source/UESpiritCodex/Private/Tests/ExplorationPlayer/SCExplorationReserveTests.cpp`
- `Source/UESpiritCodex/Private/Tests/GameplayUI/SCGameplayViewTests.cpp`
- `Source/UESpiritCodex/Private/Tests/PartyLoadout/SCPartyLoadoutTests.cpp`
- `Source/UESpiritCodex/Private/Tests/Persistence/SCAdventureJourney.cpp`
- `Source/UESpiritCodex/Private/Tests/Persistence/SCPersistenceTests.cpp`
- `Source/UESpiritCodex/Private/Tests/Progression/SCExperienceCurveTests.cpp`
- `Source/UESpiritCodex/Private/Tests/Progression/SCProgressionAccountTests.cpp`
- `Source/UESpiritCodex/Private/Tests/Progression/SCProgressionSettlementTests.cpp`
- `Source/UESpiritCodex/Private/Tests/Progression/SCProgressionTestFixtures.h`
- `Source/UESpiritCodex/Private/Tests/Prologue/SCRouteSourceTest.cpp`
- `Source/UESpiritCodex/Private/Tests/Rest/SCAnchorRestServiceTests.cpp`
- `Source/UESpiritCodex/Private/Tests/Rest/SCAnchorRestTestSaveAdapter.h`
- `Source/UESpiritCodex/Private/Tests/Rest/SCMonsterCooldownSetTests.cpp`
- `Source/UESpiritCodex/Private/Tests/Rest/SCWorldRestSubsystemTests.cpp`
- `Source/UESpiritCodex/Private/Tests/SCTitleLocaleProbe.cpp`
- `Source/UESpiritCodex/Private/Tests/TurnCombat/SCActionValueTimelineTests.cpp`
- `Source/UESpiritCodex/Private/Tests/TurnCombat/SCBuffRulesTests.cpp`
- `Source/UESpiritCodex/Private/Tests/TurnCombat/SCDamageShieldTests.cpp`
- `Source/UESpiritCodex/Private/Tests/TurnCombat/SCTurnCombatFixtures.cpp`
- `Source/UESpiritCodex/Private/Tests/TurnCombat/SCTurnCombatFixtures.h`
- `Source/UESpiritCodex/Private/Tests/Warp/SCWarpTests.cpp`
- `Source/UESpiritCodex/Private/Tests/World/SCWorldClockTests.cpp`
- `Source/UESpiritCodex/Private/UESpiritCodex.cpp`
- `Source/UESpiritCodex/Private/UESpiritCodex.h`
- `Source/UESpiritCodex/Private/UI/Gameplay/SCGameplayView.cpp`
- `Source/UESpiritCodex/Private/UI/Gameplay/SCGameplayView.h`
- `Source/UESpiritCodex/Private/UI/Gameplay/SCGameplayViewModel.cpp`
- `Source/UESpiritCodex/Private/UI/Gameplay/SCGameplayViewModel.h`
- `Source/UESpiritCodex/Private/UI/Gameplay/SCInterfaceLanguage.h`
- `Source/UESpiritCodex/Private/UI/Gameplay/SCTitleScreen.cpp`
- `Source/UESpiritCodex/Private/UI/Gameplay/SCTitleScreen.h`
- `Source/UESpiritCodex/Private/UI/ViewModels/SCWorldClockViewModel.h`
- `Source/UESpiritCodex/Private/UI/Widgets/SCInstrumentPainter.h`
- `Source/UESpiritCodex/Private/UI/Widgets/SCRadarChart.cpp`
- `Source/UESpiritCodex/Private/UI/Widgets/SCRadarChart.h`
- `Source/UESpiritCodex/Private/UI/Widgets/SCWorldClockView.cpp`
- `Source/UESpiritCodex/Private/UI/Widgets/SCWorldClockView.h`
- `Source/UESpiritCodex/Private/World/ExplorationPlayer/SCExplorationPlayer.cpp`
- `Source/UESpiritCodex/Private/World/ExplorationPlayer/SCExplorationPlayer.h`
- `Source/UESpiritCodex/Private/World/Prologue/SCPrologueRoute.cpp`
- `Source/UESpiritCodex/Private/World/Prologue/SCPrologueRoute.h`
- `Source/UESpiritCodex/Private/World/Rest/SCAnchorRestSaveAdapter.h`
- `Source/UESpiritCodex/Private/World/Rest/SCAnchorRestService.cpp`
- `Source/UESpiritCodex/Private/World/Rest/SCAnchorRestService.h`
- `Source/UESpiritCodex/Private/World/Rest/SCMonsterCooldownSet.cpp`
- `Source/UESpiritCodex/Private/World/Rest/SCMonsterCooldownSet.h`
- `Source/UESpiritCodex/Private/World/Rest/SCWorldRestSubsystem.cpp`
- `Source/UESpiritCodex/Private/World/Rest/SCWorldRestSubsystem.h`

### C# 构建规则（非 C++）（4）

- `Source/SCTitleEditor/SCTitleEditor.Build.cs`
- `Source/UESpiritCodex/UESpiritCodex.Build.cs`
- `Source/UESpiritCodex.Target.cs`
- `Source/UESpiritCodexEditor.Target.cs`

### 已有其他改动（保持工作树内容）（5）

- `Source/UESpiritCodex/Private/Core/Logging/LogCategoryDefine.cpp`
- `Source/UESpiritCodex/Private/Data/Definitions/SCCharacterTemplates.cpp`
- `Source/UESpiritCodex/Private/Game/Adventure/SCAdventureGm.cpp`
- `Source/UESpiritCodex/Private/Services/Coop/SCCoopService.cpp`
- `Source/UESpiritCodex/Public/Core/Logging/LogCategoryDefine.h`

### 生成表（由生成器管理）（4）

- `Source/UESpiritCodex/Private/Data/Definitions/SCProgressionDefinitions.generated.cpp`
- `Source/UESpiritCodex/Private/Data/Definitions/SCReserveDefinitions.generated.inl`
- `Source/UESpiritCodex/Private/Domain/Warp/SCWarpCatalog.inl`
- `Source/UESpiritCodex/Private/World/Prologue/SCRoomTable.inl`

### 无需排版改动（16）

- `Source/UESpiritCodex/Private/Data/Definitions/SCProgressionDefinitions.h`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCBuffInstance.h`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCCombatParameters.h`
- `Source/UESpiritCodex/Private/Domain/TurnCombat/SCCombatUnit.h`
- `Source/UESpiritCodex/Private/Enums/BattleSession/SCBattleSessionEnums.h`
- `Source/UESpiritCodex/Private/Enums/Coop/SCCoopServiceEnums.h`
- `Source/UESpiritCodex/Private/Enums/Persistence/SCPersistenceEnums.h`
- `Source/UESpiritCodex/Private/Enums/Progression/SCExperienceCurveEnums.h`
- `Source/UESpiritCodex/Private/Enums/Progression/SCProgressionAccountEnums.h`
- `Source/UESpiritCodex/Private/Enums/Rest/SCAnchorRestEnums.h`
- `Source/UESpiritCodex/Private/Enums/TurnCombat/SCBuffDefinitionEnums.h`
- `Source/UESpiritCodex/Private/Enums/TurnCombat/SCCombatEnums.h`
- `Source/UESpiritCodex/Private/UI/ViewModels/SCWorldClockViewModel.cpp`
- `Source/UESpiritCodex/Private/World/ExplorationPlayer/SCJumpBuffer.h`
- `Source/UESpiritCodex/Private/World/Rest/SCAnchorRestTypes.h`
- `Source/UESpiritCodex/Public/Enums/ExplorationPlayer/SCOrdinaryMove.h`

