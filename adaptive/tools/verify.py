# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare a build with the published Adaptive 4.17 hashes.  usage: verify.py <out\adaptive417> [--dll]
Exit 2 if an asset differs; with --dll, exit 1 if only the DLL differs."""
import hashlib, sys
from pathlib import Path as P
DLL = '91cc032ee45d51cfe13229f1de30e32368b8366ca407459df40dc0053248f935'
ASSETS = {
 100: 'f0478dafac9ba951ea344c3ba821097904ec264be35345e740c0d89451b77c8c',
 101: 'e002b3291da99177d5469627f95771fb9020f5bb0d53f74b022ae5c812fc4ae1',
 102: '74ed1a424801d5b615500c5ab77d032da3ae40dcb371e91bc83b9716a07bccab',
 103: '02628d0fc30c772aa5eb381156bcdd87cdc3434cb79451ed19adef77c54b4b2b',
 104: 'e27a8bd83993a3d55958f6f999b5c065d0d6e88af6ab26ee58d07c32609bb1d9',
 105: '0c501a9d1047f7463c4a1bb1e1a8abd911cdf2ccd9d21fa3276925eb910bb301',
 106: '6fb66cd9531776a55a9e7863ae5477578568ef3a71b5ebc1b78208d468fc16e2',
 107: '847f3df8340eebc8c3ccb83b712ad318d1e3f4708f2ce9a87487aa07480bdcb1',
 108: '5b0c929d4e05afcaa32fb18d99bf2f4cad7772495a2dad607524b23d5bc2cc48',
 109: '3b270d04f0415d69878cf3ee849714fddac54c6e1cc64526c51901773db83b97',
 110: '685b2d0be63d0765e4f95866da4115bd21190ac46e0ca85ef5aa3c6ab46e4fa6',
 111: '427552bf882bd41f1870639f796bb9fe8d2b348d197d16ebb751c00d7984b084',
 112: 'b42e75970634970d3209ddf51463714f4cffa5a91e4ceb613b7cb8a6664d4acb',
 121: '9edc24e3d3bbf7a5792f14f1e447f52f1e98627f5a9fde11c7d902bbf64e73cc',
 122: '208c1c2d15b378ab538a0d6c34a8f99532fb81ee4a1035e9b75f081b25c42c02',
 123: '02628d0fc30c772aa5eb381156bcdd87cdc3434cb79451ed19adef77c54b4b2b',
 124: 'e27a8bd83993a3d55958f6f999b5c065d0d6e88af6ab26ee58d07c32609bb1d9',
 125: '0211c5e41ba337f88867d450a7e0a64b8d587518ff1432edce4bf580e3718495',
 126: '2856f15087fc647516cd38584f38f05438a879016af4cbab807870cf0efead9c',
 127: '71c999d18911b99a9f87526b8a29cc4ad4d4c1d69f6813d292f3f0c3cbcc9622',
 128: '0ed061a76c1070cd5ceeecb712f7f98d52625f294c178ef2651a5627b9af4665',
 129: '0dbd8249025f533ced94d16e9a6608821a4c3a2851c8ebe8c2f7f078e317720d',
 130: 'b1cb41245439c2ed7066184798693fbe88aa7f13937e52424f892f7c37892109',
 131: '0d06eb615d46b5858e1728e786ecb33ac5e06f0d85f2dd6f882db48f7d16f403',
 132: 'e87135cf9141c384bf50ee53e0c4fbcc43f59c306d077228ce6ec9d190ed855b',
}
d = P(sys.argv[1]); bad = 0
for n, want in ASSETS.items():
    got = hashlib.sha256((d / 'assets' / f'{n}.bin').read_bytes()).hexdigest()
    bad += got != want
    print(n, 'identical' if got == want else 'DIFFERENT ' + got)
got = hashlib.sha256((d / 'amd_fidelityfx_upscaler_dx12.dll').read_bytes()).hexdigest()
print(f'assets: {len(ASSETS) - bad}/{len(ASSETS)} identical')
print('dll', got, 'identical to 4.17' if got == DLL else 'DIFFERENT from 4.17 ' + DLL)
sys.exit(2 if bad else 1 if '--dll' in sys.argv and got != DLL else 0)
