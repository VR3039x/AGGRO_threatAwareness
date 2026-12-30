# Your Time to Tank — Threat Awareness

**AGGRO · 0.2.4 · Skyrim Special Edition**

See which enemies are targeting you and who just switched away. The plugin reads Skyrim's current target. It does not control AI, predict attacks or calculate a threat score.

![Circular, Diamond, Watchmark and Dragon Claw through the same target changes](docs/HUD.svg)

**Silver:** targeting someone else. **Red:** targeting you now. **Amber:** switched away from you within the last four seconds. Dragon Claw uses one, three and two cuts respectively. These are states, not threat levels.

## Install

1. Install matching SKSE and Address Library, plus **SKSE Menu Framework** with HUD callbacks or **FLICK API 11**. A provider is required even with SWF. SE 1.5.97 with SMF is the gameplay-tested setup. AE gameplay and FLICK are unverified; VR is unsupported.
2. Install `Your.Time.to.Tank.zip` from the [0.2.4 release](https://github.com/VR3039x/AGGRO_threatAwareness/releases/tag/v0.2.4) as a mod. Keep one winning `A99RO.dll`. Disable test builds and preserve your existing INI when upgrading.
3. Diamond is the default. For **Watchmark** or **Dragon Claw**, install just one optional skin after the main mod so its `Interface/A99RO/A99RO.swf` wins. Restart Skyrim after swapping skins. For circles, select **Appearance → Native**. For skins, select **SWF**.
4. Open **Your Time to Tank → General**. Memory is on by default. Enable **Pulse on target change** for the double beat on a confirmed return and brief expansion on loss. Choose **Save settings**. Timing and evidence logging default to off.

First acquisition is steady red. Small, distant or overlapping marks and fast switches can suppress animation. Up to 12 marks can be drawn. If the movie fails to load, the HUD can fall back to Native.

## Compatibility

| Mod or setup | What to expect |
|---|---|
| TrueHUD v3 | Floating marks require player line of sight and, when following TrueHUD, a registered floating bar. Fixed boss rows use internal widgets and do not require line of sight. |
| Precision | Optional post-hit evidence for diagnostics only. |
| SmartTargetingNPC | DLL detection only. No score access, settings changes or AI override. |
| Provenance | Optional crest spacing with TrueHUD; clearance not verified. |
| QuickLoot IE + Skyrim Souls RE | In RC10-test, inventory closed during combat and the overlay resumed. Chest transfers still need confirmation. |
| True Directional Movement, Status Indicator Framework | Loaded alongside AGGRO. Check HUD spacing; player lock-on is independent. |
| Combat Pathing Revolution, SCAR 2, ADXP-MCO | Loaded together on SE. A committed attack may outlast a target switch. SCAR 1 and BFCO untested. |
| Valhalla Combat, Elden Rim, Dodge Framework, OAR, Behavior Data Injector, Stances | Present in development setups, not required or individually certified. |

No combat overhaul is required. [Validation and feedback](docs/VALIDATION.md) · [Changes](CHANGELOG.md) · [Skin kit](skin/README.md)

## Menu languages

English, French, German, Italian, Spanish, Russian, Polish, Portuguese, Japanese, Korean, Simplified Chinese, Traditional Chinese and Arabic. **Community review welcome:** catalogs passed automated checks, not native-speaker or in-game layout review.

SMF and FLICK read UTF-8 files in `SKSE/Plugins/A99RO/Languages` at startup. Skyrim's language is used by default. To override, add `sLanguage=French` (or another file stem) under `[Interface]` in `SKSE/Plugins/A99RO.ini`, then restart. Use `Auto` to reset. Copy English.ini to a new name and translate only values under `[Strings]`. Leave the original English file intact. Use short single lines without % or #, and unique page titles without slashes. Missing keys fall back to English. No compilation needed.

Choose a menu font that supports your language. Arabic uses system ICU for shaping and visual ordering if available; otherwise RTL strings fall back to English. SMF checks glyphs for panel text when supported; navigation and FLICK depend on provider fonts.

## Source and building

[0.2.4 source](https://github.com/VR3039x/AGGRO_threatAwareness/tree/v0.2.4) · [Dependency revisions and licenses](THIRD-PARTY-NOTICES.md)

Use VS 2022 x64 Release, C++23, /MD, Python 3.9+ and a Windows SDK with ICU headers. Configure CMake 3.21+ with the vcpkg toolchain, `x64-windows-static-md`, the dependencies above and `CommonLibSSE_DIR` pointing to the installed SDK CMake package. Run from the project root after configuring `build`:

```text
python tests/languages.py
cmake --build build --config Release
cmake --install build --config Release --prefix dist
```

CMake generates Diamond and stages the runtime files. Include the license, exceptions, notices and matching source reference when packaging. Optional skins build separately.

## Credits

**VR3039x / VX09** — AGGRO's target tracking, indicator logic, settings, HUD artwork and skin generators.

### Design references

- **Akryllic — [Provenance](https://github.com/Akryllic/Provenance)** informed how we position a symbol beside an actor's health bar. When AGGRO detects Provenance, it can leave extra room for the crest.
- **JerryYOJ — [Status Indicator Framework](https://github.com/JerryYOJ/Status-Indicator-Framework-SKSE)** and its [configuration guide](https://github.com/JerryYOJ/Status-Indicator-Framework-SKSE/wiki) helped us decide when to fade distant marks, how many to show and which actors qualify.

Neither mod is required. Thanks to both authors for sharing their work.

### Interfaces and tools

- **SkyrimThiago / QTR-Modding — SKSE Menu Framework** provides the settings pages and HUD drawing callbacks. **Fuzzles (Fuzzlesz) — FLICK** provides an alternative menu and drawing interface.
- **Ersh / Ershin (ersh1) — TrueHUD and Precision.** TrueHUD provides bar checks; Precision supplies optional post-hit diagnostics. Neither decides which indicator appears.
- **The SKSE team, meh321 (Address Library), alandtse and the CommonLibSSE-NG contributors** provide the plugin runtime, address mapping and game interfaces. **Omar Cornut and Dear ImGui contributors** provide the UI primitives; **Brodie Thiesfield's SimpleIni** reads and writes settings.

The source package includes four API headers, not the other mods' DLLs or HUD artwork. See [third-party notices](THIRD-PARTY-NOTICES.md) for the exact upstream files and license terms.

## License

Copyright © 2026 VR3039x / VX09.

AGGRO's original code, skin generators and included HUD artwork are free software. You may redistribute and modify them under the [GNU General Public License](LICENSE), version 3 or any later version (GPL-3.0-or-later), without any warranty.

For AGGRO, the authors also grant the [Modding Exception and GPL-3.0 Linking Exception (with Corresponding Source)](licenses/CommonLibSSE-EXCEPTIONS.md) from alandtse's CommonLibSSE-NG. In those terms, “this Program” refers to AGGRO.

Third-party components retain their own terms. See [third-party notices and dependency sources](THIRD-PARTY-NOTICES.md).
