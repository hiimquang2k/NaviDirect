# SPDX-License-Identifier: GPL-2.0-or-later
# Prepass: one thread per 2x2 output block instead of one per pixel, with the same result.
#  - The driver shader's four quad lanes run inside one thread, so quad reads become plain values.
#  - The four 2x2 colour windows fit in one 3x3 window: convert 9 samples instead of 16. The four 3x3 depth windows
#    fit in one 4x4 window: 16 loads instead of 36. Sharing samples follows postpass_sharetaps.py in
#    zgauthier2000/fsr4-shader-performance-overrides.
#  - Branches become selects and the four pixels advance together, so their reads are requested together. The history
#    samples are still taken pixel by pixel, which needs fewer registers and was faster on the RX 5700 XT.
import re,sys
from post import V,name,dce,load
def rename(l,p,shared):
 return V.sub(lambda m:m[0] if m[0].startswith('%dx') or m[0] in shared else f'{m[0]}_{p}',l)
def straight(body,once,shared):
 B={'v33':[]};c='v33'
 for l in body:
  if l.endswith(':'):c=l[:-1];B[c]=[]
  else:B[c].append(l)
 assert list(B)==['v33','v303','v307','v315','v326','v350','v356','v360','v362','v553','v611']
 ends={'v33':'br i1 %v302, label %v315, label %v303','v303':'br i1 %v306, label %v315, label %v307','v315':'br i1 %v325, label %v326, label %v611','v326':'br i1 %v349, label %v360, label %v350','v350':'br i1 %v355, label %v356, label %v360','v360':'br i1 %v361, label %v362, label %v553'}
 for b,e in ends.items():assert B[b][-1]==e
 B['v315'][:0]=['%x302 = xor i1 %v302, true','%x306 = xor i1 %v306, true','%x307 = and i1 %x302, %x306']
 B['v360'][:0]=['%x349 = xor i1 %v349, true','%x356 = and i1 %x349, %v355']
 pick={'v315':('%x307','v307'),'v360':('%x356','v356'),'v553':('%v361','v362'),'v611':('%v325','v553')} # condition, block taken
 R=[]
 for b,L in B.items():
  T=[]
  for l in L:
   if l.startswith('br '):continue
   m=re.match(r'(%v\d+) = phi (\w+) (.*)',l)
   if m:
    c,taken=pick[b];W={y:x for x,y in re.findall(r'\[ (\S+), %(\w+) \]',m[3])};yes=W.pop(taken);no=set(W.values());assert len(no)==1
    l=f'{m[1]} = select i1 {c}, {m[2]} {yes}, {m[2]} {no.pop()}'
   T.append(l)
  def one(l,p):
   if name(l)[0] in once:
    if p==0:R.append(l)
   else:R.append(rename(l,p,shared))
  if b=='v362':[one(l,p) for p in range(4) for l in T]
  else:[one(l,p) for l in T for p in range(4)]
 return R
def block(L):
 ix=lambda t:next(i for i,l in enumerate(L) if l.startswith(t))
 i=ix('v33:');n=ix('%v664 = ');head=L[:i+1];body=L[i+1:n];tail=L[n:];assert tail[-3:]==['br label %v1453','v1453:','ret void']
 k=next(i for i,l in enumerate(head) if l.startswith('%v14 = ')) # thread t stands for lanes 4t to 4t+3
 head[k:k+1]=['%b14 = call i32 @dx.op.threadIdInGroup.i32(i32 95, i32 0)','%v14 = shl i32 %b14, 2']
 prev=[l for l in body if re.match(r'%v(579|580|581|582) = ',l)];assert len(prev)==4 and body[4].startswith('%v38 = ')
 body=[l for l in body if l not in prev];body[5:5]=prev # read the previous exposure once, next to the current one
 shared={name(l)[0] for l in head if name(l)[0]}-{'%v19','%v20','%v21','%v24','%v25','%v26'};once=set()
 for l in body[:next(i for i,l in enumerate(body) if l.startswith('br '))]:
  n,r=name(l)
  if n and all(t in shared or t.startswith('%dx') for t in V.findall(r)):shared.add(n);once.add(n)
 R=list(head)
 for p in range(4):R+=[f'%v19_{p} = add i32 0, {p&1}',f'%v20_{p} = add i32 0, {p>>1}',f'%v25_{p} = or i32 %v25, {p&1}',f'%v26_{p} = or i32 %v26, {p>>1}']
 R+=straight(body,once,shared)
 i=next(i for i,l in enumerate(tail) if l.startswith('%v1257 = '));assert tail[i+3]=='v1259:';del tail[i:i+4] # only lane 0 stored
 alias={};sums=set()
 def res(t):
  while t in alias:t=alias[t]
  return t
 for l in tail[:-2]:
  n,r=name(l);q=re.match(r'call float @dx\.op\.quadOp\.f32\(i32 123, float (%\w+), i8 ([01])\)',r)
  if q:
   for p in range(4):alias[f'{n}_{p}']=f'{q[1]}_{p^(1 if q[2]=="0" else 2)}'
   sums.add(n);continue
  for p in range(4):
   if p and l.startswith(('call void','br ')):continue
   t='br label %v1453' if l.startswith('br ') else rename(l,p,shared)
   if any(a in sums for a in V.findall(r)):assert r.startswith('fadd fast');t=t.replace('fadd fast','fadd') # keep the order of the quad sums
   R.append(V.sub(lambda m:res(m[0]),t))
 return R+tail[-2:]
