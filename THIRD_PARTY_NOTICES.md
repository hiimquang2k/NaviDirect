# Third-party notices

## AMD FidelityFX frame generation 4.0.1 weights (MIT)

NaviFrame runs the neural network of AMD FidelityFX frame generation 4.0.1. Its learned weights are two byte ranges of
`amd_fidelityfx_framegeneration_dx12.dll` from AMD FidelityFX SDK v2.3.0 (`Kits/FidelityFX/signedbin`), which the SDK's
`docs/license.md` lists under the MIT license. The released NaviFrame DLL embeds them. This repository does not store them:
`naviframe/tools/get_weights.py` copies them from AMD's DLL.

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

AMD, FidelityFX and Radeon are trademarks of Advanced Micro Devices, Inc. NaviDirect is an independent, unofficial
project and is not affiliated with or endorsed by AMD.
