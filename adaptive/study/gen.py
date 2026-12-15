# SPDX-License-Identifier: GPL-2.0-or-later
# Build the upscaler with any weights in the four 3x3 layers (16 outputs, 9 positions, 16 inputs). CPU study only.
import os,re,struct,shutil,subprocess,sys
from pathlib import Path as P
import numpy as np
HERE=P(__file__).resolve().parent;NEXT=HERE.parent;REPO=NEXT/'repo-check4';M=REPO/'tools/model' # model scripts and what build.py made from the SDK shaders
asm=str(REPO/'tools/asm.exe');sdk=P(r'C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64')
data=(M/'weights.bin').read_bytes()
sys.path.insert(0,str(M))
OFF={'p1':1152,'p2':7040,'p3':13952}
pat=re.compile(r'^  (%[\w.]+) = call i32 @dx\.op\.dot4AddPacked\.i32\(i32 163, i32 ([^,]+), i32 ([^,]+), i32 ([^)]+)\).*$',re.M)
def chains():
 c={}
 for dst,prev,a,b in pat.findall((M/'p10.ll').read_text()):
  x=c.pop(prev,[]) if prev in c else [];x=x+[(dst,prev,a,b)];c[dst]=x
 return [x for x in c.values() if len(x)==36 and not any(b.startswith('%') for *_,b in x)]
