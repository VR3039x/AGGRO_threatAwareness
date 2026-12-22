# AGGRO - Threat Awareness SKSE

**0.1.4 test build by VR3039x / VX09.** A native combat observer for flat-screen Skyrim SE/AE. [Roadmap and compatibility policy](docs/ROADMAP.md) · [Build history and validation](docs/VALIDATION.md)

Version 0.1.3 loaded on SE 1.5.97 with SKSE 2.0.20, SMF and TrueHUD. Version 0.1.4 awaits gameplay validation. FLICK and AE remain unverified. VR rendering is disabled.

**Who is targeting me?** Enemy-attached marks show the current combat target, not damage totals, predicted attacks or an AI hate score.

| Mark | Observed target |
| --- | --- |
| Red ring with center dot | You |
| Hollow cyan ring | Another living actor, not necessarily an ally |

AGGRO does not change AI, detection, hit registration, pathing or save data. It never requests TrueHUD special bar control. Party classification and lock-on coordination are plans, not features in this build.

## Install

Install a compiled package through MO2, not GitHub's source ZIP. The mod root should contain `SKSE/Plugins/A99RO.dll` and `SKSE/Plugins/A99RO.ini`. Enable the mod and launch through SKSE. Use matching SKSE and Address Library versions plus at least one HUD provider below. No ESP, SWF or scripts are needed.

`Data/SKSE/Plugins/A99RO.ini` selects one provider at startup. `sUIProvider=Auto` or `SMF` tries SKSE Menu Framework with HUD support first; `FLICK` tries FLICK API 11 first. A missing provider falls back to the other. If neither is available, there is no HUD. Look for the active provider in the SKSE log directory's `A99RO.log`. Adjust AGGRO settings in MCP or FLICK, then Save to persist. Restart for INI edits.

During player combat, the 12 visible slots favor enemies targeting you, then nearer enemies. TrueHUD V3 filters to floating bars only, not fixed boss bars. Position is an estimate, not a live attachment. Adjust offsets for custom presets. With TrueHUD following off or unavailable, marks use a head anchor and player line of sight. Provenance detection reserves extra space beside bars, regardless of whether a crest is visible.

## Settings and diagnostics

Open **MCP > AGGRO > Threat Awareness** or **FLICK > AGGRO**. Start with Auto. If the marks overlap your HUD, adjust Horizontal and Vertical, then Save settings. Offsets scale with screen height and distance. Center offsets restores automatic placement.

Hostile discovery runs at most once per 50 ms. Active marks reproject between scans. Empty combat observations wait 50 ms, outside combat 100 ms, and paused or hidden HUD states 200 ms. Offscreen centers after offsets do not take a slot. Candidates that cannot beat the 12 accepted marks skip visibility queries. Disabling, loading a save or starting a game invalidates old queued results.

Settings preview live. Hover for help. Save settings persists the preview; Revert restores the last successful save or startup values. Reset HUD requires confirmation and does not change diagnostics.

Set `bCollectTimings=true` under `[Diagnostics]` before launch, or check Collect timings and save. Default off. While observing, summaries go to `A99RO.log` every 15 seconds. Unchecking finishes the current sample early. Observe without drawing is session-only. Compare the same encounter with and without drawing. CPU mean/peak microseconds per observation and shared render call exclude GPU time and provider setup; they are not FPS. For external frame-time baselines disable diagnostics.

TDM owns player lock. VSDT remains responsible for Doppelganger focus. Defer any AGGRO handoff until matched target switches, unlocks and fallback behavior meet or exceed VSDT in comparable encounters; never run competing controllers.

SmartTargetingNPC (STNPC) detection is informational. A loaded DLL does not prove which rules are active. AGGRO leaves targeting external and keeps observing. CPR, Blade and Blunt, Valhalla, poise and follower mods are compatibility test targets, not dedicated integrations.

Design references, not dependencies: [Status Indicator Framework](https://github.com/JerryYOJ/Status-Indicator-Framework-SKSE) and its [configuration wiki](https://github.com/JerryYOJ/Status-Indicator-Framework-SKSE/wiki) for distance fading, icon limits and actor conditions.

## Smoke test (requires Skyrim)

1. Check startup log and settings page with Auto and both frameworks, then restart with FLICK. Expect one ring per qualifying hostile, not duplicate overlays.
2. Fight alongside a follower. Check the center dot against actual target switches. Toggle player-only and check hollow marks disappear. Save, restart and verify settings.
3. Test floating TrueHUD bars, then standalone placement. Verify offset and scale at near and far distances, and that existing stagger/poise bars are unchanged.
4. Pause, load another save, disengage, and return to the main menu. Check that stale indicators do not persist. Repeat with SmartTargetingNPC enabled.

## Build

Use Visual Studio 2022 x64, CMake 3.21+, C++23 and an installed CommonLibSSE-NG v22.1.0 SDK. Set `CLIB_SDK` to the installation prefix and `VCPKG_INSTALLED_DIR` to the installed dependency tree containing `x64-windows-static-md` (including SimpleIni and ImGui). Use the same vcpkg toolchain and `/MD` runtime as the SDK. From the checkout root in PowerShell:

```powershell
cmake -S . -B build -G 'Visual Studio 17 2022' -A x64 `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  "-DVCPKG_INSTALLED_DIR=$env:VCPKG_INSTALLED_DIR" "-DCMAKE_PREFIX_PATH=$env:CLIB_SDK" `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static-md -DVCPKG_HOST_TRIPLET=x64-windows-static-md
cmake --build build --config Release
cmake --install build --config Release --prefix dist
```

Use `dist` as the mod root. The source repository does not include built DLLs or a release archive. No project-wide license has been selected. See [third-party notices](THIRD-PARTY-NOTICES.md) for the included headers and SDK references.