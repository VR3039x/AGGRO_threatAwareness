# Your Time to Tank - Threat Awareness | AGGRO skin kit 0.2.3

Install a replacement as `Interface/A99RO/A99RO.swf` in a separate MO2 mod that wins file conflicts. Restart Skyrim after swapping the file. In **Your Time to Tank > Appearance**, select **SWF**. To go back, select **Native**; no uninstall needed.

The included diamond skin is generated with `python skin/build.py` from the repository root (Python 3.9+, standard library only). Edit `artwork()` to change the color and clockwise polygon points. Running the script writes the generated example under `data/Interface/A99RO/`, not your game files.

The included movie is uncompressed SWF 7 (FWS), with two target states. There are no elevated, party or boss-specific exports.

For other tools: export a Scaleform-compatible AS2 movie with a transparent, empty 1280×720 stage. Export two MovieClip symbols on frame 1, linkage names **aggroOther** (open silver diamond) and **aggroPlayer** (red diamond with a filled center). Draw around (0,0), nominal radius 10 logical pixels. Any artwork can replace the example. No ActionScript required. Do not place examples on the stage: AGGRO attaches 12 pairs at depths 100–123, setting visibility, position, scale and alpha. Animate inside each clip rather than overriding those properties. Boss and floating marks share the symbols. Only install trusted SWFs.

Check `A99RO.log` for `SWF ready` or fallback. A valid empty stage alone looks blank in standalone players. Test both target states in game, then open MCP and verify neither remains visible. If loading fails, correct the file and restart before retrying.