def colour(R):
 N=[];at=next(i for i,l in enumerate(R) if l.startswith('%v151_0 = '))+1
 d={name(l)[0]:(i,name(l)[1]) for i,l in enumerate(R) if name(l)[0]};done={}
 def new(t):N.append(f'%c{len(N)} = {t}');return f'%c{len(N)-1}'
 def copy(v): # bring a pure calculation forward
  if v not in d or d[v][0]<at:return v
  if v not in done:
   r=d[v][1];assert re.match(r'(fadd|fmul|fsub|uitofp|fptosi|or|add|extractvalue|call float @dx\.op\.unary)',r),r
   done[v]=new(V.sub(lambda m:m[0] if m[0].startswith('%dx') else copy(m[0]),r))
  return done[v]
 S=[(88,89,90),(109,110,111),(130,131,132),(149,150,151)] # converted samples of a pixel: x0y0 x1y0 x0y1 x1y1
 old=lambda p,i:[f'%v{v}_{p}' for v in S[i]]
 # The upscale ratio is above 1, so the next pixel's window is the same or one sample further.
 dx=new(f'icmp ne i32 {copy("%v58_1")}, %v58_0');dy=new(f'icmp ne i32 {copy("%v59_2")}, %v59_0')
 def edge(c,l):
  a=new(f'add i32 {c}, 2');a=new(f'call i32 @dx.op.binary.i32(i32 37, i32 {a}, i32 0)');return new(f'call i32 @dx.op.binary.i32(i32 38, i32 {a}, i32 {l})')
 X=['%v69_0','%v92_0',edge('%v58_0','%v63')];Y=['%v70_0','%v113_0',edge('%v59_0','%v66')];C={(i&1,i>>1):old(0,i) for i in range(4)}
 for j in range(3):
  for i in range(3):
   if (i,j) in C:continue
   v=new(d['%v71_0'][1].replace('%v69_0',X[i]).replace('%v70_0',Y[j]));q=[]
   for c in range(3):
    x=new(f'extractvalue %dx.types.ResRet.f32 {v}, {c}');x=new(f'fmul fast float {x}, %v75');x=new(f'fadd fast float {x}, 1.000000e+00')
    x=new(f'call float @dx.op.unary.f32(i32 23, float {x})');x=new(f'fmul fast float {x}, 0x3FB4D50600000000');q.append(new(f'call float @dx.op.binary.f32(i32 35, float {x}, float 0.000000e+00)'))
   C[i,j]=q
 sel=lambda c,a,b:[new(f'select i1 {c}, float {x}, float {y}') for x,y in zip(a,b)]
 T={(i,j):sel(dx,C[i+1,j],C[i,j]) for j in range(3) for i in range(2)};sub={}
 for j in range(2):
  for i in range(2):
   for p,v in ((1,T[i,j]),(2,sel(dy,C[i,j+1],C[i,j])),(3,sel(dy,T[i,j+1],T[i,j]))):sub.update(zip(old(p,2*j+i),v))
 return R[:at]+N+[l if name(l)[0] in sub else V.sub(lambda m:sub.get(m[0],m[0]),l) for l in R[at:]]
def depth(R):
 W={(0,0):223,(-1,-1):235,(-1,0):240,(-1,1):251,(0,-1):258,(0,1):263,(1,-1):275,(1,0):280,(1,1):286} # offset -> load
 X={-1:233,0:221,1:274};Y={-1:234,0:222,1:250};d={name(l)[0]:name(l)[1] for l in R if name(l)[0]}
 for (a,b),v in W.items():
  for p in range(4):assert f'%v6, i32 0, i32 %v{X[a]}_{p}, i32 %v{Y[b]}_{p}, ' in d[f'%v{v}_{p}']
 sub={};seen={}
 for p in range(4):
  K=[(('x',a+(p&1)),v) for a,v in X.items()]+[(('y',b+(p>>1)),v) for b,v in Y.items()]+[((a+(p&1),b+(p>>1)),v) for (a,b),v in W.items()]
  for k,v in K:
   t=f'%v{v}_{p}'
   if k in seen:sub[t]=seen[k]
   else:seen[k]=t
 assert len(seen)==24
 return [l if name(l)[0] in sub else V.sub(lambda m:sub.get(m[0],m[0]),l) for l in R]
def order(R): # straight-line code: move a value up when a shared result needs it earlier
 i=R.index('v33:')+1;j=R.index('br label %v1453',i);d={name(l)[0]:l for l in R[i:j] if name(l)[0]};done=set();out=[];sys.setrecursionlimit(20000)
 def put(l):
  n,r=name(l)
  if n in done:return
  for t in V.findall(r):
   if t in d and t not in done:put(d[t])
  if n:done.add(n)
  out.append(l)
 for l in R[i:j]:put(l)
 return R[:i]+out+R[j:]
def prepass(s):
 a,L,b=load(s);L=order(dce(depth(colour(block(L)))))
 assert sum('textureLoad.f32(i32 66, %dx.types.Handle %v5,' in l for l in L)==9 and sum('textureLoad.f32(i32 66, %dx.types.Handle %v6,' in l for l in L)==16
 for x,y in (('!24 = !{i32 256, i32 1, i32 1}','!24 = !{i32 64, i32 1, i32 1}'),('i64 8912944','i64 8388656')):assert b.count(x)==1;b=b.replace(x,y) # group size, no wave operations
 b=re.sub(r'(; Function Attrs:[^\n]*\n)?declare float @dx\.op\.quadOp[^\n]*\n','',b)
 return a+'\n'+'\n'.join(l if l.endswith(':') else '  '+l for l in L)+b
