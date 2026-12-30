# Your Time to Tank - Threat Awareness (AGGRO)

**[Download 0.2.4](https://github.com/VR3039x/AGGRO_threatAwareness/releases/tag/v0.2.4)** | [Watch the gameplay showcase](https://youtu.be/Q-Vo1TB_5pY)

AGGRO is an SKSE plugin for Skyrim Special Edition. It shows which enemies are targeting you and which ones just switched away. Each enemy has its own indicator, so you can see when the giant turns back to you while your follower is still fighting it.

*Sometimes, it's someone else's turn to tank.*

![Circular, Diamond, Watchmark and Dragon Claw through the same target changes](docs/HUD.svg)

- **Silver (one cut in Dragon Claw):** The enemy is targeting someone else.
- **Amber (two cuts):** The enemy just switched away from you. Amber fades over four seconds.
- **Red (three cuts):** The enemy is targeting you now.

The cuts show who has the enemy's attention, not how much threat you've built up. AGGRO reads Skyrim's combat targets without changing enemy AI. A swing already in motion can still hit you after the mark turns amber.

## Install

1. Install SKSE and Address Library for your Skyrim version. Choose one HUD provider: **SKSE Menu Framework (SMF)** with HUD callbacks or **FLICK API 11**. You need a provider even with SWF skins. **TrueHUD v3** is optional. Without it, AGGRO uses head markers.
2. Back up `A99RO.ini` before upgrading. Disable test builds and old skin overrides. Install **one** of these packages:
   - **[Four-style FOMOD](https://github.com/VR3039x/AGGRO_threatAwareness/releases/download/v0.2.4/AGGRO-0.2.4-FOMOD.zip)** (recommended): choose Diamond (default), Circular, Watchmark or Dragon Claw. The full plugin is included. Circular starts in Native mode with Diamond available as the SWF.
   - **Manual:** install `Your.Time.to.Tank.zip` for Diamond. To replace it, install either Watchmark or Dragon Claw after the main file and let it overwrite `Interface/A99RO/A99RO.swf`.
3. Launch through SKSE. In SMF or FLICK, open **Your Time to Tank > Appearance > Renderer**. Choose **Native** for classic or segmented rings with custom colors, or **SWF** for the installed skin. Select **Save settings**.

Switch between Native and SWF in the menu. To change the SWF itself, close Skyrim, rerun the FOMOD or replace the manual skin, then restart. No ESP is required.

## Match the showcase

Install **Dragon Claw** and **TrueHUD v3**. With **SWF** selected, leave **Follow TrueHUD** and **Target memory** on. Keep **Only enemies targeting me** off so you can see all three states. Turn on **Pulse on target change** (off by default) and select **Save settings**.

The first red mark stays steady. Watch for a brief expansion when the enemy switches away and a double heartbeat when it targets you again. The pulse needs target memory. Small, distant or overlapping marks and rapid switches can suppress the animation.

AGGRO can show up to 12 marks. If the SWF fails to load, the HUD can fall back to Native. Timing and evidence logging are off by default.

## Compatibility

The author tested AGGRO on **Skyrim SE 1.5.97** and **AE 1.6.1170**. The SE combat test used SMF, TrueHUD v3 and Dragon Claw. FLICK remains unverified. AGGRO disables its indicators in Skyrim VR.

| Mod or setup | What to expect |
|---|---|
| TrueHUD v3 | Floating marks require player line of sight and, when following TrueHUD, a registered floating bar. Fixed boss rows use internal widgets and do not require line of sight. |
| Precision | Optional post-hit evidence for diagnostics only. |
| SmartTargetingNPC | DLL detection only. No score access, settings changes or AI override. |
| Provenance | When following TrueHUD, AGGRO reserves space for crests by default if it detects Provenance. Adjust **Reserve space for Provenance** under **Floating indicators**. Check spacing with your layout. |
| QuickLoot IE + Skyrim Souls RE | In RC10-test, inventory closed during combat and the overlay resumed. Chest transfers still need confirmation. |
| True Directional Movement, Status Indicator Framework | Loaded alongside AGGRO. Check HUD spacing; player lock-on is independent. |
| Combat Pathing Revolution, SCAR 2, ADXP-MCO | Loaded together on SE. A committed attack may outlast a target switch. SCAR 1 and BFCO untested. |
| Valhalla Combat, Elden Rim, Dodge Framework, OAR, Behavior Data Injector, Stances | Present in development setups, not required or individually certified. |

No combat overhaul is required. [Validation and feedback](docs/VALIDATION.md) | [Changes](CHANGELOG.md) | [Skin kit](skin/README.md)

## Menu languages

English, French, German, Italian, Spanish, Russian, Polish, Portuguese, Japanese, Korean, Simplified Chinese, Traditional Chinese and Arabic. **Community review welcome:** catalogs passed automated checks, not native-speaker or in-game layout review.

SMF and FLICK read UTF-8 files in `SKSE/Plugins/A99RO/Languages` at startup. Skyrim's language is used by default. To override, add `sLanguage=French` (or another file stem) under `[Interface]` in `SKSE/Plugins/A99RO.ini`, then restart. Use `Auto` to reset. Copy English.ini to a new name and translate only values under `[Strings]`. Leave the original English file intact. Use short single lines without % or #, and unique page titles without slashes. Missing keys fall back to English. No compilation needed.

Choose a menu font that supports your language. Arabic uses system ICU for shaping and visual ordering if available; otherwise RTL strings fall back to English. SMF checks glyphs for panel text when supported; navigation and FLICK depend on provider fonts.

## Source and building

[0.2.4 source](https://github.com/VR3039x/AGGRO_threatAwareness/tree/v0.2.4) | [Dependency revisions and licenses](THIRD-PARTY-NOTICES.md)

Use VS 2022 x64 Release, C++23, /MD, Python 3.9+ and a Windows SDK with ICU headers. Configure CMake 3.21+ with the vcpkg toolchain, `x64-windows-static-md`, the dependencies above and `CommonLibSSE_DIR` pointing to the installed SDK CMake package. Run from the project root after configuring `build`:

```text
python tests/languages.py
cmake --build build --config Release
cmake --install build --config Release --prefix dist
```

CMake generates Diamond and stages the runtime files. Include the license, exceptions, notices and matching source reference when packaging. Optional skins build separately.

## Credits

**VR3039x / VX09** created AGGRO's target tracking, indicator logic, settings, HUD artwork and skin generators.

### Design references

- **Akryllic's [Provenance](https://github.com/Akryllic/Provenance)** inspired the placement of marks beside enemy health bars. AGGRO can leave room for the crest when it detects Provenance.
- **JerryYOJ's [Status Indicator Framework](https://github.com/JerryYOJ/Status-Indicator-Framework-SKSE)** and its [configuration guide](https://github.com/JerryYOJ/Status-Indicator-Framework-SKSE/wiki) helped us decide when to fade distant marks, how many to show and which actors qualify.

Neither mod is required. Thanks to both authors for sharing their work.

### Interfaces and tools

- **SkyrimThiago / QTR-Modding** for SKSE Menu Framework's settings pages and HUD drawing callbacks.
- **Fuzzles (Fuzzlesz)** for FLICK's alternative menu and HUD interface.
- **Ersh / Ershin (ersh1)** for TrueHUD's health bar checks and Precision's optional post-hit diagnostics.
- **The SKSE team, meh321 (Address Library), alandtse and the CommonLibSSE-NG contributors** provide the plugin runtime, address mapping and game interfaces. **Omar Cornut and Dear ImGui contributors** provide the UI primitives; **Brodie Thiesfield's SimpleIni** reads and writes settings.

The source package includes four API headers, not the other mods' DLLs or HUD artwork. See [third-party notices](THIRD-PARTY-NOTICES.md) for the exact upstream files and license terms.

## License

Copyright (c) 2026 VR3039x / VX09.

AGGRO's original code, skin generators and included HUD artwork are free software. You may redistribute and modify them under the [GNU General Public License](LICENSE), version 3 or any later version (GPL-3.0-or-later), without any warranty.

For AGGRO, the authors also grant the [Modding Exception and GPL-3.0 Linking Exception (with Corresponding Source)](licenses/CommonLibSSE-EXCEPTIONS.md) from alandtse's CommonLibSSE-NG. In those terms, "this Program" refers to AGGRO.

Third-party components retain their own terms. See [third-party notices and dependency sources](THIRD-PARTY-NOTICES.md).
