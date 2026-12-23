# Validation: 0.2.3 RC1

[Player guide](../README.md) · [Changes](../CHANGELOG.md) · [Roadmap](ROADMAP.md)

## What the evidence shows

- **Package:** x64 Release, default INI, optional diamond SWF. The packaged DLL and movie match the installed test files. The test profile used Left, Classic and diagnostics on, not the shipping defaults.
- **Offline simulation:** The local harness passed all seven groups, including page changes, warnings, save/revert/reset, old INI migration, five placements, reversed and queued rows, ambiguous fallback, SWF selection and fallback, stale frames, hostility confirmation, lifecycle and 1,000 randomized ranking comparisons. The harness is not shipped and does not run Skyrim, Scaleform or the provider UI.
- **In game, December 24, 2026:** SE 1.5.97, SKSE 2.0.20, SMF, TrueHUD v3, two-scan hostility confirmation. The boss map reported 0 → 1 → 2 → 1 matched rows. One actor switched away from the player and back while another continued targeting the player. Eight batches recorded four Precision hits and 74 observations, with no reported drops. A contact is not proof of final HP loss. The log does not show which mark appeared on which row.
- **Earlier visual checks:** Both renderers were seen in gameplay on 0.2.2. MCP suppression was previously confirmed. Neither establishes the appearance of the revised RC1 pages or Left placement.

## Remaining visual checks

1. Change a setting and switch pages. Check the yellow warning for readability, then Revert. Change it again, Save, fully restart and confirm the saved value. Confirm Reset HUD leaves diagnostics alone.
2. Compare Native and SWF against the same two targets. Check that the Native preview and colors disappear with a working skin. Open and close MCP; check for stale marks. Restart with a missing movie and check Native fallback.
3. Check Left against the level badge and Above against the name. With two visible bosses targeting different actors, follow a switch, turn away, then remove a row. Match each symbol to the correct boss, not just the row count.

## Compatibility and regression tests

- AE, FLICK and crowded encounters remain unverified. Test providers separately, then together in both preference orders. Expect one active provider or no overlay if neither loads. VR rendering is disabled.
- Compare TrueHUD floating bars with standalone line of sight. Try near and distant actors, ultrawide edges, rapid camera turns, followers, summons, scripted bosses and more than 12 visible hostiles. Check that a fixed boss mark is not lost just because the actor is off camera.
- Repeat pause, disable, death, unloading, load and new game. Old observations must not reappear. Check equivalent encounters with and without targeting or combat overhauls. Co-loading does not prove compatibility.

## Measuring cost

In the RC1 session, eight intervals with candidates had observer means of 14.77–19.36 microseconds, with at most two candidates. This is a small encounter with evidence logging on, not a crowd benchmark or an FPS estimate.

For comparisons, disable evidence, enable **Collect timings** and repeat the same scene and camera path with drawing on and off. Allow several 15-second intervals. Weight means by their own call counts. Observer and shared render timers exclude work such as provider setup, separate Scaleform UI work and GPU execution. Measure frame times separately with diagnostics off.
