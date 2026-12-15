# SPDX-License-Identifier: GPL-2.0-or-later
from pathlib import Path as P
import struct,subprocess,shutil,sys,hashlib
sdk=P(r'C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64')
data=P('weights.bin').read_bytes()
def setup(name):
 f=P('tune')/name
 f.mkdir(parents=True,exist_ok=True)
 for n in ['weights.bin','p3d.bin','p10d.bin']+[f'p{i}.bin' for i in range(11)]:shutil.copyfile(n,f/n)
 return f
def gen(dest,cut=0):
 lines=['''RWByteAddressBuffer s:register(u13);
cbuffer sizes:register(b0){uint4 dims[9];}
float4 bytes4(uint v){return float4(int4(v<<24,v<<16,v<<8,v)>>24);}
uint pack(float4 a){uint4 m=asuint(int4(a))&255;return m.x | (m.y<<8) | (m.z<<16) | (m.w<<24);}
[numthreads(64,1,1)]
void main(uint3 t:SV_DispatchThreadID){
 if(any(t.xy>=dims[4].xy))return;
 uint base=t.y*15392+t.x*16;
''']
 emit=lines.append
 def fetch(prefix,addr):
    emit(f'uint4 u{prefix}=s.Load4({addr});')
    for i in range(4):emit(f'float4 {prefix}_{i}=bytes4(u{prefix}[{i}]);')
    return [f'{prefix}_{i}[{j}]' for i in range(4) for j in range(4)]
 def layer(pre,inputs,outputs,woff,boff,divisor,res=None,taps=1,relu=False):
    result=[]
    for out in range(outputs):
        bias=struct.unpack_from('<i',data,boff+4*out)[0]
        a=len(inputs)//taps
        weights=[struct.unpack_from('<b',data,woff+(k*outputs+out)*a+j)[0] for k in range(taps) for j in range(a)]
        if cut and taps==9:
            for j in range(a):
                for k in range(taps):
                    if k!=4 and abs(weights[a*k+j])<=cut:
                        weights[a*4+j]+=weights[a*k+j]
                        weights[a*k+j]=0
        terms=[f'{x}*({w}.0)' for x,w in zip(inputs,weights) if w]
        expr=f'{bias}.0+'+'+'.join(terms)
        expr=f'({expr})/{divisor}.0'
        if res:expr+=f'+({res[out]})'
        var=pre+str(out)
        emit(f'float {var}=clamp(round({expr}),{0 if relu else -128}.0,127.0);')
        result.append(var)
    return result
 features=sum([fetch(f'i{k}',f'base+{(k//3)*15392+(k%3)*16}') for k in range(9)],[])
 extra=fetch('e','base+15408+8342464')
 conv=layer('c',features,16,13952,16256,256,taps=9)
 hidden=layer('h',conv+extra,64,16384,18432,128,relu=True)
 residual=features[64:80]+[v+'*2.0' for v in extra]
 bottleneck=layer('b',hidden,32,18688,20736,64,res=residual)
 for k in range(4):
    addr=f'(t.y*2+{1+k//2})*30752+(t.x*2+{1+k%2})*16'
    skip=fetch(f'skip{k}',addr+'+33273664')
    o=layer(f'z{k}_',bottleneck,16,20864+k*512,22912,256,res=skip)
    packed=','.join('pack(float4('+','.join(o[j:j+4])+'))' for j in range(0,16,4))
    emit(f's.Store4({addr}+66547328,uint4({packed}));')
 emit('}')
 src=dest/'model3.hlsl'
 src.write_text('\n'.join(lines))
 subprocess.run([sdk/'dxc.exe','-O3','-T','cs_6_4','-E','main',src,'-Fo',dest/'p8.bin'],check=True)
if __name__=='__main__':gen(setup(sys.argv[1]),int(sys.argv[2]))
