# AGGRO roadmap

These are design targets, not shipped features. See the [current build](../README.md) and [validation notes](VALIDATION.md).

**Measure → Optimize → Harden → Customize → Classify → Coordinate → Introduce threat intelligence.** Minimize frame cost without sacrificing stability or target accuracy. Ship small, independently testable improvements within three milestones. New ideas can replace lower-priority work without adding a release number.

## 1. Next: 0.1.5 — Frame cost and stability

- Measure the complete provider callback, task execution, queue delay and allocations separately. Check crowded fights before limiting discovery. Keep diagnostics optional and bounded; no per-frame disk writes.
- Cache validated SMF function addresses, not per-frame ImGui objects. Guard IO and delay draw-list access until the first visible primitive. Preserve FLICK fallback and one active renderer.
- Profile the SDK task wrapper and discovery callback. Prefer fewer redundant submissions. Reuse delegates only if disposal, cancellation, load transitions and exhaustion are proven safe. Never retain actor or 3D pointers across updates.
- Keep game reads on the game thread. Reject obsolete observations and measurements across reset, disable and reload. Avoid new hooks, AI commands, SDK changes, SWF, serialization and hard candidate caps.

**Done when:** matched tests show lower cost in the targeted workload, no regression beyond run-to-run noise elsewhere, and no loss of target accuracy, responsiveness or lifecycle safety. Use the [test matrix](VALIDATION.md). Keep the supported task path if pooling is not justified.

## 2. Then: 0.2 — Customizable party awareness

- Keep Classic as the default. Add shape-first category styles, colors, spacing, category filters and reduced motion. Parse styles on configuration changes, not during drawing.
- Distinguish player, confirmed follower, player-owned summon, confirmed Doppelganger and other/unknown. Teammate status alone is not ownership. Never guess dynamic IDs. Preserve a neutral fallback.
- Show incoming aggro separately from outgoing party focus. For example, a red dot plus two small ticks means the enemy targets you while two allies target it. Aggregate allied targets once per update rather than rescanning the party for every enemy.
- Prioritize a read-only TDM focus comparison and per-feature compatibility status in MCP and FLICK. No new mandatory dependencies.

**Done when:** ambiguous actors remain unclassified, category changes follow live targets, Classic still works without optional mods, and the new information fits the existing frame budget.

## 3. Later: 0.3+ — Coordination and threat intelligence

First compare the player's TDM lock, each companion's observed target and any explicitly shared controller request. Measure switch latency, unlock, death, unreachable targets and fallback. An accepted request is not proof of a target switch. Keep VSDT in charge of Doppelganger preferences until a supported handoff exists and comparable tests meet or beat its behavior. Any assist is separate, opt-in, reversible and off by default.

Evaluate optional Precision evidence for recent hits; validate attribution and avoid double counting. No hit evidence means unknown, not a miss. Never intercept damage or require Precision for core marks. A later configurable **display priority** may combine observed category, player-relative proximity and decaying confirmed events. Use camera distance for appearance. Limit hysteresis to visual ordering, never the underlying target. Do not present an estimate as enemy hate or change detection, hostility or attack selection.

## Coexistence policy (planned)

Today AGGRO detects `SmartNPCTargetSelector.dll` or `SmartTargetingNPC.dll` at startup and reports presence only. There is no competing controller to disable in 0.1.4. Future decisions are per capability and affected actor, not a global switch.

| Evidence | Proposed MCP / FLICK status and behavior |
| --- | --- |
| STNPC not detected | Show normal observer features. Do not opt users into assistance. |
| Loaded, capabilities unknown | “STNPC detected; targeting rules unknown.” Keep observation active. Hold only potentially conflicting commands. |
| Overlap confirmed by a supported signal | “Managed by STNPC” beside the affected option. Explain why on hover. Retain the user's preference, but do not issue competing requests. |
| Confirmed inactive or unrelated capability | Keep independent features available subject to user consent and other controller ownership. |
| Signal disappears or becomes stale | Return affected controls to unknown, not automatic takeover. Recheck at a safe boundary. |

Do not infer live behavior from a DLL name, INI bonus, exclusion list or version string. Prefer a documented capability API or explicit cooperation. Label configuration hints separately. Never edit another mod's INI, inspect private memory or poll files per frame. Report requested versus effective state and a reason, without repeated popups.

Skyrim and external AI mods select actual NPC targets. TDM owns player lock. VSDT owns its companion preferences. Precision may supply evidence, not commands. TrueHUD owns its bars. AGGRO owns the explanation. Keep marks, filters, diagnostics, party focus and hit history independent of any deferred command.