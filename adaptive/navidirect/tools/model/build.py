# SPDX-License-Identifier: GPL-2.0-or-later
from scan import *
import backend
from prepass import prepass
# Inputs extracted from the FidelityFX SDK 2.4.0 DLL by tools/get_sources.py (directory in NAVIDIRECT_SOURCES).
src=P(os.environ['NAVIDIRECT_SOURCES'])
w=(src/'weights.bin').read_bytes();assert len(w)==27392
P('weights.bin').write_bytes(w+bytes(131072-27392))
for idx in range(14):
 b=(src/f'p{idx}.dxbc').read_bytes()
 assert b[:4]==b'DXBC'
 s=dump(b).replace('\r','')
 P(f'p{idx}.ll').write_text(s)
 if 'call i32 @dx.op.dot4AddPacked' not in s:
    P(f'p{idx}.bin').write_bytes(b);continue
 for mode in ['exact','dc']:
    backend.variant=mode
    ir=backend.rewrite(s)
    ir=ir.replace('!2 = !{i32 1, i32 9}','!2 = !{i32 1, i32 8}')
    P('temp.ll').write_bytes(ir.encode())
    subprocess.run(['../asm.exe','-','temp.ll',f'p{idx}{"d" if mode=="dc" else ""}.bin'],check=True)

# When the motion vector falls outside the history, seed the reprojected
# sample with the current reconstruction just as in the reset case.
s=P('p1.ll').read_text()
for k in range(3):
 orig=f'%{321+k} = select i1 %320, float %{215+k}, float 0.000000e+00'
 assert orig in s
 s=s.replace(orig,orig.replace('0.000000e+00',f'%{215+k}'))
s=s.replace('!2 = !{i32 1, i32 9}','!2 = !{i32 1, i32 8}')
P('temp.ll').write_bytes(prepass(s).encode())
subprocess.run(['../asm.exe','-','temp.ll','p1.bin'],check=True)
