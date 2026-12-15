# SPDX-License-Identifier: GPL-2.0-or-later
from optpost import *
def rounded(dest):
    s=P('p10.ll').read_text()
    src=P('backend.py').read_text()
    mapped={}
    # Replace integer shift rounding, saturation and byte packing with
    # exact power-of-two scaling, round-to-even and float clamps.
    for i in range(16):mapped[1578+i//4*37,i%4]=(1541-i,-128,256)
    for i in range(32):mapped[1858+i//4*41,i%4]=(1693+4*i,0,256)
    for i in range(16):mapped[2337+i//4*56,i%4]=(2313+(i//4)*56+i%4,-128,1)
    src=src.replace('        if i!=3:x=emit',"""        pair=int(x[1:]),i
        if pair in mapped:
            n,low,den=mapped[pair]
            v='%'+str(n)
            if den!=1:
                v=emit(f'sitofp i32 {v} to float')
                v=emit(f'fmul fast float {v}, 3.906250e-03')
                v=emit(f'call float @dx.op.unary.f32(i32 26, float {v})')
            v=emit(f'call float @dx.op.binary.f32(i32 35, float {v}, float {low:.6e})')
            v=emit(f'call float @dx.op.binary.f32(i32 36, float {v}, float 1.270000e+02)')
            cache[key]=v
            return v
        if i!=3:x=emit""")
    scope={'mapped':mapped}
    exec(compile(src,'backend.py','exec'),scope)
    scope['variant']='dc'
    ir=scope['rewrite'](s).replace('!2 = !{i32 1, i32 9}','!2 = !{i32 1, i32 8}')
    P('tune/round.ll').write_bytes(ir.encode())
    subprocess.run(['../asm.exe','-','tune/round.ll',dest/'p10d.bin'],check=True)
if __name__=='__main__':
 f=setup('round')
 shutil.copyfile('tune/static/p8.bin',f/'p8.bin')
 rounded(f)
