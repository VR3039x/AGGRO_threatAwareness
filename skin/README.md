# Your Time to Tank | SWF skins

Run from the source root with Python 3.9+ (standard library). Each command writes `Interface/A99RO/A99RO.swf` under the indicated root.

| Skin | Command | Root |
|---|---|---|
| Diamond | `python skin/build.py` | `data` |
| Skin 01 — Watchmark | `python skin/watchmark.py` | `out/Watchmark` |
| Skin 02 — Dragon Claw | `python skin/claw.py` | `out/DragonClaw` |

Install one override above the main file in conflict priority. Restart Skyrim and choose SWF. Disable the override and restart to restore Diamond. Native does not use SWF art.

Use an empty transparent 1280 × 720 AS2 stage. Export frame-one MovieClips centered at (0,0) with a nominal radius of 10 logical pixels. Keep polygons inside ±16. No scripts are required. The plugin controls position, visibility, scale and alpha.

- `aggroOther` and `aggroPlayer` are required. Watchmark adds a central jewel when targeting you. Two-symbol skins reuse tinted other-target art for memory and pulse contours.
- `aggroMemory` and `aggroPulse` are optional. Dragon Claw uses one silver cut for others, two amber for memory and three red for you. Its pulse extends the three tips twice without a ring.

The older `skin/variants.py` generates experimental examples, not the release overrides. Original artwork and generators: © 2026 VR3039x / VX09. See [license and additional permissions](../README.md#license).
