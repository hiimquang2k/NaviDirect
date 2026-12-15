# SPDX-License-Identifier: GPL-2.0-or-later
# Pass 2 in HLSL. Weights become shader constants and channels stay in FP32
# between layers. Same scales, saturation and round-to-even as the driver shader,
# but small weights of the 3x3 layer are folded (gen2(dest,0) keeps them all).
from opt3 import *
def gen2(dest,cut=7):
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
 def layer(pre,inputs,outputs,woff,boff,divisors,res=None,taps=1,relu=False):
    result=[]
    a=len(inputs)//taps
    for out in range(outputs):
        bias=struct.unpack_from('<i',data,boff+4*out)[0]
        weights=[struct.unpack_from('<b',data,woff+(k*outputs+out)*a+j)[0] for k in range(taps) for j in range(a)]
        # Approximate: fold small off-centre weights into the centre tap, as in passes 1 and 3.
        if cut and taps==9:
            for j in range(a):
                for k in range(taps):
                    if k!=4 and abs(weights[a*k+j])<=cut:
                        weights[a*4+j]+=weights[a*k+j]
                        weights[a*k+j]=0
        terms=[f'{x}*({w}.0)' for x,w in zip(inputs,weights) if w]
        expr=f'({"+".join([f"{bias}.0"]+terms)})/{divisors[out]}.0'
        if res:expr+=f'+0.5*{res[out]}'
        emit(f'float {pre}{out}=clamp(round({expr}),{0 if relu else -128}.0,127.0);')
        result.append(f'{pre}{out}')
    return result
 features=sum([fetch(f'i{k}',f'base+66547328+{(k//3)*15392+(k%3)*16}') for k in range(9)],[])
 extra=fetch('e','base+15408+74889792')
 conv=layer('c',features,16,7040,9344,[256]*16,taps=9)
 hidden=layer('h',conv+extra,64,9472,11520,[256]*64,relu=True)
 o=layer('b',hidden,32,11776,13824,[64]*16+[128]*16,res=features[64:80]+extra)
 for k in range(2):
    packed=','.join('pack(float4('+','.join(o[j:j+4])+'))' for j in range(16*k,16*k+16,4))
    emit(f's.Store4(base+{15408+k*8342464},uint4({packed}));')
 emit('}')
 src=dest/'model2.hlsl'
 src.write_text('\n'.join(lines))
 subprocess.run([sdk/'dxc.exe','-O3','-T','cs_6_4','-E','main',src,'-Fo',dest/'p6.bin'],check=True)
if __name__=='__main__':gen2(P('one/split'))
