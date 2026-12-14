# Windows acceptance: title, profile and listen-host reward

UE 5.9 Win64 Development Editor, isolated copy `Z:/SCAccept-DfHprX` (Source, Config, Content, uproject only). Logs referenced below live in that copy. No shared Saved tree, shared editor or Android tooling used.

## Title and profile

The [previous HighResShot 1 frame](prior-viewport.png) is scene evidence, not evidence of an absent title. In UE's GameViewportClient.cpp, screenshot processing takes the Slate window path when UI is requested, otherwise it reads the viewport. On Template_Default with SCAdventureMode, `-game -windowed -ResX=960 -ResY=540` and `-ExecCmds="Shot ShowUI"` produced the [empty-slot title](title-empty.png): New game active, Continue dim. No title widget fix was required.

Windows mouse down/up at client (480,30) selected New game: [world, 0/9](new.png). A click at (480,50) advanced [Stand up to 1/9](tap.png); (480,98) opened [Inventory](inventory.png). Closed the isolated window, reopened the same project and slot: [existing-slot title](title-existing.png). Mouse click at (480,54) on Continue [restored 1/9](continued.png), distinguishing load from a fresh start. Title images are engine ShowUI captures; action results are client-area screen captures. Logs: title.log, relaunch.log, continue.log. Initial input helper had a Win32 argument conversion error (no click); an intermediate relaunch refused input on the focus guard. Successful retry checked the window under the click coordinate.

Godot `src/domain/progression/progression_account_state.gd` initializes standard tickets to 0 and defaults missing saved balances to 0. Removed native NewProfile's 20-ticket allowance. ProfilePullJourney now asserts zero and refuses an unfunded pull before publishing a funded snapshot solely in its GUID-named automation slot. No grant on launch or load. This checks the standard-ticket rule, not whole-profile parity.

## Four separate processes

`netA.log` through `netD.log`: Entry listen host (`?listen?game=/Script/UESpiritCodex.SCNetworkAdventure`) and three clients, port 29791, `-MULTIHOME=127.0.0.1 -game -NullRHI -Unattended -NoSound -nomcp -SCNetworkRole=A|B|C|D`. Non-shipping smoke driver previously joined A and waited for three party members; it now leaves A out and waits for B and C. No changes to production reward authority.

A (`host`) admitted three guests and stayed out of the encounter. C (`A8C27DFD4F59D36B28FADA8622B817B7`) requested; B (`0244092445A7636B251982AF4E39F7EF`) confirmed as leader. D (`EB3A90CE4812ACE3C296ADA79345109C`) was a world member outside the party. One host settlement: `accepted=1 reloaded=1 receipts=1 gold=60 xp=120`. This is a host sandbox save, not a guest or standalone profile. Network run observed one settlement, not replay of a settlement RPC. Duplicate settlement and unchanged reward are separately covered by the service regression. Processes stopped after observation; disconnect not tested.

## Build and tests

`build.log`: isolated 64-action build succeeded. `tests.log`: `Automation RunTests SpiritCodex.+SC.Integration.Coop` returned 11 successes: PersistenceJourney, ProfilePullJourney, Duel, ProfileAndBinding, SourceRules, AvatarAndUnlocks, ABCDLeadershipControlAndHostRewardAuthority, CancelRejectMoveLeaveAndLeaderChangeInvalidateRequests, HostWorldJoinLeaveIsIdempotentAndLimitedToFour, NonVictoryRewardsAreRejectedAndSettlementIsAtomic, TimeoutMonsterLossAndDisbandInvalidatePendingRequests. `final-build.log`: incremental rebuild after smoke-role adjustment succeeded; four-process run used this build. No separate room-server run, packaged build, Android check, or full rendered combat playthrough claimed.