def original():
 W={k:np.frombuffer(data,np.int8,16*9*16,o).reshape(9,16,16).transpose(1,0,2).astype(int) for k,o in OFF.items()}
 C=chains();assert len(C)==16
 W['post']=np.array([[[(((int(x[4*k+i//4][3])>>(8*(i%4)))&255)^128)-128 for i in range(16)] for k in range(9)] for x in C]);return W
def fold(W,cut=7):
 W=W.copy()
 for k in range(9):
  if k!=4:m=abs(W[:,k])<=cut;W[:,4]+=W[:,k]*m;W[:,k][m]=0
 return W
def lit(x): # exact text for a float constant
 x=float(np.float32(x))
 return f'{x:.6e}' if x==int(x) and abs(x)<1e6 else '0x'+struct.pack('>d',x).hex().upper()
def dxc(src,out):subprocess.run([str(sdk/'dxc.exe'),'-O3','-T','cs_6_4','-E','main',str(src),'-Fo',str(out)],check=True)
def build(tag,W,B=None):
 """W: layer -> weights; layers left out stay original. B: layer -> 16 values added to the sum (before the division)."""
 d=HERE/('v-'+tag);d.mkdir(exist_ok=True);old=os.getcwd();os.chdir(M);o=original();B=B or {}
 w={k:np.asarray(W.get(k,o[k])) for k in o};b={k:np.asarray(B.get(k,np.zeros(16))) for k in o};fm=lambda v:repr(float(v))
 try:
  g={'WW':w,'BB':b}
  # passes 2 and 3
  for f,k,out in (('opt2.py','p2','p6.bin'),('opt3.py','p3','p8.bin')):
   s=(M/f).read_text().split("if __name__")[0].replace('from opt3 import *','from pathlib import Path as P\nimport struct,subprocess\nsdk=P(r"%s")\ndata=P("weights.bin").read_bytes()'%sdk)
   h="        terms=[f'{x}*({w}.0)' for x,w in zip(inputs,weights) if w]\n";assert s.count(h)==1
   s=s.replace(h,f"        if taps==9:weights=[float(v) for v in WW['{k}'][out].ravel()];bias=float(bias)+float(BB['{k}'][out])\n        terms=[f'{{x}}*({{float(w)}})' for x,w in zip(inputs,weights) if w]\n").replace('{bias}.0','{float(bias)}')
   n=dict(g);exec(s,n);(n['gen2'] if k=='p2' else n['gen'])(d,0)
  # pass 1: inside and border; the border keeps the original weights, as in the release
  for border in (True,False):
   s=(M/'opt1.py').read_text().split("if __name__")[0].replace('from opt3 import *','').replace("dest=setup1(tag)","dest=DEST")
   if border:s=s.replace('lane:SV_GroupIndex){','lane:SV_GroupIndex){if(g.x && g.y)return;')
   else:s=s.replace("for j in [0,1]:","for j in [0]:").replace("[branch] if(x>0 && y>0){","{").replace('lane:SV_GroupIndex){','lane:SV_GroupIndex){g.xy+=1;')
   h="        terms=[f'{x}*({v}.0)' for x,v in zip(X,weights) if v]\n";assert s.count(h)==1
   s=s.replace(h,"        if fold:weights=[float(v) for v in WW['p1'][ch].ravel()];bias=float(bias)+float(BB['p1'][ch])\n        terms=[f'{x}*({float(v)})' for x,v in zip(X,weights) if v]\n").replace('{bias}.0','{float(bias)}')
   n=dict(g,DEST=d,data=data,sdk=sdk);exec(s,n);n['generate']('x')
   if border:shutil.copyfile(d/'p3d.bin',d/'p11.bin')
  # final pass
  src=(M/'rounded.py').read_text();a=src.index('    s=P(');e=src.index("    scope={'mapped'");body='def f():\n'+src[a:e]+'    return s,src,mapped\n'
  ns={'P':P};exec(body,ns);ir,code,mapped=ns['f']()
  F={};C=chains()
  for j,x in enumerate(C):
   for q,(dst,*_) in enumerate(x):
    for i in range(4):F[dst,i]=lit(w['post'][j][q//4][4*(q%4)+i])
  h="    states={}\n";assert code.count(h)==1
  i0=code.index("    if variant=='dc':\n");code=code[:i0]+"    folds=dict(FOLDS)\n"+code[code.index(h):]
  code=code.replace("B=[folds.get((dst,i),v) for i,v in enumerate(B)]","B=[folds.get((dst,i),v) for i,v in enumerate(B)]")
  sc={'mapped':mapped,'FOLDS':F};exec(compile(code,'b','exec'),sc);sc['variant']='dc'
  for j,x in enumerate(C): # extra bias, whole numbers
   v=int(round(float(b['post'][j])))
   if v:
    dst,prev,a1,b1=x[0];old_=f'  {dst} = call i32 @dx.op.dot4AddPacked.i32(i32 163, i32 {prev}, ';assert ir.count(old_)==1 and re.fullmatch(r'-?\d+',prev),prev
    ir=ir.replace(old_,old_.replace(f'i32 {prev}, ',f'i32 {int(prev)+v}, '))
  ir=sc['rewrite'](ir).replace('!2 = !{i32 1, i32 9}','!2 = !{i32 1, i32 8}')
  sums={q:(p,int(v)) for _,p,q,v in re.findall(r'  (%navi\.\d+) = fptosi float (%navi\.\d+) to i32\n  (%\d+) = add i32 \1, (-?\d+)',ir)}
  ir=re.sub(r'sitofp i32 (%\d+) to float',lambda m:f'fadd fast float {sums[m[1]][0]}, {sums[m[1]][1]:.6e}' if m[1] in sums else m[0],ir)
  ir=ir.replace('icmp eq i32 %2512, 0','icmp eq i32 0, 0').replace('!20 = !{i32 256,','!20 = !{i32 64,').replace('%25 = shl i32 %10, 4','%25 = shl i32 %10, 2')
  (d/'post.ll').write_bytes(ir.encode());subprocess.run([asm,'-',str(d/'post.ll'),str(d/'p10d.bin')],check=True)
 finally:os.chdir(old)
 print('built',tag,flush=True)
if __name__=='__main__':
 O=original()
 for k,w in O.items():
  off=np.delete(w,4,1);f=np.delete(fold(w),4,1);print(k,'off-centre weights',off.size,'nonzero',(off!=0).sum(),'kept now',(f!=0).sum(),'size>64:',(abs(off)>64).sum(),'weight share of dropped %.3f'%(abs(off)[abs(off)<=7].sum()/abs(off).sum()))
 build('full',{});build('now',{k:fold(w) for k,w in O.items()})
