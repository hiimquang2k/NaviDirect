# NaviDirect 1.0

NaviDirect brings AMD's machine-learning frame generation to the Radeon RX 5700 XT and other RDNA 1 cards, which AMD's
FSR 4 does not support. It has two parts:

- **NaviFrame 1.0**, a frame generation DLL. It runs the neural network of AMD FidelityFX frame generation 4.0.1 on
  RDNA 1 with its own shaders, scheduling, motion reprojection, HUD handling and edge repair.
- **NaviDirect Control Center**, a small Windows app that installs NaviFrame into a game, switches back to AMD's original
  files, and shows live status.

It is an independent, unofficial project, not affiliated with or endorsed by AMD.

## Requirements

- A DX12 game that uses AMD's split FidelityFX DX12 DLLs, loader `amd_fidelityfx_loader_dx12.dll` version 2.3.0.2740,
  with `amd_fidelityfx_framegeneration_dx12.dll` next to it. Developed and tested with **The Witcher 3 (DX12)**.
  Games that build FSR into their own files, or use another loader version, are not supported.
- 1920×1080 SDR output, one generated frame per real frame.
- A GPU with shader model 6.6 and 32-wide waves (RDNA 1 or newer). Tuned on the RX 5700 XT.
- Offline single-player only. Do not use it with anti-cheat.

## Install

1. Download `NaviDirect.exe` from Releases. It needs no installer (Windows with .NET Framework 4.8).
2. Close the game. Open NaviDirect, pick the game (or **Browse EXE…**).
3. Under **Frame generation** choose **NaviFrame 1.0**, then **Apply changes**. The first apply keeps a verified backup
   of AMD's original file.
4. Turn on frame generation in the game as usual.

**Restore AMD** puts AMD's original files back. In game, **Scroll Lock** switches between NaviFrame and AMD's own frame
generation for comparison. Logs: `%TEMP%\NaviFrame-W3.log`.

The Control Center only replaces files whose SHA-256 it knows, and refuses unknown versions. Upscaling stays AMD's own.

## Results

Test scenes on an RX 5700 XT: the camera circles a character in front of scenery at three distances. Each cell is the
percentage of wrong pixels within 40 px of the character / on his outline (lower is better). Turn speed is how far the
distant scenery moves per real frame.

| Scenery behind him | NaviFrame 1.0, 64 px | AMD FG, 64 px | NaviFrame 1.0, 256 px | AMD FG, 256 px |
|---|---|---|---|---|
| far | 6.3 / 0.7 | 8.3 / 0.0 | 16.3 / 1.6 | 23.4 / 0.0 |
| 2× his distance | 2.4 / 0.7 | 3.9 / 0.0 | 9.5 / 2.5 | 15.7 / 0.0 |
| 1.4× his distance | 2.0 / 0.1 | 2.3 / 0.0 | 9.6 / 2.2 | 9.9 / 0.0 |

"AMD FG" is AMD's frame generation, the one the game ships, run on the same GPU. GPU time per generated 1080p frame on
the RX 5700 XT is about 1.65 ms.

**Known limits.** In very fast turns, scenery hidden in both real frames is filled with a blur of the surrounding
background, which can look like a soft smudge beside a character. Test scenes are synthetic: no hair, cloth or the game's
own motion vectors.

## Build from source

Windows x64, Visual Studio with C++ (tested with Visual Studio 2026) (run from an *x64 Native Tools* prompt), DXC (DirectX Shader Compiler)
and Python 3.

```
cd naviframe
python tools\get_weights.py "<path to AMD's amd_fidelityfx_framegeneration_dx12.dll>"
set DXC=<path to dxc.exe>
build.cmd
cd ..\control-center
build.cmd
```

`get_weights.py` copies the network weights out of AMD's own DLL (SHA-256 `02297BEE…`, from AMD FidelityFX SDK v2.3.0
or the game). The shaders build byte for byte the same as the release. Your DLL's own hash will differ (the compiler
stamps the build time), so put it in `Engine.cs` (`Hashes`, entry 18) before building the Control Center.

| Folder | Contents |
|---|---|
| `naviframe/` | the frame generation DLL: game bridge, D3D12 host, network graph, HUD and compose shaders |
| `naviframe/shaders/` | the 136 compute shaders and their build lines |
| `naviframe/data/blayers.csv` | the layout of the network's 52 learned layers |
| `control-center/` | the WPF Control Center |
| `third_party/ffx/` | AMD FidelityFX API headers (MIT) |

## Roadmap

- **1.1: Adaptive upscaler.** An FSR 4 (4.1.2 Lite network) upscaler for RDNA 1. It will be built on your own PC from
  your installed AMD driver, so no AMD driver files are shared.

## License

GPLv3, see `LICENSE`. The network weights are AMD's, under MIT; see `THIRD_PARTY_NOTICES.md`, which also credits the
Vela project.
