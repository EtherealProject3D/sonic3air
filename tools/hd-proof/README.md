# Genuine HD framebuffer proof — 2026-11-27

This branch modifies Oxygen's rendering density while preserving gameplay dimensions.
Upstream baseline: `5121cb9a52aeb96d20812ef77f115ea3d532e7d6`.
Owner: EtherealProject3D Engine Work (01W). The user authorized this first phase
with `forge it`. Fork main and the existing Rust/Classic application remain unchanged.

## What this proves

`HdRenderScale` (1–8, default 1) separates physical framebuffer allocation from
logical coordinates. OpenGL color/depth/processing targets, viewport/scissors and
the final GameView composite retain the selected density. Shader projections and
simulation dimensions stay logical. HD presentation bypasses pixel-art enlargement
filters. Software rendering remains scale 1.

The opt-in review card draws the supplied 1024×1024 RGBA image in a 128×128 logical
rectangle at (128,64). It has **no collision**, does not replace ROM terrain, and
is not a playable jungle level. The surrounding game still uses original graphics.

At simulation frame 720, the verified 8× final frame was 3200×1792. All 712,361
opaque source pixels matched exactly in the final capture. The result differed
from nearest-neighbor enlargement of the 1× capture. Complete 64 KiB RAM snapshots
matched between 1× and 8× runs. This is one no-input startup sequence, not proof of
all gameplay, rendering effects or controller compatibility. See [evidence.json](evidence.json).

## Build on Windows

Requires Visual Studio 2022 Desktop development with C++, v143/Windows SDK and
Windows PowerShell 5.1 or newer. From the fork checkout:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\hd-proof\build-windows.ps1
```

The helper builds Release x64 dependencies, copies their headers/libraries, and
builds `Oxygen/sonic3air/bin/Release_x64/Sonic3AIR.exe`. Later builds may use
`-SkipExternals`. No global Visual Studio settings are changed. The unchanged
baseline and modified source both built successfully on VS 2022 17.14/v143 here.
The baseline executable SHA256 was
`fe39d2d0160f483833567559198caadca2f1b59b0e68d67558e4d1d0ed49f7b7`.
Executable hashes identify local artifacts; byte-identical rebuilding is not claimed.

Use a normal full checkout or a sparse checkout containing `framework`, `librmx`,
`Oxygen/lemonscript`, `Oxygen/oxygenengine`, `tools`, and these `Oxygen/sonic3air`
directories: `build`, `source`, `scripts`, `___internal/icon`, `data/binary`,
`data/font`, `data/images`, `data/rawdata`, `data/sprites`, `data/audio/original`.
Cone-mode sparse checkout includes parent files such as metadata automatically.
The proof does not need `data/audio/remastered`.

## Run and verify

Supply your own compatible combined 4 MB ROM and the existing jungle-v2 PNG from
the main project. Do not place either in tracked fork paths.

```powershell
.\tools\hd-proof\run-proof.ps1 -RomPath 'C:\path\combined.bin' -ImagePath 'C:\path\jungle-v2.png' -Scale 8
.\tools\hd-proof\run-proof.ps1 -RomPath 'C:\path\combined.bin' -ImagePath 'C:\path\jungle-v2.png' -Scale 1
```

Each command prints a fresh run directory under ignored `hd-proof-runtime`.
It uses portable saves and an explicit source-script profile. A checksum-verified
official v26.03.28 Windows x64 package supplies bootstrap runtime resources/notices;
the source-built executable and current source scripts, engine data and game/original
audio resources override it. No remastered recordings are copied from source.
`-PackageArchive` can supply that already downloaded ZIP. `-SetupOnly` prepares
without launching. `-CaptureFrame 0` leaves an interactive review session open.

By default each run stops at frame 720, saves `hd-proof/final.png` and `ram.bin`,
logs dimensions/frame/success and exits. Keep input idle for comparisons. Then:

```powershell
python -m pip install Pillow numpy
python .\tools\hd-proof\verify-proof.py 'C:\path\scale-1-run\sonic3air_game' 'C:\path\scale-8-run\sonic3air_game' --output proof-results.json
```

The verifier fails on wrong frame/dimensions, mismatched executable/artwork, lost
source detail or unequal RAM. Captures and RAM may contain ROM-derived material:
keep them local. Only hashes and numerical results are published here.

## Modified source and boundaries

- Configuration: opt-in render scale, review image and exact-frame capture controls.
- VideoOut/OpenGLRenderer: logical/physical resolution separation and review card.
- Drawer/DrawCommand/OpenGLDrawer: scaled physical targets with logical UI coordinates.
- GameView: high-resolution final composite and captures; no low-resolution bottleneck.
- Simulation: proof-only stop at the requested frame; default zero leaves normal execution.

No gameplay scripts, ROM data, collision, movement rules or audio code were changed.
Visual inspection confirmed the running review card. Tests did not establish
water/palette effects, every priority/parallax case, long-session stability, software
fallback switching, other aspect ratios, custom geometry or physical controller input.
8× increases target pixel count by 64; broad GPU performance qualification is pending.
No production asset replacement contract or automatic character scaling is added yet.

Existing GPL and component-specific notices remain applicable. In particular, retained
sound-component noncommercial terms require review before redistribution. This branch
publishes modified source and proof tooling, not a game binary, ROM or soundtrack pack.

Next phase: define/load authored jungle collision, spawn and camera bounds using
A.I.R.'s existing movement and sensors. That work requires its own agreed authorization.
Return to HOLD after this proof's handoff; do not merge this branch automatically.
