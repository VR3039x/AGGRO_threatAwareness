# AGGRO - Threat Awareness SKSE

**0.2.3 RC1 · VR3039x / VX09**

See which enemies are targeting you. A **filled center** means the enemy is targeting you; a **hollow center** means it is targeting another living actor. That actor might be a follower, a summon or another enemy.

| Current target | Native rings (default) | Included SWF skin |
| --- | --- | --- |
| You | Red ring with a center dot | Red diamond with a filled center |
| Someone else | Hollow silver ring | Open silver diamond |

AGGRO reads the current combat target. It does not predict the next hit, calculate an enemy's hate score or change targeting, detection, damage or saves. The amber **Elevated** example appears only in the Native preview.

[Changes](CHANGELOG.md) · [Skin authoring](skin/README.md) · [Validation](docs/VALIDATION.md) · [Roadmap](docs/ROADMAP.md)

## Install

The tested setup is **Skyrim SE 1.5.97, SKSE 2.0.20, SKSE Menu Framework and TrueHUD v3**. AE and FLICK are unverified. VR rendering is disabled.

1. Install SKSE and Address Library for your game runtime.
2. Install **SKSE Menu Framework (SMF) with HUD support**. FLICK API 11 is an alternative provider, not an additional requirement. Even the SWF renderer needs a provider.
3. For floating health bars and fixed boss rows, install **TrueHUD with API v3**. Without it, AGGRO uses head markers and line of sight. Precision is optional and only supplies extra hit data for diagnostics.
4. Install the compiled mod archive through your mod manager, not GitHub's Source code ZIP. At the mod root, look for `SKSE/Plugins/A99RO.dll`, `SKSE/Plugins/A99RO.ini` and `Interface/A99RO/A99RO.swf`. No ESP or Papyrus scripts are needed.
5. Launch through SKSE. Open **MCP > AGGRO**, adjust settings, choose **Save settings** and close MCP to see the marks in combat.

**Updating a test build?** Back up your active INI before replacing files. Old `Top` placements load as `Above`; unknown placements load as `Right`. INIs without appearance keys keep the older continuous rings and Classic cyan. A fresh install uses segmented Nordic rings, Native rendering, Right placement and diagnostics off.

## Settings

| Page | What to change |
| --- | --- |
| General | Enable indicators, show only enemies targeting you, confirm hostility or follow TrueHUD. Confirmation requires two hostile scans instead of one; neutral actors never qualify. |
| Appearance | Choose Native or SWF, size and opacity. Native offers continuous or segmented rings and Nordic, Classic cyan or Custom colors. **Copy to Custom** replaces your custom colors. |
| Floating bars | Adjust horizontal and vertical offsets independently of boss marks. **Center offsets** restores automatic placement. |
| Boss bars | Enable fixed indicators and choose Right, Left, Above, Bottom or Custom XY. Requires TrueHUD v3 and **Follow TrueHUD**. |
| Diagnostics | Collect timings or passive evidence. **Observe without drawing** hides marks for this session only. |

Edits apply immediately. The yellow warning tracks unsaved edits across pages. **Save settings** writes all persistent settings; **Revert** restores the last saved or startup values. **Reset HUD** previews defaults after confirmation, preserving diagnostics. Save separately to keep the reset.

**SWF** uses the skin's artwork instead of Native colors and preview. Close MCP to see the result. If the skin fails to load, AGGRO falls back to Native. [Make a replacement skin](skin/README.md) without rebuilding the DLL.

### Placement and limits

Up to 12 marks can appear. Matched boss rows take priority, then floating marks favor enemies targeting you and nearer enemies. A fixed boss mark can remain when you turn away.

Boss placement uses the same offsets for each row. At 1080p, Right starts 32 px beyond the estimated edge, Left 64 px beyond it, Above 60 px up and Bottom 36 px down. Custom XY starts at the row center. Positive X moves right and positive Y moves down. Restart after changing TrueHUD bar width.

**Experimental:** TrueHUD v3 does not expose boss row positions through its public API. AGGRO matches actor handles in the movie. A replacement HUD can break that mapping. Without the map, AGGRO estimates a position only for a single candidate, which may still be queued. Disable **Show boss indicator** if alignment is unreliable.

## Troubleshooting

- **No marks:** Close MCP, enter combat and check **Show indicators**, **Only enemies targeting me** and **Observe without drawing**. Look for the active provider in `A99RO.log` in the SKSE log folder. `None` means no HUD provider loaded.
- **Wrong provider:** In `SKSE/Plugins/A99RO.ini`, `[Interface] sUIProvider=Auto` or `SMF` tries SMF first. `FLICK` reverses the order. Only one runs. Restart after editing the INI.
- **Settings revert on launch:** Check that Save succeeded and that your mod manager loads the same writable INI. Check file conflicts and profile overrides before replacing it.
- **Reporting a problem:** Include the runtime, SKSE and provider versions, renderer, TrueHUD layout, steps to reproduce and relevant log lines. A screenshot helps with placement. For diagnostic captures, leave the encounter running for another 15 seconds before quitting. Keep logging off for normal play.

## Build from source

Use Visual Studio 2022 x64, CMake 3.21+, C++23, `/MD` and CommonLibSSE-NG 22.1.0. Set `CLIB_SDK` to the installed SDK prefix, `VCPKG_ROOT` to vcpkg and `VCPKG_INSTALLED_DIR` to the SDK dependency tree containing `x64-windows-static-md` (including SimpleIni and ImGui). Install Python 3.9+ so CMake can generate the SWF during the build. From the repository root in PowerShell:

```powershell
cmake -S . -B build -G 'Visual Studio 17 2022' -A x64 `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  "-DVCPKG_INSTALLED_DIR=$env:VCPKG_INSTALLED_DIR" "-DCommonLibSSE_DIR=$env:CLIB_SDK/lib/cmake/CommonLibSSE" `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static-md -DVCPKG_HOST_TRIPLET=x64-windows-static-md `
  -DVCPKG_MANIFEST_INSTALL=OFF -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL -DCMAKE_CXX_EXTENSIONS=OFF
cmake --build build --config Release
cmake --install build --config Release --prefix dist
```

`dist` is the mod root. The runtime archive includes the generated SWF; the source archive includes its generator instead.

## License

Copyright © 2026 VR3039x / VX09.

AGGRO's original code, skin generator and included diamond artwork are free software. You may redistribute and modify them under the [GNU General Public License](LICENSE), version 3 or any later version (GPL-3.0-or-later), without any warranty.

For AGGRO, the authors also grant the [Modding Exception and GPL-3.0 Linking Exception (with Corresponding Source)](licenses/CommonLibSSE-EXCEPTIONS.md) from alandtse's CommonLibSSE-NG. In those terms, “this Program” refers to AGGRO.

Third-party components retain their own terms. See [third-party notices and dependency sources](THIRD-PARTY-NOTICES.md).
