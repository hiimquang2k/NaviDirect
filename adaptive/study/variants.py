# SPDX-License-Identifier: GPL-2.0-or-later
# tag=layer:count,layer:count   count = weights kept in the whole layer, shared out between its outputs by effect; layer:fold = current rule
import sys
from fit import *
from gen import build
O=original();M=moments();TR={}
def pick(n,total):
 w=O[n]
 if n not in TR:TR[n]=[prune(M[n],w[j].ravel(),4)[2] for j in range(16)]
 steps=[]
 for j,tr in enumerate(TR[n]):
  last=0;c=0
  for left,cost,_ in tr:last=max(last,cost-c);c=cost;steps.append((last,j)) # monotone marginal cost
 steps.sort();drop=(w!=0).sum()-total;cut=np.bincount([j for _,j in steps[:drop]],minlength=16)
 W=np.zeros((16,9,16));B=np.zeros(16);e=0
 for j in range(16):
  o,c,_=prune(M[n],w[j].ravel(),(w[j]!=0).sum()-cut[j]);W[j]=o[:144].reshape(9,16);B[j]=o[144];e+=c
 return W,B,(W!=0).sum(),np.sqrt(e/16)/DIV[n]
if __name__=='__main__':
 for a in sys.argv[1:]:
  tag,spec=a.split('=');W={};B={};info=[]
  for p in spec.split(','):
   n,c=p.split(':')
   if c=='fold':W[n]=fold(O[n])
   else:W[n],B[n],k,e=pick(n,int(c));info.append(f'{n} {k} terms err {e:.3f}')
  print(tag,'; '.join(info),flush=True);build(tag,W,B)
