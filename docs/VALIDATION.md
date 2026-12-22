# Build history and validation

[Installation](../README.md) · [Roadmap](ROADMAP.md)

## Engineering milestones

These are development builds, not separate Git tags or claims of runtime validation.

| Version | Change |
| --- | --- |
| 0.1.0 | Read-only combat target observation and native HUD providers. |
| 0.1.1 | Native circles, cached candidate discovery and observation without drawing. Twelve red marks went from 636 to 36 submissions; this is not an FPS measurement. |
| 0.1.2 | Disabled-state early exit, generation checks for queued work and aggregate CPU diagnostics. |
| 0.1.3 | Final-position culling before slot selection, early priority rejection, adaptive polling, consolidated snapshot read and squared-distance filtering. |
| 0.1.4 | Grouped settings, hover help, live preview, save/revert, reset confirmation and INI-controlled automatic timing summaries. |

## Evidence at the initial source push

- 0.1.4 x64 Release compiled with CommonLibSSE-NG 22.1.0. The test archive contains only the DLL and default INI. The three SKSE plugin exports were verified. The original clean DLL SHA-256 is `7CB51AB2A585E0B064137EA64914562548587897614C794B5ABF9126CB3C6F6D`; independent rebuilds may differ.
- A separate local simulation passed automatic reporting, settings persistence, lifecycle, polling delays, edge replacement, drawing and 1,000 randomized ranking comparisons. Best-case ordered input needed 12 visibility queries for 40 candidates. The harness is not included and does not exercise Skyrim or real provider callbacks.
- Latest runtime evidence: 0.1.3 on SE 1.5.97, SKSE 2.0.20, SMF and TrueHUD V3. SIF, Precision, TDM and VSDT co-loaded. STNPC was absent in that session, detected in an earlier 0.1.0 session. Co-loading is not gameplay certification. No 0.1.4 runtime timing data yet.

## Observer contract

During player combat, scan high-process hostile actors at most every 50 ms in steady state. Resolve handles on the game thread. Reject invalid, dead, unloaded, inactive, offscreen and distant observers (camera distance must be below 3000 units). Require a living current target. Filter by floating TrueHUD bar or standalone line of sight. Prioritize player attackers, then camera distance. Twelve slots bound display, not total candidate processing.

Active projection is render-driven. Empty combat, idle and paused/hidden HUD observations back off 50, 100 and 200 ms respectively. Published marks expire after 150 ms. Disable, load and new game invalidate pending results. Do not cache raw actors or scene nodes between observations.

## Test matrix

1. Confirm version, single active provider and optional integrations in `A99RO.log`. Try SMF and FLICK separately, missing-provider fallback and neither installed. Verify menu help, position, revert, reset, persistence and old INIs without `[Diagnostics]`.
2. Repeat the same encounter and camera path facing combat and looking away. Compare disabled, observe-only and normal drawing. Include exploration, a small fight, crowds and more than 12 visible hostiles. Compare TrueHUD floating bars with standalone LOS. Check fast camera turns, custom offsets and ultrawide edges.
3. Test death, unloading, repeated saves/loads, new game, pause and rapid toggles. Old tasks must not publish stale marks or release a newer pending slot. Reject invisible candidates without displacing eligible ones.
4. Repeat with STNPC on/off, summons, followers, TDM switches, VSDT, group combat, stealth, unreachable targets and scripted bosses. Target, facing, requested focus and actual hit recipient can differ. Verify no AI, damage, detection or special-bar changes. Include SIF, Provenance, camera and combat overhauls as coexistence tests, not requirements.
5. Prioritize SE 1.5.97 and AE 1.6.1170, then AE 1.6.640. Investigate newer runtimes separately; do not infer support from a build. VR rendering is disabled.

## Interpreting measurements

For timing runs set `[Diagnostics] bCollectTimings=true` before launch. Close the menu and allow several 15-second intervals per condition. The shipping default is off. Compare external frame times separately with diagnostics off. Record hardware, runtime, provider, scene and repeats.

Current means and peaks are CPU microseconds per completed observation or shared render call, not FPS, GPU time or complete callback cost. Counts differ during backoff. Weight by counts over the same interval; do not simply add the means. Candidate visits count handles examined, not unique actors. Future measurements should separate queue delay, provider setup, allocations and tail latency from execution cost.

Initial investigation thresholds for attributable CPU time per displayed frame: 0.02 ms outside combat, 0.10 ms typical and 0.25 ms heavy. These are targets, not measured results. Check the SDK's allocating task overload and repeated SMF export lookups before considering invasive changes. No custom trampolines are required by the current observer.