# Third-party notices

## AMD FidelityFX frame generation 4.0.1 weights (MIT)

NaviFrame runs the neural network of AMD FidelityFX frame generation 4.0.1. Its learned weights are two byte ranges of
`amd_fidelityfx_framegeneration_dx12.dll` from AMD FidelityFX SDK v2.3.0 (`Kits/FidelityFX/signedbin`), which the SDK's
`docs/license.md` lists under the MIT license. The released NaviFrame DLL embeds them. This repository does not store them:
`naviframe/tools/get_weights.py` copies them from AMD's DLL.

## AMD FidelityFX upscaler, FSR 4 network and shaders (MIT)

Adaptive is built from AMD's FSR 4 upscaler: 14 compute shaders and the network weights in
`amd_fidelityfx_upscaler_dx12.dll` from AMD FidelityFX SDK v2.4.0 (`Kits/FidelityFX/signedbin`, SHA-256
`aad4fccccb29084a655f9a4f9f613bd22c8c03fb4a0f8840148cc6543b4ccace`), which the SDK's `docs/license.md` lists under the
MIT license. The released Adaptive DLL embeds modified versions of these shaders and weights (pruned, refitted and
rewritten for RDNA 1) and two of them unchanged. This repository does not store them: `adaptive/tools/get_sources.py`
copies them from AMD's DLL at build time. `adaptive/study/moments.npz` holds statistics of the network's activations.

The MIT license text below applies to this AMD material.

## AMD FidelityFX API headers (MIT)

`third_party/ffx` and `naviframe/ffx_framegeneration.h` are unmodified headers from the AMD FidelityFX SDK.

```
Copyright (C) 2024 Advanced Micro Devices, Inc.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files(the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and /or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions :

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

## Vela (GPLv3), credit

The layer layout of NaviFrame's network (its 52 learned layers and their order) was worked out with the help of the
Vela project's model graph for FSR 4 frame generation (https://github.com/zrprod9-cmyk/vela). No Vela code is included.
NaviDirect is GPLv3 as well.

## Other credits

- Two of Adaptive's shader rewrites (`adaptive/navidirect/tools/model/post.py`, `prepass.py`) follow a sample-sharing
  method from zgauthier2000/fsr4-shader-performance-overrides (GPL-2.0-or-later). No code is copied.
- The DXIL assembler `adaptive/navidirect/tools/asm.cpp` adapts code from HelixSR's timing kit
  (https://github.com/lonewolf0622/HelixSR/tree/main/timing-kit, GPL-2.0-or-later).

AMD, FidelityFX and Radeon are trademarks of Advanced Micro Devices, Inc. NaviDirect is an independent, unofficial
project and is not affiliated with or endorsed by AMD.
