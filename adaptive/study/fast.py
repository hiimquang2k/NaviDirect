# SPDX-License-Identifier: GPL-2.0-or-later
from pathlib import Path as P
import re,sys,shutil,subprocess
H=P(__file__).resolve().parent;repo=H.parent/'repo-check4';m=repo/'tools/model'
sys.path.insert(0,str(m))
import arith,post
def fast(s,opt):
 # Preserve signed operands, full literals and original order for refitted filters.
 # Group only the subsequent integer layers. No bias shifts in fractional sums.
 frozen=[]
 def protect(match):
    frozen.append(match[0]);return '//frozen'+str(len(frozen)-1)+';'
 body=re.sub(r'^float [ac]\d+=clamp\(round\(.*$',protect,s,flags=re.M)
 assert len(frozen)==16,len(frozen)
 if opt:body=arith.rewrite(body,opt)
 return re.sub(r'//frozen(\d+);',lambda m:frozen[int(m[1])],body)
def build(tag):
 src=H/('v-'+tag);d=H/('fast-'+tag);d.mkdir(exist_ok=True)
 for name in ['p11.bin','p3d.bin']:shutil.copyfile(src/name,d/name)
 for name,target in [('model2','p6'),('model3','p8')]:
    text=fast((src/(name+'.hlsl')).read_text(),'g')
    file=d/(name+'.hlsl');file.write_text(text)
    subprocess.run([arith.sdk/'dxc.exe','-O3','-T','cs_6_4','-E','main',file,'-Fo',d/(target+'.bin')],check=True)
 head,L,tail=post.load((src/'post.ll').read_text())
 L=post.dce(post.taps(post.sums(L)))
 assert sum(post.COLOR in l for l in L)==16
 (d/'post-fast.ll').write_bytes((head+'\n'+'\n'.join(l if l.endswith(':') else '  '+l for l in L)+tail).encode())
 subprocess.run([repo/'tools/asm.exe','-','post-fast.ll','p10d.bin'],cwd=d,check=True)
 print('built',tag,flush=True)
if __name__=='__main__':
 for tag in sys.argv[1:]:build(tag)
