# SPDX-License-Identifier: GPL-2.0-or-later
# Second moments of each layer's inputs, then pick what to keep and refit the kept weights (least squares).
import numpy as np,sys
from pathlib import Path as P
from gen import original,fold
H=P(__file__).resolve().parent;PART=17000000
L={'p1':(0,30752,540,960),'p2':(1,15392,270,480),'p3':(2,15392,270,480),'post':(3,30752,540,960)}
def moments():
 f=H/'moments.npz'
 if f.exists():return dict(np.load(f))
 out={}
 for n,(part,pitch,h,w) in L.items():
  A=np.zeros((145,145));N=0
  for d in sorted((H/'dump').glob('*.bin')):
   b=np.fromfile(d,np.int8,PART,offset=PART*part);F=b[:pitch*(h+2)].reshape(h+2,pitch)[:,:16*(w+2)].reshape(h+2,w+2,16).astype('f4')
   X=np.concatenate([F[1+dy:1+dy+h-0,1+dx:1+dx+w][:h,:w].reshape(-1,16) for dy in(-1,0,1) for dx in(-1,0,1)]+[np.ones((h*w,1),'f4')],1)
   A+=X.T.astype('f8')@X;N+=len(X)
  out[n]=A/N
 np.savez(f,**out);return out
# a weight row as 145 numbers: 9 positions x 16 inputs, then the constant
def errvar(M,d):return np.einsum('...i,ij,...j',d,M,d)
def refit(M,w,keep):
 K=np.append(np.flatnonzero(keep),144);A=M[np.ix_(K,K)];y=M[K]@np.append(w,0.)
 s=np.linalg.solve(A+1e-6*np.eye(len(K))*np.trace(A)/len(K),y);o=np.zeros(145);o[K]=s;return o
def prune(M,w,n,trace=None):
 """drop all but n of one output's weights, one at a time, always the one that hurts least once the others are refitted"""
 keep=w!=0;K=list(np.flatnonzero(keep))+[144];A=M[np.ix_(K,K)];C=np.linalg.inv(A+1e-7*np.eye(len(K))*np.trace(A)/len(K));v=np.append(w,0.)[K].astype(float);cost=0.;tr=[]
 K=np.array(K)
 while len(K)-1>n:
  g=v[:-1]**2/np.diag(C)[:-1];i=int(np.argmin(g));cost+=g[i];tr.append((len(K)-2,cost,K[i]))
  v=v-C[:,i]*v[i]/C[i,i];C=C-np.outer(C[:,i],C[i])/C[i,i];m=np.arange(len(K))!=i;v=v[m];C=C[np.ix_(m,m)];K=K[m]
 o=np.zeros(145);o[K]=v;return o,cost,tr
DIV={'p1':128,'p2':256,'p3':256,'post':256}
if __name__=='__main__':
 O=original();M=moments()
 for n,w in O.items():
  f=fold(w);d=np.concatenate([(f-w).reshape(16,144),np.zeros((16,1))],1);e=np.sqrt(errvar(M[n],d))/DIV[n];cnt=(f!=0).sum((1,2))
  same=[prune(M[n],w[j].ravel(),cnt[j]) for j in range(16)];es=np.sqrt([max(c,0) for _,c,_ in same])/DIV[n]
  ro=[]
  for j in range(16):
   o=refit(M[n],w[j].ravel(),f[j].ravel()!=0);ro.append(errvar(M[n],o-np.append(w[j].ravel(),0)))
  ro=np.sqrt(ro)/DIV[n]
  print(n,'terms full',(w!=0).sum(),'now',cnt.sum(),'| typical error in output steps: folding %.3f, same choice refitted %.3f, chosen by effect %.3f'%tuple(np.sqrt((x**2).mean()) for x in (e,ro,es)),'| bias part of folding %.3f'%np.sqrt(((d@M[n][:,144]/DIV[n])**2).mean()))
