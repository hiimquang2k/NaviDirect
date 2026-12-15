# SPDX-License-Identifier: GPL-2.0-or-later
# Final pass, two exact rewrites of post.ll, run after finalize.py.
#  sums(): add the inputs that share a weight size before multiplying, in the dense layers and output heads.
#          The 3x3 layer keeps its form, which was faster on the RX 5700 XT. All sums are whole numbers FP32 holds exactly.
#  taps(): each output pixel converts a 3x3 window of the input. The four windows of a 2x2 block fit in one 4x4 window,
#          so fetch and convert 16 samples instead of 36 and select. Method from postpass_sharetaps.py in
#          zgauthier2000/fsr4-shader-performance-overrides.
import re,subprocess
from collections import Counter,OrderedDict
from pathlib import Path as P
V=re.compile(r'%[\w.]+')
CONV='v45' # block of the 3x3 layer away from the border
def name(l):
 m=re.match(r'(%[\w.]+) = (.*)',l);return (m[1],m[2]) if m else (None,l)
def load(s):
 # Named values, so lines can be added and removed freely.
 a=s.index('define void');b=s.index('\n}\n',a);L=s[a:b].split('\n');out=[]
 for l in L[1:]:
  m=re.match(r'; <label>:(\d+)',l)
  if m:out.append(f'v{m[1]}:');continue
  l=re.sub(r'\s+;.*$','',l).strip()
  if l:out.append(re.sub(r'(?<![\w.])%(\d+)\b',r'%v\1',l))
 return s[:a]+L[0],out,s[b:]
def dce(L):
 d={name(l)[0]:i for i,l in enumerate(L) if name(l)[0]};live=set()
 todo=[i for i,l in enumerate(L) if not name(l)[0]]
 while todo:
  i=todo.pop()
  if i in live:continue
  live.add(i);todo+=[d[t] for t in V.findall(name(L[i])[1]) if t in d]
 return [l for i,l in enumerate(L) if i in live]
num=lambda x:re.fullmatch(r'-?\d+\.\d+e[+-]\d+',x)
def sums(L):
 d={};blk={};user={};cur='entry'
 for l in L:
  if l.endswith(':'):cur=l[:-1]
  n,r=name(l)
  if n:d[n]=r;blk[n]=cur
  for t in V.findall(r):user.setdefault(t,[]).append((n,r))
 A=re.compile(r'fadd (?:fast )?float ([^,]+), (\S+)$');M=re.compile(r'fmul (?:fast )?float ([^,]+), (\S+)$')
 def inner(n):
  u=user.get(n,[]);return len(u)==1 and u[0][0] and A.match(u[0][1]) and blk[u[0][0]]==blk[n]
 def whole(x): # known to hold a whole number: an integer conversion, or a rounded value after clamping
  r=d.get(x,'')
  if r.startswith('sitofp'):return True
  m=re.match(r'call float @dx\.op\.(unary|binary)\.f32\(i32 (\d+), float ([^,)]+)',r)
  if m and m[1]=='unary':return m[2]=='26'
  return bool(m and m[2] in('35','36') and whole(m[3]))
 root={}
 for n,r in d.items():
  if not A.match(r) or inner(n) or blk[n]==CONV:continue
  bias=0.;T=[];ok=True;st=[n]
  while st and ok:
   x=st.pop()
   if num(x):bias+=float(x);continue
   r=d.get(x,'')
   if A.match(r) and (x==n or inner(x)):
    m=A.match(r);st+=[m[2],m[1]];continue
   m=M.match(r)
   if m and num(m[2]) and float(m[2]).is_integer():T.append((m[1],float(m[2])))
   elif whole(x):T.append((x,1.))
   else:ok=False
  if ok and len(T)>=12 and all(whole(x) for x,w in T) and bias.is_integer():root[n]=(bias,T)
 assert len(root)==224
 R=[];seq=0
 def new(t):
  nonlocal seq;seq+=1;R.append(f'%q{seq} = {t}');return f'%q{seq}'
 for l in L:
  n,r=name(l)
  if n not in root:R.append(l);continue
  bias,T=root[n];G=OrderedDict()
  for x,w in T:G.setdefault(abs(w),[]).append((x,w))
  acc=f'{bias:.6e}';assert float(acc)==bias
  for k,g in G.items():
   e,w0=g[0]
   for x,w in g[1:]:e=new(f'{"fadd" if (w>0)==(w0>0) else "fsub"} fast float {e}, {x}')
   if w0!=1:e=new(f'fmul fast float {e}, {w0:.6e}')
   acc=new(f'fadd fast float {acc}, {e}')
  R[-1]=f'{n} = '+name(R[-1])[1]
 return R
