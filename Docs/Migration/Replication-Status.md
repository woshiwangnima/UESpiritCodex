# Player-visible replication status

[Reserve integration, 20261214](Runs/20261214-075545-reserve-assets/integrate.md): imported definitions compile into the reserve activation rule and its isolated Win64 automation test passed. E/button activation, live cost, cooldown and HUD updates are not integrated; no player-facing reserve cast is counted. The focused UI intent test failed on the target label.

Last reviewed: [20261214-044848 gameplay acceptance](Runs/20261214-044848-gameplay/acceptance.md). **Partial prototype; majority of Godot gameplay not demonstrated.** The opt-in Adventure mode loaded in an isolated Win64 editor build. No rendered playthrough or packaged build was accepted. [Integration recheck and handover](Runs/20261214-050456-journey/handover.md): both known compile fixes are now in shared source; a fresh isolated editor build and 64 tests passed. The earlier run did not exercise restart. [Adventure persistence](Runs/AdventurePersistence/handover.md) now has an isolated build and passing file-backed coordinator restart regression. [Network Adventure four-process run](Runs/NetworkAdventure/four-player.md) verified separate world admission and party opt-in, guest-led confirmation, member-owned basic attacks, outsider exclusion and a file-backed host lookout receipt. Rendered play, touch and device builds remain unverified. Test counts are not a percentage of gameplay reproduced.

| Player action | What is available in Adventure | What prevents acceptance |
|---|---|---|
| Start or resume | Native profile; title Continue validates and restores committed state | Fresh reader tested; no rendered title or two-process relaunch trace |
| Wake and explore | Nine Stand up commands; five translated rooms, GAS walk/run/crouch/jump gates | Button substitutes for hit-testing. Room presentation, belt movement and traversal with real input not accepted |
| Interact and recover | Committed checkpoint, pickup and tutorial state; proximity recruit | Anchor rest, chest and persistent respawn loop unverified |
| Fight a lookout | [Rendered WBP_Battle acceptance](Runs/PrologueArtBattle/handover.md): staged recruit, selected slime, seven basic attacks, victory and return to WorldHUD. CC0 shield marker visible in L_Prologue. | Target caption appeared blank; traversal to recruit, guard/cancel, packaged and device input not tested in this run |
| Manage party and equipment | [Profile gameplay](Runs/ProfileGameplay/handover.md): select a lead by slot-local member instance; preview and confirm the standard-pool weapon on that lead. File-backed ownership reload tested | No rendered interaction trace, battle stat integration or multi-team editor |
| Exchange or pull | Inventory offers single standard pulls, result text and ticket balance. First claims redeem in the same commit as spend and RNG; fresh-reader test covers character and weapon | No exchange, limited banner or ten-pull UI; no rendered pull trace |
| Read HUD and navigate | Title, world, party, inventory and duel pages wired; intent test passed | Clock not presented; no accepted controller focus, touch, room art, audio or visual comparison |
| Play beyond the prototype | No evidence of broader playable content in this mode | Additional rooms, traversal interactions, enemies, campaign progression, packaging and device tests outstanding; co-op not verified |

**Latest Windows acceptance:** [Run record, failures and screenshots](Runs/WindowsAcceptance/handover.md). A Slate-inclusive capture shows the title; Windows mouse input opened New game at 0/9 and Continue restored 1/9 after process relaunch. Fresh profiles now match Godot's zero standard tickets; the 20-ticket fixture is test-only. Four loopback processes verified B leading, C requesting, D outside the party and non-participant host A reloading one reward receipt (60 gold, 120 XP). The automation selection passed 11/11; duplicate settlement is service-tested, not a network retry. Separate room server and packaged build remain unverified.

**Path to majority coverage:** Start with a new native slot, traverse the prologue, rest at an anchor, recruit, fight, settle once and reload with the same location, roster and balances. Then expand room and enemy coverage against source fixtures, connect progression/equipment and warp to the same profile, and verify real input and presentation. Record expected and observed states plus a rendered playthrough before promoting any row to playable. No zodiac implementation or foreign player-save import is in scope.

| 界面语言 | [中文实拍与交接](Runs/LocalizedUI/README.md)：标题、背包已见中文 | 英文切换、重启、战斗及打包未验收 |

序章玩法增量：实际探索玩家已接入 0.12 秒落地跳跃预输入；瞭望点 WBP_Battle 新增无目标放弃行动。隔离构建成功，两项规则自动化通过；不代表渲染输入或联机验收。[中文交接与验证范围](Runs/MovementBattleLocale/README.md)
