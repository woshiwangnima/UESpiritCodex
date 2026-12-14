# UE 5.9 editor MCP investigation

**Result:** Installed tooling identified; no live target editor identified. The workspace project is `Z:/Unreal Projects/UESpiritCodex/UESpiritCodex.uproject` (`EngineAssociation`: `5.9`). PowerShell `@(Get-Process UnrealEditor* -ErrorAction SilentlyContinue).Count` returned `0`. No HTTP request or MCP tool call was made. The active map is unknown; a startup map would not establish live editor state.

## Installed evidence

Paths below are relative to `Z:/Epic Games/UE_5.9/Engine/`.

- `Plugins/Experimental/ModelContextProtocol/ModelContextProtocol.uplugin` sets `EnabledByDefault` to `true`. Plugin availability does not mean a server is listening.
- Under that plugin, `Source/ModelContextProtocol/Public/ModelContextProtocol.h` defines port `8000` and route `/mcp`. `ModelContextProtocolSettings.h` exposes `ServerPortNumber` and `ServerUrlPath` and defaults `bAutoStartServer` to `false`. The plugin ships `Config/DefaultModelContextProtocol.ini`. The default local client URL is `http://127.0.0.1:8000/mcp`, not a verified endpoint for this project.
- `Extras/AgentTools/mcp/README.md` documents the bundled `mcp_smoke.py` Streamable HTTP client (`selftest`, `wait`, `live`) and the editor override `-ModelContextProtocolPort=<port>`. Its `8111` is an example port. The live smoke workflow lists tools and calls a tool; it was not run.

## Changes

Created only `Docs/Migration/Runs/20261214-042848-resume/editor2.md`. No editor launch, asset or configuration edits, builds, or recursive agents. No credentials requested or recorded.
