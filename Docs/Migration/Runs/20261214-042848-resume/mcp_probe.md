# MCP probe: target editor crashed before handshake

**Live project identity: unverified. Active map: unknown.** No MCP session was established and neither read-only query ran.

## Preflight and launch

- Reviewed `editor2.md`. The installed `Engine/Extras/AgentTools/mcp/README.md` documents the bundled Streamable HTTP client and dedicated port; `ModelContextProtocolSettings.cpp` parses `-ModelContextProtocolStartServer` and `-ModelContextProtocolPort=N` separately. Setting the port alone does not request startup. `HttpServerConfig.h` defaults to localhost. Engine and project `UnrealEditor.modules` both reported build ID `61469031`.
- Immediately before launching, the PowerShell guard found no `UnrealEditor*` process and no TCP endpoint on port 38117. Started `Z:/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe` with `"Z:/Unreal Projects/UESpiritCodex/UESpiritCodex.uproject" -ModelContextProtocolStartServer -ModelContextProtocolPort=38117 -nullrhi -NoShaderCompile -NoCompile -NoLiveCoding -unattended -NoSplash -NoSound -NoSourceControl -NoIni -NoSaveConfig -NoAutoSave -NoMessaging`. Returned PID: `14812`.

## Evidence and cleanup

- `netstat -ano` showed PID 14812 listening on `127.0.0.1:38117`. At `2026-12-13 20:35:01.351` the project log (`Saved/Logs/UESpiritCodex.log`, engine timestamp) recorded that listener and MCP route `/mcp`.
- At `20:35:02.231` the same log reported `Fatal error: [File:D:\build\++UE5\Sync\Engine\Source\Runtime\Core\Private\Misc\NotNull.cpp] [Line: 13]` followed by `Null assigned to TNotNull`. The underlying cause was not established.
- Engine Python 3.13 loaded the bundled `mcp_smoke.Client` with bytecode writes disabled and proxies bypassed. `Client('http://127.0.0.1:38117/mcp', timeout=4).initialize()` failed with `urllib.error.URLError` caused by `ConnectionRefusedError: [WinError 10061]`. No server identity, tool list or query result was received. Neither port ownership nor the launch argument was substituted for a live answer.
- A follow-up process check found no PID 14812. The crash precluded clean shutdown; no process was killed or closed by the probe. No Save All, editor write command, build command, config edit, remote execution enablement, pi MCP configuration or other agent was used. Only this report was manually edited; editor startup produced runtime logging.

## Remaining test

Inspect the startup crash stack before retrying. On a stable launch with the same ownership, loopback and no-build constraints, initialize with the bundled client, discover read-only project-context and current-level tools, record their actual responses, delete the session and close only the owned editor without saving. Clean shutdown and both live queries remain untested.
