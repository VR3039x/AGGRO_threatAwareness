# Your Time to Tank | Validation

## 0.2.4 — floating indicators, 2026-12-30

The tester reported correct visibility and no noticeable frame loss on RC11-test with SE 1.5.97, SMF, TrueHUD v3 and Dragon Claw. The release changes version labels, not gameplay code. The local regression test separates bar registration from line of sight, checks hiding and reappearance, and keeps fixed boss rows independent of line of sight.

The session logged 10,030 line-of-sight queries, 9,422 successful SWF clip shows and no recorded show, hide or heartbeat verification failures. Callback intervals are not GPU frame times. An earlier automatic stall report preceded the first recorded line-of-sight activity; the session resumed and the dump contained no AGGRO stack frame. Its cause is unresolved.

The author also reported that AGGRO worked in game on **1.6.1170** on a second PC. No log was supplied for that session. It does not establish the exact build, provider or individual HUD features tested. FLICK remains unverified.

All four FOMOD choices passed offline installation checks against the 0.2.4 files. Circular starts in Native mode and includes Diamond for switching to SWF. The installer UI was not tested in MO2 or Vortex.

## 0.2.4 RC10 — inventory regression check, 2026-12-29

RC10 uses the same plugin logic as RC10-test with updated version labels. The session below used RC10-test, not the packaged RC10 DLL.

On SE 1.5.97 with SMF, TrueHUD and Dragon Claw, all three inventory and nine container sessions closed. One inventory session occurred while the combat skin was on the menu stack. The skin suspended, inventory and cursor closed, then the same overlay resumed 51 ms after cursor closure. All four overlay sessions closed. The logs cannot confirm specific item transfers or rule out an intermittent input issue.

105 local offline checks passed, including input passthrough, cursor-owner suspension, startup and Native fallback. The local simulation harness is not bundled.

RC9: two earlier inventory cycles closed with the skin absent. During combat, inventory opened with the Dragon Claw overlay present and input stuck **before** the console opened. The cursor close after console use is not evidence of the original trigger. No input recipient was logged.

On a disposable save, first open personal inventory during a normal fight while Dragon Claw is showing. Check mouse, keys, equip, exit, movement, HUD recovery and layering against TrueHUD. Repeat after corpse loot and equipment changes; isolate the recycled-actor scenario in a separate run. Check chest transfers and QuickLoot return. Check initial SWF appearance and fallback. Wait 15 seconds after combat for diagnostics. Stop on stuck input and note the action/time. Compare Native on the same save if it recurs.

## 0.2.4 RC9

RC9 passed 102 local offline checks, including 13 catalogs × 136 menu keys, language overrides, fallback, widget IDs, glyph rejection and a Windows ICU Arabic shaping and ordering sample. The x64 Release DLL exports Load, Query and Version. Run `python tests/languages.py` for the portable catalog checks; the local simulation harness is not bundled.

The preceding gameplay build used the same plugin logic with different version labels. SE 1.5.97, SMF, TrueHUD and Dragon Claw: all nine independently sampled returns and losses tracked. Two additional brief switches were seen only by the tracker. Eleven pulses reached both scale probes and reset. No show/hide failures. This is not a test of the final ZIP or proof of visible animation on every setup.

**Feedback:** Include game version, provider, language, font, UI scale and a screenshot or exact label. Check navigation, long tooltips, save/reopen and missing glyphs. Arabic uses whole-label ordering; wrapped lines need review. For input issues report the menu and last action. Stop if input sticks. AE gameplay, FLICK, personal inventory and chest transfers still need confirmation.

## Historical notes — 0.2.3

[Player guide](../README.md) · [Changes](../CHANGELOG.md) · [Roadmap](ROADMAP.md)

## RC1 evidence (menu name: AGGRO)

- **Package:** x64 Release, default INI, optional diamond SWF. The packaged DLL and movie match the installed test files. The test profile used Left, Classic and diagnostics on, not the shipping defaults.
- **Offline simulation:** The local harness passed all seven groups, including page changes, warnings, save/revert/reset, old INI migration, five placements, reversed and queued rows, ambiguous fallback, SWF selection and fallback, stale frames, hostility confirmation, lifecycle and 1,000 randomized ranking comparisons. The harness is not shipped and does not run Skyrim, Scaleform or the provider UI.
- **In game, December 24, 2026:** SE 1.5.97, SKSE 2.0.20, SMF, TrueHUD v3, two-scan hostility confirmation. The boss map reported 0 → 1 → 2 → 1 matched rows. One actor switched away from the player and back while another continued targeting the player. Eight batches recorded four Precision hits and 74 observations, with no reported drops. A contact is not proof of final HP loss. The log does not show which mark appeared on which row.
- **Second SE session, December 24:** 25 batches recorded 25 Precision contacts and 273 observations with no reported drops. The tester confirmed Left clearance, readable yellow warning text and independent marks for stacked bosses. The log recorded 17 target switches, eight toward the player. Only two contacts were player hits against an enemy last seen targeting someone else, both against the same actor. This is insufficient to calibrate early warnings.
- **Reported 1.6.1170 session:** The supplied excerpt shows SMF active, TrueHUD v3 detected and SWF initialization complete. The runtime version was supplied by the tester. No combat rendering or boss matching was established by that excerpt.

## Candidate status

RC2 used the longer menu label and passed offline checks only. RC3 shortens both menu entries; RC1 gameplay evidence does not validate the new build. Record the exact DLL hash, runtime, provider and renderer for each session.

## RC3 in-game checks (not covered by RC1)

1. Find **Your Time to Tank** under Y in an alphabetically sorted MCP. Check clipping at the usual UI scale, pinning, all five pages and the RC3 label in General. Repeat separately with FLICK.
2. Change placement, switch pages and Revert. Then save a non-default placement, fully restart through the same profile and verify the value before editing. Confirm Reset HUD leaves diagnostics alone.
3. Compare Native and SWF against the same two targets. Check that the Native preview and colors disappear with a working skin. Open and close MCP; check for stale marks. Restart with a missing movie and check Native fallback.
4. Check Left against the level badge and Above against the name. With two visible bosses targeting different actors, follow a switch, turn away, then remove a row. Match each symbol to the correct boss, not just the row count.

## Compatibility and regression tests

- AE combat, FLICK and crowded encounters remain unverified. Test providers separately, then together in both preference orders. Expect one active provider or no overlay if neither loads. VR rendering is disabled.
- Compare TrueHUD floating bars with standalone line of sight. Try near and distant actors, ultrawide edges, rapid camera turns, followers, summons, scripted bosses and more than 12 visible hostiles. Check that a fixed boss mark is not lost just because the actor is off camera.
- Repeat pause, disable, death, unloading, load and new game. Old observations must not reappear. Check equivalent encounters with and without targeting or combat overhauls. Co-loading does not prove compatibility.

## Measuring cost

In the RC1 session, eight intervals with candidates had observer means of 14.77–19.36 microseconds, with at most two candidates. This is a small encounter with evidence logging on, not a crowd benchmark or an FPS estimate.

The second SE session had 26 intervals with candidates (peak three). Interval means ranged from 7.03 to 19.37 microseconds for observation and 0.58 to 7.03 for rendering. These ranges are not per-frame peaks.

For comparisons, disable evidence, enable **Collect timings** and repeat the same scene and camera path with drawing on and off. Allow several 15-second intervals. Weight means by their own call counts. Observer and shared render timers exclude work such as provider setup, separate Scaleform UI work and GPU execution. Measure frame times separately with diagnostics off.
