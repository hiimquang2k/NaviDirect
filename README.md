# NaviDirect 1.1

NaviDirect brings AMD's machine-learning upscaling and frame generation to the Radeon RX 5700 XT and other RDNA 1
cards, which AMD's FSR 4 does not support. It has three parts:

- **NaviFrame 1.0**, a frame generation DLL. It runs the neural network of AMD FidelityFX frame generation 4.0.1 on
  RDNA 1 with its own shaders, scheduling, motion reprojection, HUD handling and edge repair.
- **Adaptive 4.17**, an upscaler DLL. It runs AMD's FSR 4 upscaling network (from AMD FidelityFX SDK 2.4.0) on RDNA 1,
  pruned and refitted to run faster than the full network while scoring slightly higher on our test scenes.
- **NaviDirect Control Center**, a small Windows app that installs Adaptive and NaviFrame into a game, switches back to
  AMD's original files, and shows live status.

It is an independent, unofficial project, not affiliated with or endorsed by AMD.

> **Status: in development.** Adaptive and NaviFrame are betas. It has been tested with test scenes on one card (RX 5700 XT) and
> one game (The Witcher 3); expect rough edges, and use **Restore AMD** if anything looks wrong. Reports are welcome
> in Issues.

## Requirements

- A DX12 game that uses AMD's split FidelityFX DX12 DLLs, loader `amd_fidelityfx_loader_dx12.dll` version 2.3.0.2740,
  with `amd_fidelityfx_framegeneration_dx12.dll` next to it. Developed and tested with **The Witcher 3 (DX12)**.
  Games that build FSR into their own files, or use another loader version, are not supported.
- Adaptive: 1920×1080 or 2560×1440 output, any render resolution up to the output. NaviFrame: 1920×1080 SDR output,
  one generated frame per real frame. Unsupported settings fall back to AMD's own upscaler or frame generation.
- A GPU with shader model 6.6 and 32-wide waves, with a current driver. **Tested on the RX 5700 XT.** Other RX 5000
  cards (RX 5700, 5600 XT, 5500 XT, 5300 and laptop RX 5000M) use the same RDNA 1 design and should work, but are
  untested; please report your results in Issues. Newer Radeon cards also meet the requirements but are untested.
