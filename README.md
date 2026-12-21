# AGGRO - Threat Awareness SKSE

**0.1.0 test build by VR3039x / VX09.** For flat-screen Skyrim SE/AE. Compiled, not yet tested in game. VR rendering is disabled.

A red ring with a dot means an enemy is targeting you. A hollow cyan ring means it is targeting another living actor. AGGRO reads current targets, not damage totals or predicted attacks. It does not change AI or request TrueHUD's special bar.

## Install

Install a compiled package through MO2, not GitHub's source ZIP. The mod root should contain `SKSE/Plugins/A99RO.dll` and `SKSE/Plugins/A99RO.ini`. Enable the mod and launch through SKSE. Use matching SKSE and Address Library versions plus at least one HUD provider below. No ESP, SWF or scripts are needed.

`Data/SKSE/Plugins/A99RO.ini` selects one provider at startup. `sUIProvider=Auto` or `SMF` tries SKSE Menu Framework with HUD support first; `FLICK` tries FLICK API 11 first. A missing provider falls back to the other. If neither is available, there is no HUD. Look for the active provider in the SKSE log directory's `A99RO.log`. Adjust AGGRO settings in MCP or FLICK, then Save to persist. Restart for INI edits.

During player combat, the 12 visible slots favor enemies targeting you, then nearer enemies. TrueHUD V3 filters to floating bars only, not fixed boss bars. Position is an estimate, not a live attachment. Adjust offsets for custom presets. With TrueHUD following off or unavailable, marks use a head anchor and player line of sight. Provenance detection reserves extra space beside bars, regardless of whether a crest is visible.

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

Use `dist` as the mod root. See [third-party notices](THIRD-PARTY-NOTICES.md) for header and SDK references.