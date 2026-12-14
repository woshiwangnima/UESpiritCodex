# Network Adventure handover

`Private/Game/Adventure/SCNetworkAdventure.{h,cpp}` adds an opt-in listen GameMode and owning PlayerController. PostLogin binds the local host or a server-generated guest ID to the controller; world and party admission, roster, requests and commands use the GameMode's private FSCCoopService. Authority assigns one unit per member and advances the current actor after an accepted nonduplicate command. Clients receive owner RPC snapshots and submit intents, never a caller ID. Without the smoke flag the console intents are `CoopRequest`, `CoopConfirm`, and `CoopControl <unit>`. The original standalone Adventure mode and default map are unchanged. Network mode does not run the persistence coordinator or title UI.

## Evidence

Isolated source/config/content copy: `Z:/SCNetwork-gEmG7A` (shared project has no Git metadata). Did not copy shared Saved, build the shared project, or launch or stop the user's editor. UE 5.9 Win64 Development editor build: `build.log` (64 actions); corrected incremental build: `final-build.log`, Result: Succeeded. First smoke showed stale request snapshots arriving after confirmation. Remote controller snapshots now queue before synchronous host callbacks. An intermediate rebuild failed while isolated processes still held the binary; only the final rebuilt run is acceptance evidence.

Two separate UnrealEditor-Cmd processes against the isolated uproject, both `-game -NullRHI -Unattended -NoSound -NoLiveCoding -SCNetworkSmoke -MULTIHOME=127.0.0.1 -nomcp`. Host URL `/Engine/Maps/Entry?listen?game=/Script/UESpiritCodex.SCNetworkAdventure`, `-port=29785`; guest URL `127.0.0.1:29785`. Final logs in that copy:

- `host4.log`: host then two-member roster; request `coop.request.adventure.1`, confirmed encounter `coop.encounter.adventure.1`; host.unit accepted sequence 1. Guest `A47909234BBE6A6BDEB6A4B4E49A6657` targeting host.unit rejected (error 26, sequence 0); its own unit accepted sequence 2.
- `client4.log`: matching two-member roster, pending request, confirmed host turn, guest turn, then host turn again. Scripted controller intents; not human input. Smoke processes stopped after observation, not a graceful disconnect test.
- `final-tests.log`: `Automation RunTests SC.Integration.Coop+SpiritCodex.Adventure.PersistenceJourney`, six `Result={Success}` (five service regressions plus one isolated file-backed standalone persistence journey).

## Limits

Two processes only. Four-player and over-capacity network admission, disconnect/rejoin, network loss, touch, rendered UI, packaging and device runs unverified. The service-only four-member test is not four-player network evidence. No account authentication, lobby discovery, combat effects, network battle settlement or host-save publication demonstrated. This is a fixed lookout and server-assigned turn/ownership adapter, not a replicated playthrough of the standalone route.
