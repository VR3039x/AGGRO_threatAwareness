# Your Time to Tank | Roadmap

## 0.2.4

0.2.4 addresses floating indicators behind cover, in-combat inventory input and SWF startup. Repeated menu cycles, chest transfers, localization feedback and provider coverage remain priorities. AI control and numeric threat meters remain out of scope.

## Historical notes — 0.2.3

[Current features](../README.md) · [Validation](VALIDATION.md)

## 0.2.3 RC3 baseline: current targets only

**Your Time to Tank** is the MCP and FLICK label. The listing adds **Threat Awareness**. AGGRO stays read-only: the center shows whether an enemy currently targets the player. Native ring styles and the optional SWF diamonds show the same two states. Amber is preview-only. The 12-mark limit caps drawing, not the number of actors examined.

## 1. Validate the beta and measure crowded fights

- Verify the renamed menu, pinning, restart persistence and replacement TrueHUD layouts. Keep current-target tracking as the default.
- Test FLICK separately and capture a 1.6.1170 combat log to supplement the author's successful play test. Measure crowded fights, queue delay and UI work before changing discovery or task scheduling.
- Keep Native usable without a skin. Test community replacements against the [two-symbol contract](../skin/README.md).

Compare idle, 3, 6, 12, 24 and 40+ hostiles, stacked bosses and repeated spawn/death cycles. Repeat a matched camera path with the plugin disabled, observation only, Native and SWF. Record candidate visits, visibility queries, memory growth, frame-time percentiles (p95/p99) and spikes. Watch for flicker as actors compete for the last slot. Use the [timing procedure](VALIDATION.md#measuring-cost); the small RC1 samples are not a crowd benchmark.

## 2. Establish a reliable signal before building a meter

These are experiments, not promised releases. Compare native member and combat-state values during controlled player-only, follower-only and mixed attacks. Check whether a value belongs to one enemy and one opponent. A field name alone does not establish that relationship.

- **Attribution:** Replay single hits, legitimate simultaneous hits, duplicate notifications and missing HP samples. In the second SE session, counting one versus both identical contacts changes the apparent contribution from 9.71% to 19.42% of maximum HP. Neither interpretation is confirmed. Compare maximum-HP normalization with attacker share only where contributions are known.
- **Inspection:** Explore a read-only console snapshot for a selected actor, on demand. Separate observed target, evidence quality and estimates. Keep event history in optional logs, not on the HUD.

- **Pressure and momentum:** First replay time-ordered encounters offline. Compare a short window of player-attributed damage with a decaying score. A contact is not confirmed HP loss; missing events and ambiguous damage attribution are unknown. Do not treat combat-group `threatValue` as a per-enemy score against the player.
- **When would amber help?** Test against the target-only baseline on separate encounters. Count false alarms, missed switches and warning time before a switch to the player. Include fights where the enemy never switches. Keep observed player targets red, and fall back to target-only when evidence is missing. No taunts or AI changes are planned for this beta.
Keep competing formulas in offline tests, not the player menu. A pressure index measures contribution, not the probability of a switch. If the evidence does not support a useful estimate, keep target-only behavior.

## 3. Test one optional estimate at two levels of detail

- **Regular enemies:** Compare three segments with four clockwise quadrants at minimum and default sizes. Four is a ceiling, not a requirement. Test half-fill recognition, inactive outlines, color-independent readability and threshold flicker. Use separate entry and exit thresholds if needed.
- **Boss rows:** Test continuous radial fill per actor. Smooth only the outer arc. Never delay the confirmed center dot or transfer animation between actors when rows change.
- **Fallback:** Preserve target-only mode and existing SWF skins. Unknown is not zero. Avoid numeric HUD percentages. Repeat the crowd tests against the target-only build before adopting either design.

## Deferred until the baseline is stable

Focused-enemy meters, horizontal bars and a separate gameplay mod are outside this beta. No companion dependency or AI control is planned for AGGRO.

- **Party awareness:** Distinguish followers, summons and other actors only when ownership is established. Keep incoming threats separate from allied focus. Unknown actors must stay unclassified.
- **Additional skin states:** Consider distinct party, boss or elevated exports only after the underlying states are reliable. Preserve existing two-symbol skins.

## Compatibility boundaries

AGGRO observes; it does not issue targeting commands. Skyrim and AI mods choose targets. TrueHUD owns its bars. Detecting SmartTargetingNPC does not reveal which rules are active. Precision supplies optional evidence, not targeting instructions. Any future coordination would need explicit opt-in and a supported handoff that does not compete with existing controllers.