COLOR='textureLoad.f32(i32 66, %dx.types.Handle %v7,'
def taps(L):
 d={name(l)[0]:(i,name(l)[1]) for i,l in enumerate(L) if name(l)[0]}
 loads=[name(l)[0] for l in L if COLOR in l];assert len(loads)==36
 use={}
 for l in L:
  n,r=name(l)
  for t in V.findall(r):use.setdefault(t,[]).append((n,r))
 def chain(v): # the converted red, green and blue of one sample
  out=[]
  for c in range(3):
   e=[n for n,r in use[v] if r==f'extractvalue %dx.types.ResRet.f32 {v}, {c}'];assert len(e)==1;x=e[0]
   for pat in (r'fmul fast float {}, %v2646$',r'fadd fast float {}, 1\.0+e\+00$',r'call float @dx\.op\.unary\.f32\(i32 23, float {}\)$',r'fmul fast float {}, 0x3FB4D50600000000$',r'call float @dx\.op\.binary\.f32\(i32 35, float {}, float 0\.0+e\+00\)$'):
    u=use[x];assert len(u)==1 and re.match(pat.format(re.escape(x)),u[0][1]),(x,u);x=u[0][0]
   out.append(x)
  return out
 xy=[re.search(r'i32 0, i32 (%\w+), i32 (%\w+), i32 undef',d[v][1]).groups() for v in loads]
 cols=[[xy[9*p+a][0] for a in range(3)] for p in range(4)];rows=[[xy[9*p+3*b][1] for b in range(3)] for p in range(4)]
 for p in range(4):assert xy[9*p:9*p+9]==[(x,y) for y in rows[p] for x in cols[p]]
 assert cols[0]==cols[2] and cols[1]==cols[3] and rows[0]==rows[1] and rows[2]==rows[3]
 old=[chain(v) for v in loads]
 def centre(v): # min(max(centre,0),limit) -> centre, limit
  m=re.match(r'call i32 @dx\.op\.binary\.i32\(i32 38, i32 (%\w+), i32 (%\w+)\)',d[v][1]);k=re.match(r'call i32 @dx\.op\.binary\.i32\(i32 37, i32 (%\w+), i32 0\)',d[m[1]][1]);return k[1],m[2]
 cx0,lx=centre(cols[0][1]);cx1,_=centre(cols[1][1]);cy0,ly=centre(rows[0][1]);cy1,_=centre(rows[2][1])
 at=d[old[8][2]][0]+1 # after pixel 0's last converted sample
 N=[];seq=0;copied={}
 def new(t):
  nonlocal seq;seq+=1;N.append(f'%t{seq} = {t}');return f'%t{seq}'
 def copy(v): # bring a pure calculation forward
  if v not in d or d[v][0]<at:return v
  if v not in copied:
   r=d[v][1];assert re.match(r'(fadd|fmul|fsub|uitofp|fptosi|or|add|extractvalue|call float @dx\.op\.unary)',r),r
   copied[v]=new(V.sub(lambda m:copy(m[0]),r))
  return copied[v]
 # The upscale ratio is above 1, so the next pixel's window is the same or one sample further.
 dx=new(f'icmp ne i32 {copy(cx1)}, {cx0}');dy=new(f'icmp ne i32 {copy(cy1)}, {cy0}')
 def edge(c,l):
  a=new(f'add i32 {c}, 2');a=new(f'call i32 @dx.op.binary.i32(i32 37, i32 {a}, i32 0)');return new(f'call i32 @dx.op.binary.i32(i32 38, i32 {a}, i32 {l})')
 X=cols[0]+[edge(cx0,lx)];Y=rows[0]+[edge(cy0,ly)];C={}
 for j in range(4):
  for i in range(4):
   if i<3 and j<3:C[i,j]=old[3*j+i];continue
   v=new(V.sub(lambda m:{xy[0][0]:X[i],xy[0][1]:Y[j]}.get(m[0],m[0]),d[loads[0]][1]));q=[]
   for c in range(3):
    x=new(f'extractvalue %dx.types.ResRet.f32 {v}, {c}');x=new(f'fmul fast float {x}, %v2646');x=new(f'fadd fast float {x}, 1.000000e+00')
    x=new(f'call float @dx.op.unary.f32(i32 23, float {x})');x=new(f'fmul fast float {x}, 0x3FB4D50600000000');q.append(new(f'call float @dx.op.binary.f32(i32 35, float {x}, float 0.000000e+00)'))
   C[i,j]=q
 sel=lambda c,a,b:[new(f'select i1 {c}, float {x}, float {y}') for x,y in zip(a,b)]
 T={(i,j):sel(dx,C[i+1,j],C[i,j]) for j in range(4) for i in range(3)};sub={}
 for j in range(3):
  for i in range(3):
   for p,v in ((1,T[i,j]),(2,sel(dy,C[i,j+1],C[i,j])),(3,sel(dy,T[i,j+1],T[i,j]))):
    for c in range(3):sub[old[9*p+3*j+i][c]]=v[c]
 return L[:at]+N+[l if name(l)[0] in sub else V.sub(lambda m:sub.get(m[0],m[0]),l) for l in L[at:]]
if __name__=='__main__':
 head,L,tail=load(P('post.ll').read_text())
 L=dce(taps(sums(L)));assert sum(COLOR in l for l in L)==16
 P('post-fast.ll').write_bytes((head+'\n'+'\n'.join(l if l.endswith(':') else '  '+l for l in L)+tail).encode())
 subprocess.run(['../asm.exe','-','post-fast.ll','one/split/p10d.bin'],check=True)
