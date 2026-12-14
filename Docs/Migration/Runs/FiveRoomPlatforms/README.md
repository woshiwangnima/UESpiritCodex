# Five-room platform migration

The five `Content/SpiritCodex/World/Maps/Rooms/L_<room>.umap` packages now contain these editable native actors (host unchanged):

| Room | Solid | One-way | Modifiers |
|---|---:|---:|---|
| prologue_walk | 2 | 0 | none |
| quiet_lane | 5 | 0 | none |
| run_lane | 5 | 6 | all six collapse after 0.8 s |
| crouch_lane | 6 | 4 | three collapse after 0.35 s; one belt at -100 |
| start_room | 6 | 5 | none |

## Source and ownership

Godot `data/data_assets/exploration/rooms/{index,<room>}.json` supplies origins, rectangles, kind and modifiers. `Tools/Migration/Rooms/translate.mjs` verified 5 rooms and 102 catalog entries against `SCRoomTable.inl`, including rectangular polygon validation. `author_platforms.py` consumes the same inputs, IDs and grid transform and pairs the existing `platforms_N` and `platforms_N_Rim` actors. It is a one-time converter of the old packages, not a reimporter of artist edits. `SC_GODOT_ROOT` points at `Z:/WSW/spirit-codex`.

`Private/World/Platforms/SCPlatform.{h,cpp}` owns a query-only root box, two noncolliding mesh children and a behavior component. Translate or scale the **actor** to edit visual and collision together. The children retain the original mesh assets, world transforms and material slots. The route binds by `(RoomId, PlatformId)` in BeginPlay and calls `ISCPlatformSurface::GetSurfaceBox`; only matched terrain rows skip generated boxes. Unmatched rows and unrelated checkpoints/pickups retain their existing path. IDs are serialized, not derived from editor labels at runtime.

Godot `platform_collision.gd` / `terrain_body.gd` distinguish solid and one-way collision; touching a collapsing platform starts its clock. It disappears after the delay, then can return two seconds later when the player is outside its bounds grown by 32. The UE behavior uses those timers, hides both meshes, and uses player feet, vertical velocity and the two-unit margin to select pawn response. Belt speed feeds the existing movement path. This is a single-player approximation, not Godot's per-body solver. `one_way_platform_smoke.gd` also tests intentional crouch+jump drop-through and mask restoration; these are **not** ported. `moving_platform.gd`, `platform_path.gd` and `moving_platform_smoke.gd` describe time-sampled paths and platform velocity. None of the 39 entries follows a path; no moving platform or passenger carry was added.

## Evidence

Isolated directory `Z:/SCPlatforms-nvFmRD`. UE 5.9 UBT `UESpiritCodexEditor Win64 Development -NoHotReloadFromIDE` succeeded (`build.log`, final focused test build `testbuild2.log`). PythonScriptPlugin commandlet `-run=pythonscript -script=<clone>/author_platforms.py` saved all five packages, zero reported errors/warnings (`author.log`). No shared editor operation, DLL copy or hot reload. The five main package SHA-256 values matched the pre-authoring baseline immediately before copying the checked packages; no host/map material copy.

`Private/Tests/Platforms/SCPlatformRoomTest.cpp`: launched the isolated editor executable with the clone project, `/Game/SpiritCodex/World/Maps/L_Prologue -game -nullrhi -nosound -unattended -ExecCmds="Automation RunTests SC.Platforms.RealRooms" -TestExit="Automation Test Queue Empty"`. `game.log`: **Success**. The route had authored box owners for every platform row. For `start_room/platforms_1`, applied rising response and swept a pawn capsule from below to above without a blocking hit. Applied falling response, advanced an unpossessed ACharacter's actual movement component and checked walking state and the exact room box in CurrentFloor. This tests collision/landing, not controller input or a recorded player jump.

Main project: official UBT `-ProjectFiles -Project=<main>/UESpiritCodex.uproject -Game -Engine -2026`: exit 0. `py -3 Tools/Engineering/check_projects.py`: exit 0 (60 main / 55 automation projects in both formats; 140 source items and both module roots).

## Standards and acceptance limits

Applicable standards: current `AGENTS.md`, Project-Standards and Delivery, `Standards/{Content-Layout,Asset-Naming,Source-Layout,Cpp-Style}.md` (Epic coding conventions, IWYU, UObject ownership via reflected `TObjectPtr`, SC naming, tabs, braced control flow). AGENTS logging requires centralized `LogSC...` categories from `Core/Logging/LogCategoryDefine.h`, `SC_LOG` time/function/line prefix, stable events/key=value, consequence-based severity and no per-frame routine logs. No new category or runtime logging was needed. No Slate/UI edits or general style sweep.

Not verified: individual solid landings, collapse/rearm or belt displacement in play, lateral entry, simultaneous pawns, network behavior, rotated one-way surfaces, visual inspection, cook, device builds, or the Godot smoke suite itself. One-way gating currently changes the box response for all pawns; do not treat the test as multiplayer acceptance. The route binds already-loaded sublevels at startup; dynamic unload/reload is not covered. No generalized polygon, slopes, reveal, ice, mud, collapse audio or animated warning art in this pass. The existing editor needs a normal rebuilt module on its next launch before opening the changed rooms.