- Video memory: Adaptive adds about 90 MB at 1080p (AMD's FSR 3.1 upscaler about 135 MB). NaviFrame adds about 270 MB
  (AMD's own frame generation about 220 MB) and needs at least 512 MB free when the game starts frame generation;
  otherwise NaviFrame steps aside and AMD's frame generation runs instead.
- Offline single-player only. Do not use it with anti-cheat.

## Install

1. Download `NaviDirect.exe` from Releases. It needs no installer (Windows with .NET Framework 4.8).
2. Close the game. Open NaviDirect, pick the game (or **Browse EXE…**).
3. Under **Upscaling** choose **Adaptive 4.17** and under **Frame generation** choose **NaviFrame 1.0** (either or both),
   then **Apply changes**. The first apply keeps a verified backup of each AMD original file.
4. In the game, select AMD FSR upscaling and frame generation as usual.

**Restore AMD** puts AMD's original files back. In game, **Scroll Lock** switches between NaviFrame and AMD's own frame
generation for comparison. Logs: `%TEMP%\NaviFrame-W3.log`.

The Control Center only replaces files whose SHA-256 it knows, and refuses unknown versions. Upscaler log:
`%TEMP%\NaviDirect-A49.log`.

## Results

### Adaptive 4.17

Upscaling 1280×720 to 1920×1080 on an RX 5700 XT, six test scenes (a synthetic scene and five photos panned 12×6 px per
frame), compared with a 36-sample reference. PSNR is higher-is-better; "edges" counts only the 5% sharpest pixels.

| Upscaler | PSNR | PSNR, edges | GPU time per frame | Video memory |
|---|---:|---:|---:|---:|
| Adaptive 4.17 | 40.89 dB | 30.31 dB | 1.73 ms | 90 MB |
| AMD FSR 3.1 (what RDNA 1 gets from the game's AMD DLL) | 38.34 dB | 27.95 dB | 0.88 ms | 135 MB |

Adaptive costs about 0.85 ms more per frame than FSR 3.1 for a clearly sharper, steadier image. Frame-to-frame
shimmer on a panning test is on par with AMD's unpruned FSR 4 network.

### NaviFrame 1.0

Test scenes on an RX 5700 XT: the camera circles a character in front of scenery at three distances. Each cell is the
percentage of wrong pixels within 40 px of the character / on his outline (lower is better). Turn speed is how far the
distant scenery moves per real frame.

| Scenery behind him | NaviFrame 1.0, 64 px | AMD FG, 64 px | NaviFrame 1.0, 256 px | AMD FG, 256 px |
|---|---|---|---|---|
| far | 6.3 / 0.7 | 8.3 / 0.0 | 16.3 / 1.6 | 23.4 / 0.0 |
| 2× his distance | 2.4 / 0.7 | 3.9 / 0.0 | 9.5 / 2.5 | 15.7 / 0.0 |
| 1.4× his distance | 2.0 / 0.1 | 2.3 / 0.0 | 9.6 / 2.2 | 9.9 / 0.0 |

"AMD FG" is AMD's frame generation, the one the game ships, run on the same GPU. GPU time per generated 1080p frame on
the RX 5700 XT is about 1.65 ms. Expect roughly 1.8–2.1 ms on an RX 5700 or 5600 XT and 3–3.5 ms on an RX 5500 XT
or 5300 (estimates from compute units and memory bandwidth, not measured). At 120 fps output a frame lasts 8.3 ms,
so the gain from frame generation is smaller on the smaller cards.

**Known limits.** In very fast turns, scenery hidden in both real frames is filled with a blur of the surrounding
background, which can look like a soft smudge beside a character. Test scenes are synthetic: no hair, cloth or the game's
own motion vectors.

## Build from source

Windows x64, Visual Studio with C++ (tested with Visual Studio 2026) (run from an *x64 Native Tools* prompt), DXC (DirectX Shader Compiler)
and Python 3. Adaptive also needs Python 3.12 with numpy, the Windows SDK 10.0.26100 (dxc, fxc, rc, `dxcompiler.lib`) and
DXC 1.8.2502.8 (`DXC_RGA`, used for a few shaders so they build byte for byte the same).

```
cd naviframe
python tools\get_weights.py "<path to AMD's amd_fidelityfx_framegeneration_dx12.dll>"
set DXC=<path to dxc.exe>
build.cmd
cd ..\adaptive
set DXC_RGA=<path to dxc.exe 1.8.2502.8>
build.cmd "<path to AMD FidelityFX SDK 2.4.0 Kits\FidelityFX\signedbin\amd_fidelityfx_upscaler_dx12.dll>"
cd ..\control-center
build.cmd
```

`get_weights.py` copies the network weights out of AMD's own DLL (SHA-256 `02297BEE…`, from AMD FidelityFX SDK v2.3.0
or the game). The shaders build byte for byte the same as the release. Adaptive's `build.cmd` extracts AMD's 14 FSR 4
shaders and network weights from the SDK 2.4.0 upscaler DLL (SHA-256 `AAD4FCCC…`), prunes and refits the network
(`study/`), rewrites the shaders (`navidirect/tools/model/`, `adaptive417/port.py`) and builds the DLL; it checks every
asset and the final DLL against the release hashes (`tools/verify.py`). Your DLL's own hash will differ (the compiler
stamps the build time), so put it in `Engine.cs` (`Hashes`, entry 18) before building the Control Center.

| Folder | Contents |
|---|---|
| `naviframe/` | the frame generation DLL: game bridge, D3D12 host, network graph, HUD and compose shaders |
| `naviframe/shaders/` | the 136 compute shaders and their build lines |
| `naviframe/data/blayers.csv` | the layout of the network's 52 learned layers |
| `adaptive/` | the Adaptive upscaler: extraction, pruning and refit, shader rewrites, the D3D12 provider |
| `control-center/` | the WPF Control Center |
| `third_party/ffx/` | AMD FidelityFX API headers (MIT) |

## Roadmap

- Testing on more RDNA 1 cards and games (reports welcome).
- Sharper upscaling without extra shimmer: end-to-end training through the upscaler's frame-to-frame loop (research).

## License

GPLv3, see `LICENSE`. Files marked `GPL-2.0-or-later` may also be used under that licence. The network weights and
shaders that Adaptive and NaviFrame build on are AMD's, under MIT; see `THIRD_PARTY_NOTICES.md`, which also credits
other projects.
