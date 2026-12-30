# Your Time to Tank - Threat Awareness

These are development milestones, not a list of published releases.

## 0.2.4 — 2026-12-30

- Floating indicators now check player line of sight even when TrueHUD still has a bar registered. This prevents marks from revealing enemies behind cover or on another floor. Fixed boss rows are unchanged.
- Includes the RC10 inventory input and SWF startup fixes. Existing Watchmark and Dragon Claw skins remain compatible.

## 0.2.4 RC10 — release candidate, 2026-12-29

- Put the combat skin below inventory and pass Scaleform and user events through even while hidden. Keep deferred removal while another menu owns the cursor.
- Check the first movie heartbeat early and allow up to 100 ms for initial SWF startup before drawing Native fallback. Known failures bypass the wait.

## 0.2.4 RC9 — release candidate, 2026-12-29

- Added four-second target memory and optional pulses on confirmed changes in both directions. Existing two-symbol skins remain supported.
- Added Watchmark and Dragon Claw, with dedicated memory and pulse shapes for Dragon Claw.
- Improved overlay release around cursor-owned menus and SWF startup. Added read-only compatibility status and optional diagnostics.
- Added 13 editable UTF-8 menu catalogs with English fallback. No combat mod or Precision dependency.

## 0.2.3 RC3 - shorter menu name

- Find **Your Time to Tank** in MCP and FLICK. The listing retains the subtitle **Threat Awareness**. General shows 0.2.3 RC3. Earlier favorites may need re-pinning.
- No changes to combat, rendering, settings keys or skin exports. The roadmap describes experiments, not beta features.

## 0.2.3 RC2 — public name

- RC2 used **Your Turn to Tank - Threat Awareness** in MCP and FLICK.
- AGGRO remains the project name. The A99RO plugin ID, INI keys, files, skin exports and targeting behavior are unchanged.

## 0.2.3 RC1 — release candidate

- Split settings into General, Appearance, Floating bars, Boss bars and Diagnostics. Save and Revert span every page. A yellow warning follows unsaved edits.
- Choose Native or SWF directly. A working SWF supplies its own shapes and colors, so Native preview and color controls stay hidden unless fallback is needed.
- Moved Left another 32 px outward at 1080p. Removed Top to avoid covering boss names. Old Top values load as Above. Right, Above, Bottom and Custom retain their positions.
- Removed the separate Provenance checkbox. Existing compatibility spacing and its INI setting remain.
- No change to combat behavior or skin exports. Native remains the default.

## 0.2.2

Added experimental TrueHUD boss row matching by actor handle, separate boss placement and an optional replaceable SWF skin. Stacked rows share placement, not a single target state.

## 0.2.0–0.2.1

Added appearance presets, custom colors and optional passive evidence. Fixed a health-sampling crash in 0.2.1 and added configurable two-scan hostility confirmation.

## 0.1.x

Introduced read-only target observation, native marks, a 12-mark display limit, adaptive polling, timing summaries and settings persistence. Added MCP suppression and guards against stale observations.
