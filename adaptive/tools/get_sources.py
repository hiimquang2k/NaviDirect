# SPDX-License-Identifier: GPL-2.0-or-later
"""Extract the model inputs from AMD's FidelityFX SDK 2.4.0 upscaler DLL (MIT licence).

usage: get_sources.py <path to amd_fidelityfx_upscaler_dx12.dll from FidelityFX SDK 2.4.0> [outdir]

Writes <outdir>/p0.dxbc .. p13.dxbc (the 14 compiled FSR 4 upscaler shaders) and
<outdir>/weights.bin (the 27,392-byte int8 weight table). outdir defaults to ../sources.
Nothing from the graphics driver is used. These files are AMD's work and are not
part of this source tree; they are recreated here at build time.
"""
import hashlib, struct, sys
from pathlib import Path as P

SDK_SHA256 = 'aad4fccccb29084a655f9a4f9f613bd22c8c03fb4a0f8840148cc6543b4ccace'
# Shader containers, in the order the model scripts number them (p0 .. p13). Each container's
# length is the uint32 at offset 24 of its DXBC header.
SHADERS = [0xb032d0, 0x43c400, 0x3a4000, 0x4514e0, 0x703960, 0x35ede0, 0x1a88e0,
           0x965570, 0x259260, 0x3e6940, 0x637d90, 0x7446c0, 0x9fa170, 0x2b97a0]
WEIGHTS, WEIGHTS_SIZE = 0xad65e0, 27392


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    dll = P(sys.argv[1])
    out = P(sys.argv[2]) if len(sys.argv) == 3 else P(__file__).resolve().parent.parent / 'sources'
    d = dll.read_bytes()
    h = hashlib.sha256(d).hexdigest()
    if h != SDK_SHA256:
        sys.exit(f'{dll}: sha256 {h}, expected {SDK_SHA256} (FidelityFX SDK 2.4.0 amd_fidelityfx_upscaler_dx12.dll)')
    out.mkdir(parents=True, exist_ok=True)
    for i, off in enumerate(SHADERS):
        n = struct.unpack_from('<I', d, off + 24)[0]
        b = d[off:off + n]
        assert b[:4] == b'DXBC' and len(b) == n, (i, hex(off))
        (out / f'p{i}.dxbc').write_bytes(b)
    (out / 'weights.bin').write_bytes(d[WEIGHTS:WEIGHTS + WEIGHTS_SIZE])
    print(f'extracted 14 shaders and weights to {out}')


if __name__ == '__main__':
    main()
