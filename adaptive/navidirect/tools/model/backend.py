# SPDX-License-Identifier: GPL-2.0-or-later
import collections, re, struct
mode="float"
cut=0
variant="exact"
pattern=re.compile(r'^  (%[\w.]+) = call i32 @dx\.op\.dot4AddPacked\.i32\(i32 163, i32 ([^,]+), i32 ([^,]+), i32 ([^)]+)\).*$' , re.M)
dot='@dx.op.dot2AddHalf.f32'
def hf(x):
    return '0xH'+struct.pack('>e',x).hex().upper()
def rewrite(ir):
    threshold={'front':6 if 'pass1()' in ir else 0,'tail':5 if 'postpass' in ir else 0}.get(variant,cut)
    # Single-consumer accumulator chains stay in registers across all taps.
    uses=collections.Counter(re.findall(r'%[\w.]+',ir))
    carry={acc for _,acc,_,_ in pattern.findall(ir) if uses[acc]==2}
    folds={}
    if variant=='dc':
        chains={}
        for dst,prev,a,b in pattern.findall(ir):
            chain=chains.pop(prev,[])
            chain.append((dst,b))
            chains[dst]=chain
        for chain in chains.values():
            if len(chain)!=36 or any(b.startswith('%') for _,b in chain): continue
            # Fold small off-centre taps into the centre for each of 16 input channels.
            for ch in range(16):
                ix=ch//4
                lane=ch%4
                taps=[(((int(b)>>(8*lane))&255)^128)-128 for dst,b in chain[ix::4]]
                orig=sum(taps)
                for j in range(9):
                    if j!=4 and abs(taps[j])<=7:
                        taps[4]+=taps[j]
                        taps[j]=0
                assert sum(taps)==orig
                for j,x in enumerate(taps): folds[chain[ix+4*j][0],lane]=f'{x:.6e}'
    states={}
    cache={}
    seq=0
    lines=[]
    def emit(expr,target=None):
        nonlocal seq
        seq+=1
        var=target or '%navi.'+str(seq)
        lines.append('  '+var+' = '+expr)
        return var
    def unpack(x,i,scale):
        if not x.startswith('%'):
            z=(((int(x)>>(i*8))&255)^128)-128
            if abs(z)<=threshold:z=0
            return hf(z*scale) if mode!='float' else f'{z:.6e}'
        key=x,i,scale
        if key in cache:return cache[key]
        if i!=3:x=emit(f'shl i32 {x}, {24-8*i}')
        x=emit(f'ashr i32 {x}, 24')
        ty='float' if mode=='float' else 'half'
        x=emit(f'sitofp i32 {x} to {ty}')
        if scale!=1:x=emit(f'fmul fast half {x}, {hf(scale)}')
        cache[key]=x
        return x
    for line in ir.splitlines():
        if '<label>:' in line:cache.clear()
        m=pattern.match(line)
        if not m:
            if line.startswith('declare i32 @dx.op.dot4AddPacked'):
                if variant=='fused' and 'declare float @dx.op.tertiary.f32' not in ir:lines.append('declare float @dx.op.tertiary.f32(i32, float, float, float) #0')
                if mode=='pair':lines.append(f'declare float {dot}(i32, float, half, half, half, half) #0')
            else:lines.append(line)
            continue
        dst,prev,a,b=m.groups()
        bias,acc=states.pop(prev,(prev,hf(0) if mode=='half' else '0.000000e+00'))
        # Symmetric worst case: 144 products x 128^2 / 64 = 36864.
        # Keep integer bias out of FP16 and scale only one operand.
        A=[unpack(a,i,1) for i in range(4)]
        B=[unpack(b,i,1/64 if mode=='half' else 1) for i in range(4)]
        if folds:B=[folds.get((dst,i),v) for i,v in enumerate(B)]
        mid=dst in carry
        if mode=='pair':
            for i in (0,2):
                acc=emit(f'call float {dot}(i32 162, float {acc}, half {A[i]}, half {A[i+1]}, half {B[i]}, half {B[i+1]})',dst if mid and i==2 else None)
        else:
            ty='half' if mode=='half' else 'float'
            for i in range(4):
                if variant=='fused':
                    acc=emit(f'call float @dx.op.tertiary.f32(i32 46, float {A[i]}, float {B[i]}, float {acc})',dst if mid and i==3 else None)
                    continue
                if B[i]=='0.000000e+00':
                    if mid and i==3:acc=emit(f'fadd float {acc}, 0.000000e+00',dst)
                    continue
                p=emit(f'fmul fast {ty} {A[i]}, {B[i]}')
                acc=emit(f'fadd fast {ty} {acc}, {p}',dst if mid and i==3 else None)
        if mid:states[dst]=(bias,acc)
        else:
            if mode=='half':
                acc=emit(f'fpext half {acc} to float')
                acc=emit(f'fmul float {acc}, 6.400000e+01')
            acc=emit(f'fptosi float {acc} to i32')
            emit(f'add i32 {acc}, {bias}',dst)
    assert not states
    s='\n'.join(lines)+'\n'
    if mode!='float':s=s.replace('i64 8388624, i32 4','i64 8388656, i32 4')
    return s
