# SPDX-License-Identifier: GPL-2.0-or-later
# Exact arithmetic rewrites, run after the pass generators. Every sum is a whole number that FP32 holds exactly,
# so regrouping it cannot change the result.
#  u: read bytes as unsigned (x+128) and fold the offset into the bias
#  g: add the inputs that share a weight size before multiplying
import re,subprocess
from collections import OrderedDict
from pathlib import Path as P
sdk=P(r'C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64')
dst=P('one/split')
# Fastest choice for each pass, measured on the RX 5700 XT.
PASSES=[(dst/'model1.hlsl','u','p3d.bin'),(dst/'edge.hlsl','u','p11.bin'),(dst/'model2.hlsl','g','p6.bin'),(P('tune/flow/model3.hlsl'),'ug','p8.bin')]
def rewrite(src,opt):
 byte=set(re.findall(r'float4 (\w+)=(?:bytes4|expand4)\(',src))
 isb=lambda x:x.split('[')[0] in byte
 count=0
 def line(m):
  nonlocal count
  name,bias,terms,div,tail,lo=m[1],float(m[2]),m[3],float(m[4]),m[5],m[6]
  T=[(a,float(w)) for a,w in re.findall(r'\+([^*+]+)\*\((-?[\d.]+)\)',terms)]
  assert ''.join(f'+{a}*({w:.1f})' for a,w in T)==terms,name
  count+=1
  if 'u' in opt:
   bias-=128*sum(w for a,w in T if isb(a))
   if tail:
    t=re.fullmatch(r'\+(?:0\.5\*(\w+\[\d\])|\((\w+\[\d\])(\*2\.0)?\))',tail);assert t,tail
    if isb(t[1] or t[2]):bias-=128*(.5 if t[1] else 2 if t[3] else 1)*div
  if 'g' in opt:
   groups=OrderedDict()
   for a,w in T:groups.setdefault(abs(w),[]).append((a,w))
   e=f'{bias:.1f}'
   for k,l in groups.items():
    pos=l[0][1]>0
    e+=f'+({l[0][0]}'+''.join(('+' if (w>0)==pos else '-')+a for a,w in l[1:])+f')*({k if pos else -k:.1f})'
  else:e=f'{bias:.1f}'+terms
  return f'float {name}=clamp(round(({e})/{div:.1f}{tail}),{lo},127.0);'
 out=re.sub(r'float (\w+)=clamp\(round\(\((-?[\d.]+)((?:\+[^*+()]+\*\(-?[\d.]+\))*)\)/([\d.]+)([^,]*)\),(-?[\d.]+),127\.0\);',line,src)
 assert count and count==src.count('=clamp(round(')
 if 'u' in opt:
  out,n=re.subn(r'float4 (bytes4|expand4)\(uint (\w)\)\{.*?\}',r'float4 \1(uint \2){\2^=0x80808080;return float4(\2&255,(\2>>8)&255,(\2>>16)&255,\2>>24);}',out);assert n==1
 return out
if __name__=='__main__':
 for path,opt,target in PASSES:
  out=path.with_name(path.stem+'-fast.hlsl');out.write_text(rewrite(path.read_text(),opt))
  subprocess.run([sdk/'dxc.exe','-O3','-T','cs_6_4','-E','main',out,'-Fo',dst/target],check=True)
