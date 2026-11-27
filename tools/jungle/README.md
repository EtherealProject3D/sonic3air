# Playable authored Jungle Lab — 2026-11-27

Authorized by the user's `lets make it playable, forge it`. Owner: Engine Work (01W).
Built on `f90ca4f479da2a5264bfad685ddf1389f2db9ea8` and its genuine HD renderer.

This is a small 384×224 logical test scene: jungle-v2 plus the canonical builder's
left/right test neighbors, original Sonic and A.I.R.'s existing running/jumping/
rolling movement. It is not a ROM chunk substitution, a complete stage or an HD
character pack. The background is deliberately a plain placeholder.

## Play

Build the fork using `tools/hd-proof/build-windows.ps1` first (see that folder's
README for VS 2022 requirements). Install Python, NumPy and Pillow. Supply the
combined ROM and the main project's published `hd-production` directory, including
`build.py`, `jungle-v2.png` and `style-source.png`:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\jungle\run-jungle.ps1 -RomPath 'C:\path\combined.bin' -ProductionPath 'C:\path\Sonic-3-Knuckles-HD\hd-production'
```

Move with arrows or the controller D-pad/stick. Default keyboard jump is **A or S**;
Xbox-compatible A/B mapping follows A.I.R. **Up switches collision paths. Enter /
controller Start opens pause**, which offers restart/options. Close the window to
exit. Physical controller compatibility and pause/options still need user checking.
These are A.I.R.'s bindings, not the Rust frontend's Space-to-jump bindings.

Default render scale is 8; `-Scale 1` offers the original-density comparison. Every
launch prepares a fresh isolated runtime under ignored `hd-proof-runtime`. Interactive
input/settings persist separately under `hd-proof-runtime/jungle-preferences` after
normal exit. Test scenarios do not load or overwrite those preferences. ROMs and
recordings are never committed. Fork main and the Rust application remain intact.

## Scene contract

The adapter verifies the published sample SHA256 and LF-normalized builder SHA256,
then executes only the pinned builder's preparation functions. It reproduces the
central image exactly and generates the same reflected-material test neighbors.
No authoring files are changed. Generated textures/data stay in ignored runtime.

The source's 128×128 coordinates remain gameplay coordinates; artwork is 8× RGBA.
Origin is (0,96), spawn is (64,72), and original character bounds keep X in [16,368].
The original ROM remains unchanged. Authored masks are exported as packed rows:
10,880 path-1 pixels and 255 path-2 pixels per cell. Four-direction queries read the
solid mask; normals follow the author's analytic surface with A.I.R.'s even-angle
convention. Top-only queries use a swept upper boundary, allowing upward passage
from below. Both paths remain separate. Path 2 intentionally has gaps; falling out
respawns Sonic. This test adapter is not a generic arbitrary-level collision system.

The dedicated mod replaces the stage loop, disables original planes/rings/events,
clears original objects and creates the existing Sonic object. Movement code is not
copied or rewritten. The foreground overlay comes from the author's priority rule
(opaque art above local Y=46); it is not collision. RGBA terrain ignores the original
palette fade tint. Character graphics and audio remain original A.I.R. resources;
no remastered audio is supplied or audibly certified by this delivery.

## Verification

Run `run-jungle.ps1` with `-TestScenario 1` for two-direction traversal/two jumps,
`-TestScenario 2` for path switching/top-only contacts, or `-TestScenario 3` for
upward passage from below followed by landing. Test runs record 600 scene frames,
capture the final framebuffer at simulation frame 1000 and exit automatically.
Run scenario 1 at scales 1 and 8, then:

```powershell
python .\tools\jungle\verify-jungle.py 'PRIMARY_8X_GAME_DIRECTORY' 'PRIMARY_1X_GAME_DIRECTORY' 'PATH2_GAME_DIRECTORY' 'UNDERSIDE_GAME_DIRECTORY' --output jungle-results.json
```

See `evidence.json`: both-direction traversal, spawn/two jump landings, render-scale
independent traces, top-only contacts, underside passage and 597,673 exact visible
source pixels were verified. Only numerical evidence is published; captures and
trace binaries remain local. Original engine build verification is recorded by the
parent HD proof. No C++ changes or new engine build were needed for this scene.

The stage was visually inspected. During the later manual interaction check the user
stopped Computer Use with physical Escape; UI automation stopped immediately and the
interactive window was left untouched. Keyboard gameplay, pause/options, preferences
round-trip and physical Manba operation are consequently not reported as tested.

Remaining: longer scenes/camera scrolling, independently authored neighbors, more
collision shapes/loops, HD Sonic, production backgrounds/effects, remastered audio,
performance qualification and Rust frontend integration. Keep this feature branch
unmerged until approved. Existing GPL and component-specific notices apply.
