# SPDX-License-Identifier: GPL-2.0-or-later
from opt3 import *
from pathlib import Path as P
import struct,shutil,sys,subprocess
def setup1(tag):
 f=P('one')/tag
 f.mkdir(exist_ok=True,parents=True)
 for n in ['weights.bin','p3d.bin','p10d.bin']+[f'p{i}.bin' for i in range(11)]:
    shutil.copyfile(P('tune/flow')/n,f/n)
 return f
def generate(tag,layout='quad',tail='fixed',order='serial'):
 dest=setup1(tag)
 lines=['''RWByteAddressBuffer s:register(u13);
groupshared uint4 quad[128];
float4 expand4(uint x){return float4(int4(x<<24,x<<16,x<<8,x)>>24);}
uint pack4(float4 a){uint4 v=asuint(int4(a))&255;return v.x|(v.y<<8)|(v.z<<16)|(v.w<<24);}
[numthreads(128,1,1)]
void main(uint3 g:SV_GroupID,uint lane:SV_GroupIndex){''']
 emit=lines.append
 if layout=='quad': emit('uint idx=lane>>2, pos=lane&3;')
 elif layout=='row':emit('uint idx=((lane>>1)&15)|((lane>>2)&16),pos=(lane&1)|((lane>>4)&2);')
 else:emit('uint idx=lane&31,pos=lane>>5;')
 emit('''uint x=g.x*32+2*(idx&15)+(pos&1),y=g.y*4+2*(idx>>4)+(pos>>1);
 uint base=y*30752+x*16;
 float v[16];''')
 def fetch(pre,addr):
    emit(f'uint4 u{pre}={addr};')
    for i in range(4):emit(f'float4 {pre}_{i}=expand4(u{pre}[{i}]);')
    return [f'{pre}_{i}[{j}]' for i in range(4) for j in range(4)]
 def layer(pre,X,n,w,b,scale,skip=None,taps=1,fold=False,offset=0):
    result=[]
    for ch in range(n):
        j=ch+offset
        bias=struct.unpack_from('<i',data,b+4*j)[0]
        a=len(X)//taps
        weights=[struct.unpack_from('<b',data,w+(k*(32 if offset or n==8 else n)+j)*a+l)[0] for k in range(taps) for l in range(a)]
        if fold:
            for i in range(a):
                for k in range(9):
                    if k!=4 and abs(weights[a*k+i])<=7:
                        weights[a*4+i]+=weights[a*k+i];weights[a*k+i]=0
        terms=[f'{x}*({v}.0)' for x,v in zip(X,weights) if v]
        expr=f'{bias}.0+'+'+'.join(terms)
        expr=f'({expr})/{scale}.0'
        if skip:expr+=f'+0.5*{skip[j]}'
        name=f'{pre}{ch}'
        emit(f'float {name}=clamp(round({expr}),{0 if pre=="h" else -128}.0,127.0);')
        result.append(name)
    return result
 X=sum([fetch(f'i{k}',f's.Load4(base+{(k//3)*30752+(k%3)*16})') for k in range(9)],[])
 for j in [0,1]:
    emit('[branch] if(x>0 && y>0){' if not j else '}else{')
    conv=layer('a',X,16,1152,3456,128,taps=9,fold=not j)
    for i,z in enumerate(conv):emit(f'v[{i}]={z};')
 emit('}')
 h=layer('h',[f'v[{i}]' for i in range(16)],32,3584,4096,512)
 r=layer('r',h,16,4224,4736,64,X[64:80])
 def packed(a):
    return ','.join('pack4(float4('+','.join(a[i:i+4])+'))' for i in range(0,len(a),4))
 emit(f'uint4 z=uint4({packed(r)});')
 emit('''s.Store4(33273664+base+30768,z);
 quad[pos*32+idx]=z;
 GroupMemoryBarrierWithGroupSync();
 uint q=lane&31, bank=lane>>5;
 uint addr=66547328+8342464*(bank>>1)+(g.y*2+(q>>4)+1)*15392+(g.x*16+(q&15)+1)*16+8*(bank&1);
 ''')
 A=sum([fetch(f'o{k}',f'quad[{32*k}+q]') for k in range(4)],[])
 for k in range(4):
    emit(f'[branch] if(bank=={k})'+'{')
    out=layer('u',A,8,4864,6912,64 if k<2 else 128,taps=4,offset=8*k)
    emit(f's.Store2(addr,uint2({packed(out)}));'+'}')
 emit('}')
 src=dest/'model1.hlsl';src.write_text('\n'.join(lines))
 subprocess.run([sdk/'dxc.exe','-O3','-T','cs_6_4','-E','main',src,'-Fo',dest/'p3d.bin'],check=True)
if __name__=='__main__':generate(*sys.argv[1:])
