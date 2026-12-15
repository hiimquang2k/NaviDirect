// NaviFrame 2.21d (from 2.21c). 2.21d adds, on by default:
//  - outline fix: depth and motion are 720p, so on a character's 1080p outline the texel can be the scenery's.
//    Find the nearest surface in rings up to 11 texels away (EDGE_SPARSE) and use its motion when both frames
//    agree in color under it and both reads touch its depth (EDGE_FG, EDGE_GEO). The nudge away from a nearer
//    surface is skipped when the read already shows that surface (STEP_FIX).
//  - scenery hidden in both real frames is filled with the average of the visible far surface around it,
//    as FSR 3.1 does with its inpainting pyramid (INPAINT, one pass here).
#ifndef STEP_FIX
#define STEP_FIX 1
#endif
#ifndef EDGE_FG
#define EDGE_FG 4
#endif
#ifndef EDGE_GEO
#define EDGE_GEO 1
#endif
#ifndef EDGE_SPARSE
#define EDGE_SPARSE 5
#endif
#ifndef INPAINT
#define INPAINT 3
#endif
#ifndef INPAINT_STEP
#define INPAINT_STEP 12
#endif
// NaviFrame 2.21c (from 2.20). Direct depth-aware resolve with optical-flow fallback.
// All coordinates are pixel centers.
// 2.21c defaults: motion decides visibility on every pixel, holes are never averaged,
// scenery hidden in both frames is not filled with the character, nearer surface wins by 4%,
// a read counts as hidden when its surface is more than 20% nearer. See smear220 for the tests.
#ifndef MOTION_ALL
#define MOTION_ALL 1
#endif
#ifndef HOLE_PICK
#define HOLE_PICK 1
#endif
#ifndef BOTH_HIDDEN
#define BOTH_HIDDEN 1
#endif
#ifndef INPAINT_STEP
#define INPAINT_STEP 6
#endif
#ifndef EDGE_R
#define EDGE_R 1
#endif
#ifndef EDGE_FG_TOL
#define EDGE_FG_TOL .03
#endif
#ifndef CAND_NEAR
#define CAND_NEAR 1.04
#endif
#ifndef OCC
#define OCC .80
#endif
cbuffer Link:register(b0){
 uint rgbNow,rgbOld,featuresNow,featuresOld;
 uint base18,low18,flow4,blendInput;
 uint blendWeights,fw,fh,validH;
}
RWByteAddressBuffer feature:register(u0);
RWByteAddressBuffer flow:register(u1);

Texture2D<float4> current:register(t0);
Texture2D<float4> previous:register(t1);
Texture2D<float2> motion:register(t2);
Texture2D<float> depth:register(t3);
Texture2D<float> oldDepth:register(t4);
RWTexture2D<float4> result:register(u3);
SamplerState linearClamp:register(s0);
#ifndef SOFTWARE
#define WAVE [WaveSize(32)]
#else
#define WAVE
#endif
// 2.21: a source counts as hidden when it is more than (1-OCC) nearer. 2.20 used .65, too loose for a character a few metres in front of scenery.
#define MOTION_OCC 1
#ifndef OCC2
#define OCC2 OCC
#endif
#ifndef CAND_NEAR
#define CAND_NEAR 1.08
#endif
#ifndef MOTION_ALL
#define MOTION_ALL 0
#endif
#ifndef MOTION_TOL
#define MOTION_TOL .15
#endif
#ifndef OCC
#define OCC .88
#endif
#ifndef FAST
#define FAST 20
#endif
#ifndef HUD_RATIO
#define HUD_RATIO 1
#define HUD_MARGIN .02
#define R 5
#define HUD_INNER 1
#endif
static const float2 size=float2(1920,1080);
float luma(float3 v){return dot(v,float3(.299,.587,.114));}
WAVE
[numthreads(8,8,1)]
void reduce(uint3 id:SV_DispatchThreadID){
 if(any(id.xy>=uint2(240,144)))return;
 float3 v=0;
 if(id.y<135)v=current.SampleLevel(linearClamp,(id.xy+.5)/float2(240,135),0).rgb;
 // One sparse motion sample per 8x8 low-resolution tile. Use next frame.
 if(id.y<135&&((id.x|id.y)&7)==0){
  float2 mv=motion.SampleLevel(linearClamp,(id.xy+.5)/float2(240,135),0)*size;
  if(dot(mv,mv)>64)feature.InterlockedAdd(4096,1);
 }
 feature.Store<half4>(rgbNow+(id.y*480+id.x)*8,half4(v,0));
}
WAVE
[numthreads(8,8,1)]
void joinFeatures(uint3 id:SV_DispatchThreadID){
 if(any(id.xy>=uint2(fw,fh)))return;
 uint d=4*(base18+(id.y*fw+id.x)*20);
 if(id.y>=validH){[unroll]for(uint k=0;k<5;k++)flow.Store4(d+16*k,0);return;}
 uint2 pos=uint2((id.xy+.5)*float2(240,135)/float2(fw,validH));
 uint px=pos.y*480+pos.x;
 float3 a=float3(feature.Load<half4>(rgbOld+px*8).xyz);
 float3 b=float3(feature.Load<half4>(rgbNow+px*8).xyz);
 flow.Store3(d,asuint(a));flow.Store3(d+12,asuint(b));
 [unroll]for(uint j=0;j<2;j++){
  uint f=(j?featuresNow:featuresOld)+px*12;
  flow.Store4(d+24+24*j,asuint(float4(feature.Load<half4>(f))));
  flow.Store2(d+40+24*j,asuint(float2(feature.Load<half2>(f+8))));
 }
}
WAVE
[numthreads(8,8,1)]
void resize18(uint3 id:SV_DispatchThreadID){
 if(id.x>=fw/4||id.y>=fh/4)return;
 uint a=4*(base18+((4*id.y+1)*fw+4*id.x+1)*20);
 uint d=4*(low18+(id.y*(fw/4)+id.x)*20);
 [unroll]for(uint j=0;j<80;j+=16){
  half4 top=half4((asfloat(flow.Load4(a+j))+asfloat(flow.Load4(a+j+80)))*.5);
  half4 bot=half4((asfloat(flow.Load4(a+j+fw*80))+asfloat(flow.Load4(a+j+fw*80+80)))*.5);
  flow.Store4(d+j,asuint(float4(half4((float4(top)+float4(bot))*.5))));
 }
}
float4 getFlow(uint2 q){return asfloat(flow.Load4(4*(flow4+4*(q.y*fw+q.x))));}
float4 interpFlow(float2 uv){
 float2 p=clamp(uv*float2(fw,validH)-.5,0,float2(fw-1,validH-1));
 uint2 a=uint2(p),b=min(a+1,uint2(fw-1,validH-1));float2 f=p-a;
 return lerp(lerp(getFlow(a),getFlow(uint2(b.x,a.y)),f.x),lerp(getFlow(uint2(a.x,b.y)),getFlow(b),f.x),f.y)/float4(fw,validH,fw,validH);
}
struct Samples{float3 a,b,f,g,p,q;float va,vb,edge,occluded;float2 velocity;};
int2 atMV(float2 u){return int2(clamp(u*float2(1280,720),0,float2(1279,719)));}
float2 mvAt(float2 u){return motion.Load(int3(atMV(u),0));}
float zAt(float2 u){return depth.Load(int3(atMV(u),0));}
// Test whether the current pixel's backwards velocity actually crosses this
// midpoint. A nearer valid surface wins when two projected surfaces overlap.
float candidate(float2 uv,float2 v,inout float2 best,inout float bestZ,inout float residual){
 float2 p=uv-.5*v;
 float2 delta=(mvAt(p)-v)*size;
 float err=dot(delta,delta);
 float z=zAt(p);
 if(err<3.0&&(z>bestZ*CAND_NEAR||(z>=bestZ/CAND_NEAR&&err<residual))){
  best=v;bestZ=z;residual=err;
 }
 return z;
}
// DEBUGPATH builds write which rule decided each pixel instead of its color (tests only).
static uint dbg,dbg2;
// Does the 2x2 depth footprint of a read reach a surface at depth z? EDGE_GEO=0 always says yes.
bool touches(float2 p,float z,bool old){
#if EDGE_GEO
 int2 c=int2(floor(p*float2(1280,720)-.5));float m=0;
 [unroll]for(int k=0;k<4;k++){int3 l=int3(clamp(c+int2(k&1,k>>1),0,int2(1279,719)),0);m=max(m,old?oldDepth.Load(l):depth.Load(l));}
 return m>z*.97;
#else
 return true;
#endif
}
// FSR 3.1 fills scenery hidden in both real frames from a blurred pyramid of the visible surroundings.
// INPAINT: a one-pass stand-in. Average the frame's far-surface pixels in rings around uv, skipping the nearer surface.
float3 inpaint(Texture2D<float4> t,Texture2D<float> zt,float2 uv,float farZ,float3 fallback){
#if INPAINT
 float3 c=0;float w=0;
 static const float2 d8[8]={float2(1,0),float2(-1,0),float2(0,1),float2(0,-1),float2(.7,.7),float2(-.7,.7),float2(.7,-.7),float2(-.7,-.7)};
 [unroll]for(int r=1;r<=INPAINT;r++)[unroll]for(int k=0;k<8;k++){float2 p=uv+d8[k]*(r*INPAINT_STEP)/size;float q=zt.Load(int3(atMV(p),0));
  if(all(p>=0)&&all(p<=1)&&q<=farZ/OCC2){c+=t.SampleLevel(linearClamp,p,0).rgb;w+=1;}}
 return w>0?c/w:fallback;
#else
 return fallback;
#endif
}
Samples gatherPair(float2 uv,bool full){
 Samples s;dbg=0;dbg2=0;
 float2 v=mvAt(uv),best=v;
 float z=-1,err=1e6;
 const float firstZ=candidate(uv,v,best,z,err);
 float2 stepUV=max(abs(v)*.65,4./size);
 float2 va=mvAt(uv+float2(stepUV.x,0)),vb=mvAt(uv-float2(stepUV.x,0));
 float2 vc=mvAt(uv+float2(0,stepUV.y)),vd=mvAt(uv-float2(0,stepUV.y));
 float2 diff=(abs(va-vb)+abs(vc-vd))*size;
 // When the same screen position changes depth, the center vector may
 // be background motion even though a foreground edge crossed the midpoint.
 float oldCenter=oldDepth.Load(int3(atMV(uv),0)),newCenter=zAt(uv);
 bool crossing=min(oldCenter,newCenter)<min(.72,OCC)*max(oldCenter,newCenter);
 bool edge=crossing||z<0||max(diff.x,diff.y)>1.5;
 if(edge){
  candidate(uv,va,best,z,err);candidate(uv,vb,best,z,err);
  candidate(uv,vc,best,z,err);candidate(uv,vd,best,z,err);
  candidate(uv,mvAt(uv-.5*v),best,z,err);
  if(crossing||z<0){
   // Probe both sides of a moving boundary beyond the local search radius.
   float2 r=clamp(abs(v)*size+6,10,22)/size;
   candidate(uv,mvAt(uv+float2(r.x,0)),best,z,err);
   candidate(uv,mvAt(uv-float2(r.x,0)),best,z,err);
   candidate(uv,mvAt(uv+float2(0,r.y)),best,z,err);
   candidate(uv,mvAt(uv-float2(0,r.y)),best,z,err);
  }
 }
#ifndef OLD_EDGES
 float2 sweep=v,farV=v;
 bool hole=false;float2 seen=0,seenF=0;float seenZ=-1,seenFZ=-1,farZ=newCenter;
 [branch] if(edge){
  // The largest motion nearby: a still character in front of turning scenery needs the scenery's.
  [unroll]for(uint n=0;n<4;n++){float2 m=mvAt(uv+float2(n==0?1:n==1?-1:0,n==2?1:n==3?-1:0)*24/size);if(dot(m*size,m*size)>dot(sweep*size,sweep*size))sweep=m;}
  // Slow scenes keep the 2.10 rules below, which suit them better.
  [branch] if(dot(sweep*size,sweep*size)>FAST*FAST){
  static const float reach[7]={-.25,-.5,-.7,-1,.25,.5,1};
  float2 far=v;
  [unroll]for(uint i=0;i<7;i++){
   float2 p=uv+reach[i]*sweep,m=mvAt(p);float q=zAt(p);
   if(q<farZ*.93){far=m;farZ=q;}
   candidate(uv,m,best,z,err);
   // Visible in the last frame, hidden behind something nearer in this one: it belongs here.
   float was=oldDepth.Load(int3(atMV(uv+.5*m),0));
#if SEEN_FAR
   // Several surfaces can qualify; the covered one is the farthest of them.
   if((seenZ<0||q<seenZ)&&was<q*1.08&&was>q*.93&&zAt(uv-.5*m)>q*CAND_NEAR){seen=m;seenZ=q;}
#else
   if(q>seenZ&&was<q*1.08&&was>q*.93&&zAt(uv-.5*m)>q*1.08){seen=m;seenZ=q;}
   // Also remember the farthest such surface, retried when the nearest one fails.
   if((seenFZ<0||q<seenFZ)&&was<q*1.08&&was>q*.93&&zAt(uv-.5*m)>q*CAND_NEAR){seenF=m;seenFZ=q;}
#endif
   // Motion varies across the screen in a turn. One more step lands on the surface itself.
   candidate(uv,mvAt(uv-.5*m),best,z,err);
  }
  [unroll]for(uint k=0;k<4;k++){float2 p=uv+float2(k==0?1:k==1?-1:0,k==2?1:k==3?-1:0)*14/size;float q=zAt(p);if(q<farZ*.93){far=mvAt(p);farZ=q;}}
  farV=far;if(z<0){best=seenZ>0?seen:far;if(seenZ>0)farZ=seenZ;hole=true;}
  }
 }
#endif
 s.velocity=best;dbg|=(edge?1:0)|(hole?2:0)|(z<0?4:0)|(crossing?128:0);
 float2 a=uv+.5*best,b=uv-.5*best;
 float za=oldDepth.Load(int3(atMV(a),0)),zb=firstZ;
 [branch]if(edge)zb=zAt(b);
 s.va=step(za*OCC,zb);s.vb=step(zb*OCC,za);
 s.edge=edge?1:0;s.occluded=(z>=0&&s.va*s.vb<.5)?1:0;
 s.a=previous.SampleLevel(linearClamp,a,0).rgb;s.b=current.SampleLevel(linearClamp,b,0).rgb;
#ifndef OLD_EDGES
 [branch] if(hole){
  // Nothing in the new frame lands here: scenery that is being covered or uncovered.
  // Use the side that still shows the far surface, never the nearer one in front of it.
  s.va=za<=farZ/OCC2?1:0;s.vb=zb<=farZ/OCC2?1:0;
  // Hidden in both places, as between two legs: keep the scenery seen at this very spot.
  if(s.va+s.vb<.5){s.b=inpaint(current,depth,uv,farZ,current.SampleLevel(linearClamp,uv,0).rgb);s.a=inpaint(previous,oldDepth,uv,farZ,previous.SampleLevel(linearClamp,uv,0).rgb);s.vb=newCenter<=oldCenter/OCC2?1:0;s.va=1-s.vb;}
  s.occluded=s.va*s.vb<.5?1:0;
 }
#endif
#ifndef OLD_EDGES
 // Scenery entering the screen exists in one frame only. Reading past the border would smear its last column.
 bool2 off=bool2(any(a<0)||any(a>1),any(b<0)||any(b>1));
 [branch] if(off.x!=off.y&&dot(best*size,best*size)>FAST*FAST){s.va=off.x?0:1;s.vb=1-s.va;s.occluded=1;hole=true;}
#endif
bool fgEdge=false;
#if EDGE_FG
 // Depth and motion are stored at 1280x720. On a character's outline the texel under a 1080p pixel can
 // belong to the scenery, so the pixel looks like a hole although both frames show the character there.
 // Try the motion of the nearest surface beside it, and keep it when both frames agree in color.
 bool unsure=hole;
#if EDGE_FG>=2
 // Also where the chosen reads show different colors or one is hidden: the pick is unsure there too.
 unsure=unsure||(edge&&(s.va*s.vb<.5||luma(abs(s.a-s.b))>.035));
#endif
#if EDGE_FG>=3
 // Nothing maps here at all, even in a slow turn: the fallback below would guess. Try the nearest surface first.
 unsure=unsure||(edge&&z<0);
 [branch] if(unsure){
#else
 [branch] if(unsure && dot(best*size,best*size)>FAST*FAST){
#endif
  int2 c=int2(uv*float2(1280,720));float fz=-1,lo=1e9;float2 fm=0;
#if EDGE_SPARSE
  // The nearer surface moves as one piece, so any texel of it gives its motion; the footprint tests below
  // check the reads really land on it. Rings in 8 directions reach further than a filled square for fewer loads.
  {float q=zAt(uv);lo=q;fz=q;fm=mvAt(uv);}
  static const int2 dir8[8]={int2(1,0),int2(-1,0),int2(0,1),int2(0,-1),int2(1,1),int2(-1,1),int2(1,-1),int2(-1,-1)};
  static const int rad[EDGE_SPARSE]={1,2,4,7
#if EDGE_SPARSE>4
  ,11
#endif
  };
  [unroll]for(int r=0;r<EDGE_SPARSE;r++)[unroll]for(int d=0;d<8;d++){float2 p=(float2(clamp(c+dir8[d]*rad[r],0,int2(1279,719)))+.5)/float2(1280,720);float q=zAt(p);lo=min(lo,q);if(q>fz){fz=q;fm=mvAt(p);}}
#else
  [unroll]for(int j=-EDGE_R;j<=EDGE_R;j++)[unroll]for(int i=-EDGE_R;i<=EDGE_R;i++){float2 p=(float2(clamp(c+int2(i,j),0,int2(1279,719)))+.5)/float2(1280,720);float q=zAt(p);lo=min(lo,q);if(q>fz){fz=q;fm=mvAt(p);}}
#endif
  dbg2=16;
#if EDGE_FG>=5
  // The whole neighbourhood can be the nearer surface (720p depth is wider than the 1080p outline).
  // The color and footprint tests below decide alone.
  [branch] if(true){
#elif EDGE_FG>=4
  // The texel under this pixel can itself be the nearer surface: compare with the farthest one beside it.
  [branch] if(fz>min(farZ,lo)/OCC2){
#else
  [branch] if(fz>farZ/OCC2){
#endif
   float2 fa=uv+.5*fm,fb=uv-.5*fm;
   float3 pa=previous.SampleLevel(linearClamp,fa,0).rgb,pb=current.SampleLevel(linearClamp,fb,0).rgb;
   dbg2=1|(luma(abs(pa-pb))<EDGE_FG_TOL?2:0)|(touches(fa,fz,true)?4:0)|(touches(fb,fz,false)?8:0);
   if(all(fa>=0)&&all(fa<=1)&&all(fb>=0)&&all(fb<=1)&&luma(abs(pa-pb))<EDGE_FG_TOL&&touches(fa,fz,true)&&touches(fb,fz,false)){s.a=pa;s.b=pb;s.va=s.vb=1;s.occluded=0;s.velocity=fm;hole=false;fgEdge=true;dbg|=4;}
  }
 }
#endif
#ifdef MOTION_OCC
 // 2.21b: depth cannot separate a character from the ground at his feet. Motion can:
 // a source that does not move with the chosen surface shows something else, such as the
 // character the camera is circling. b: its own vector differs. a: the same thing is still
 // there in the new frame (same depth) and moves differently. Runs after every depth rule,
 // including the covered/uncovered branch, so none of them can average the character back in.
 // The tolerance grows with the motion: in a fast turn vectors vary across the screen.
 [branch] if(!fgEdge && (MOTION_ALL||edge) && s.va*s.vb>.5){dbg|=8;
  float2 eb=(mvAt(b)-best)*size,ea=(mvAt(a)-best)*size;
  float tol=max(4.,MOTION_TOL*MOTION_TOL*dot(best*size,best*size));
  bool badB=dot(eb,eb)>tol,badA=dot(ea,ea)>tol&&abs(zAt(a)-za)<.03*za;
  if(badA!=badB){s.va=badA?0:1;s.vb=1-s.va;s.occluded=1;dbg|=16;}
#if HOLE_PICK
  // A hole shows something that exists in one frame only: never average there.
  // Take the side whose own motion agrees better with the motion chosen for this pixel.
  else if(hole){
#if BOTH_HIDDEN
   // Both reads hit something that moves differently, as between two legs: the scenery here is
   // hidden in both real frames. Show scenery found at this very spot rather than the character.
   bool found=false;
#if ALT_SEARCH
   // Both reads failed: perhaps the chosen motion belongs to a neighbour, not to what is here.
   // Retry nearby motions and keep the first whose read lands on a surface that moves that way.
   if(dot(ea,ea)>tol&&dot(eb,eb)>tol){
    float2 alt[3]={seenFZ>0?seenF:farV,farV,sweep},blockA=mvAt(a),blockB=mvAt(b);
    [unroll]for(uint k=0;k<3&&!found;k++){float2 w=alt[k],aw=uv+.5*w,bw=uv-.5*w;float t=max(4.,MOTION_TOL*MOTION_TOL*dot(w*size,w*size));
     // Never retry with the motion of what blocked the reads: that is the character.
     float2 qa=(w-blockA)*size,qb=(w-blockB)*size;if(dot(qa,qa)<=t||dot(qb,qb)<=t)continue;
     float2 db=(mvAt(bw)-w)*size,da=(mvAt(aw)-w)*size;
     if(dot(db,db)<=t&&all(bw>=0)&&all(bw<=1)){s.b=current.SampleLevel(linearClamp,bw,0).rgb;s.va=0;s.vb=1;found=true;s.velocity=w;}
     else if(dot(da,da)<=t&&all(aw>=0)&&all(aw<=1)){s.a=previous.SampleLevel(linearClamp,aw,0).rgb;s.va=1;s.vb=0;found=true;s.velocity=w;}}
    if(found){s.occluded=1;dbg|=48|64;}
   }
#endif
   if(!found&&dot(ea,ea)>tol&&dot(eb,eb)>tol){float2 eq=(mvAt(uv)-best)*size;
    if(dot(eq,eq)<=tol){s.b=inpaint(current,depth,uv,farZ,current.SampleLevel(linearClamp,uv,0).rgb);s.va=0;}else{s.a=inpaint(previous,oldDepth,uv,farZ,previous.SampleLevel(linearClamp,uv,0).rgb);s.va=1;}
    s.vb=1-s.va;s.occluded=1;dbg|=48;}
   else
#endif
   if(!found){s.va=dot(ea,ea)<=dot(eb,eb)?1:0;s.vb=1-s.va;s.occluded=1;dbg|=16;}
  }
#endif
 }
#endif
 // At a fast boundary, one of the two bilinear footprints may touch
 // the foreground even if both center depths are on the background.
 // Prefer the cleaner footprint only if they disagree and both are visible.
 [branch] if(!fgEdge && edge && !hole && s.occluded<.5 && z>=0 && dot(sweep*size,sweep*size)>144 &&
              luma(abs(s.a-s.b))>.025){
  int2 ca=atMV(a),cb=atMV(b);
  float nearA=za,nearB=zb;
  [unroll]for(int j=0;j<4;j++){
   int2 off=int2(j==0?1:j==1?-1:0,j==2?1:j==3?-1:0);
   nearA=max(nearA,oldDepth.Load(int3(clamp(ca+off,0,int2(1279,719)),0)));
   nearB=max(nearB,depth.Load(int3(clamp(cb+off,0,int2(1279,719)),0)));
  }
  bool dirtyA=nearA>za/OCC2,dirtyB=nearB>zb/OCC2;
  if(dirtyA!=dirtyB){s.va=dirtyA?0:1;s.vb=1-s.va;s.occluded=1;dbg|=32;}
 }
 // If no surface maps back to this point, sample the uncovered side
 // using the farthest available motion instead of stretching foreground color.
#ifdef OLD_EDGES
 if(z<0&&crossing)
#else
 if(z<0&&edge&&!hole&&!fgEdge)
#endif
 {dbg|=64;
  float2 bg=v;
  float minZ=newCenter;
  [unroll]for(int i=0;i<4;i++){
   float2 p=uv+float2(i==0?1:i==1?-1:0,i==2?1:i==3?-1:0)*max(stepUV,14./size);
   float nz=zAt(p);
   if(nz<minZ){bg=mvAt(p);minZ=nz;}
  }
  s.a=previous.SampleLevel(linearClamp,uv+.5*bg,0).rgb;
  s.b=current.SampleLevel(linearClamp,uv-.5*bg,0).rgb;
  float oldZ=oldDepth.Load(int3(atMV(uv+.5*bg),0)),newZ=zAt(uv-.5*bg);
  s.va=oldZ<newZ*.93?1:(newZ<oldZ*.93?0:(oldCenter<newCenter?1:0));
  s.vb=1-s.va;s.occluded=1;
 }
 // One visible reprojection can still contain foreground color from the
 // upscaler. Step away from a closer surface only on the exposed side.
#ifndef NO_STEP
 [branch] if(edge && s.occluded>.5 && dot(sweep*size,sweep*size)>144){
  bool useA=s.va>.5;
  float2 coord=useA?a:b;
  bool nudge=true;
#if STEP_FIX
  // 2.21d: at a character's outline the 720p depth under the read can be the scenery's while the read
  // itself shows the character. If both frames agree under the motion of the nearest surface beside
  // this pixel, the read already shows that surface: do not pull scenery into it.
  {int2 c=int2(uv*float2(1280,720));float fz=-1;float2 fm=0;
   [unroll]for(int j=-1;j<=1;j++)[unroll]for(int i=-1;i<=1;i++){float2 p=(float2(clamp(c+int2(i,j),0,int2(1279,719)))+.5)/float2(1280,720);float q=zAt(p);if(q>fz){fz=q;fm=mvAt(p);}}
   float3 pa=previous.SampleLevel(linearClamp,uv+.5*fm,0).rgb,pb=current.SampleLevel(linearClamp,uv-.5*fm,0).rgb;
   if(luma(abs(pa-pb))<EDGE_FG_TOL&&luma(abs((useA?s.a:s.b)-pa))<EDGE_FG_TOL)nudge=false;}
#endif
  float z0=useA?za:zb;
  int2 q=atMV(coord),dir=0;
  [unroll]for(int j=0;j<4;j++){
   int2 v=int2(j==0?1:j==1?-1:0,j==2?1:j==3?-1:0);
   int3 loc=int3(clamp(q+v,0,int2(1279,719)),0);
   float z1=useA?oldDepth.Load(loc):depth.Load(loc);
   if(z1>z0/OCC2)dir-=v;
  }
  [branch] if(nudge && any(dir!=0) && z0>0 && all(coord>=0) && all(coord<=1)){
   float2 offset=coord+float2(dir)/float2(1280,720);
   int3 tap=int3(atMV(offset),0);
   float z1=useA?oldDepth.Load(tap):depth.Load(tap);
   if(abs(z1-z0)<.08*z0){
    float3 original=useA?s.a:s.b;
    float3 clean=useA?previous.SampleLevel(linearClamp,offset,0).rgb:current.SampleLevel(linearClamp,offset,0).rgb;
    float amount=.8*smoothstep(.035,.16,luma(abs(original-clean)));
    if(useA)s.a=lerp(original,clean,amount);else s.b=lerp(original,clean,amount);
   }
  }
 }
#endif
 s.f=s.g=0; if(full){
 float4 f=interpFlow(uv);
 s.f=previous.SampleLevel(linearClamp,uv+f.xy,0).rgb;
 s.g=current.SampleLevel(linearClamp,uv+f.zw,0).rgb;
 }
 s.p=0; if(full)s.p=previous.SampleLevel(linearClamp,uv,0).rgb;
 s.q=current.SampleLevel(linearClamp,uv,0).rgb;
 return s;
}
bool overlay(float2 uv,float2 v){
 static const float2 tap[9]={float2(0,0),float2(2,1),float2(-1,2),float2(-2,-1),float2(1,-2),float2(R,-.6*R),float2(.6*R,R),float2(-R,.6*R),float2(-.6*R,-R)};
 float fixedError=0,trackedError=0;
 [unroll]for(uint i=0;i<9;i++){
  // The pixel and its closest neighbours must agree on their own, or scenery beside a letter would freeze.
  if(i==5&&fixedError>HUD_INNER*trackedError+HUD_MARGIN)return false;
  float2 p=uv+tap[i]/size;
  float3 c=current.SampleLevel(linearClamp,p,0).rgb;
  float k=i<5?1:.5;
  fixedError+=k*luma(abs(previous.SampleLevel(linearClamp,p,0).rgb-c));
  trackedError+=k*luma(abs(previous.SampleLevel(linearClamp,p+v,0).rgb-c));
 }
 if(fixedError+HUD_MARGIN>=HUD_RATIO*trackedError)return false;
 // Scenery beside the HUD can have its source hidden behind it. Follow it the other way too.
 trackedError=0;
 [unroll]for(uint k=0;k<9;k++){
  float2 p=uv+tap[k]/size;
  trackedError+=(k<5?1:.5)*luma(abs(current.SampleLevel(linearClamp,p-v,0).rgb-previous.SampleLevel(linearClamp,p,0).rgb));
 }
 if(fixedError+HUD_MARGIN>=HUD_RATIO*trackedError)return false;
 // Near a moving object the velocity may belong to the other side of its edge.
 // A pixel that its own motion explains is scenery, not HUD.
 float2 own=mvAt(uv),d=(own-v)*size;
 [branch] if(dot(d,d)>1){
  trackedError=0;
  [unroll]for(uint j=0;j<9;j++){
   float2 p=uv+tap[j]/size;
   trackedError+=(j<5?1:.5)*luma(abs(previous.SampleLevel(linearClamp,p+own,0).rgb-current.SampleLevel(linearClamp,p,0).rgb));
  }
  return fixedError+HUD_MARGIN<HUD_RATIO*trackedError;
 }
 return true;
}
WAVE
[numthreads(8,8,1)]
void compose(uint3 id:SV_DispatchThreadID){
 if(any(id.xy>=uint2(1920,1080)))return;
 float2 uv=(id.xy+.5)/size;
 Samples s=gatherPair(uv,false);
 float agreement=luma(abs(s.a-s.b));
 float3 projected=(s.a+s.b)*.5;
 float3 outv=projected;uint path=3;
 // Only compare optical flow when projected colors disagree. Never pull a
 // hidden surface into a pixel where the depth test chose a single source.
 [branch] if(s.occluded>.5 || s.va*s.vb<.5){outv=s.va>.5?s.a:s.b;path=s.va>.5?1:2;}
 else [branch] if(agreement>.035){
  float4 flowUV=interpFlow(uv);
  float3 f=previous.SampleLevel(linearClamp,uv+flowUV.xy,0).rgb;
  float3 g=current.SampleLevel(linearClamp,uv+flowUV.zw,0).rgb;
  float err=luma(abs(f-g));
  // Repeated strokes can match a flat region at both flow coordinates.
  // Bound the correction by how far flow departs from the two game vectors.
  float4 residual=(flowUV-.5*float4(s.velocity,-s.velocity))*size.xyxy;
  float d2=max(dot(residual.xy,residual.xy),dot(residual.zw,residual.zw));
  float confidence=smoothstep(.015,.12,agreement-err)*(1-smoothstep(1.,12.,d2));
  // A coarse flow vector may cross a silhouette. Use it as a tie-breaker
  // there, and accept its color only in the interior of a surface.
  float da=luma(abs(f-s.a)),db=luma(abs(g-s.b));
  float3 preferred=da<db?s.a:s.b;
  float bias=smoothstep(.04,.22,abs(da-db))*smoothstep(.04,.20,agreement);
  float3 boundary=lerp(projected,preferred,.35*bias);
  outv=s.edge>.5?boundary:lerp(projected,(f+g)*.5,.85*confidence);path=s.edge>.5?5:4;
 }
#ifndef PLAIN
 // HUD stays where it is. Scenery next to it must not pick up a displaced copy.
 float2 pixels=s.velocity*size;
 [branch] if(dot(pixels,pixels)>.5){
  s.p=previous.SampleLevel(linearClamp,uv,0).rgb;
  float still=luma(abs(s.p-s.q)),moved=luma(abs(outv-s.q));
  [branch] if(agreement>.03||(moved>.02&&still<moved)){
   [branch] if(overlay(uv,s.velocity)){outv=s.q;path=6;}
   else [branch] if(agreement>.03){
    bool ha=overlay(uv+.5*s.velocity,s.velocity),hb=overlay(uv-.5*s.velocity,s.velocity);
    if(s.occluded>.5){if(s.va>.5?ha:hb){outv=s.q;path=7;}} // The other side shows a different surface.
    else if(ha&&hb){outv=s.q;path=7;}else if(ha){outv=s.b;path=7;}else if(hb){outv=s.a;path=7;}
   }
  }
 }
#endif
 result[id.xy]=float4(saturate(outv),1);
#ifdef DEBUGPATH
 result[id.xy]=float4(path*32/255.,dbg/255.,0,1);
#if DEBUGPATH==5
 result[id.xy]=float4(dbg2/255.,0,0,1);
#endif
#if DEBUGPATH==6
 {float2 m=mvAt(uv);result[id.xy]=float4(zAt(uv)*1e4/255.,(m.x*1920+128)/255.,zAt(uv-.5*m)*1e4/255.,(oldDepth.Load(int3(atMV(uv+.5*m),0))*1e4)/255.);}
#endif
#if DEBUGPATH==3
 result[id.xy]=float4(saturate(s.a),1);
#endif
#if DEBUGPATH==4
 result[id.xy]=float4(saturate(s.b),1);
#endif
#if DEBUGPATH==2
 result[id.xy]=float4(saturate((s.velocity.x*1920+128)/255.),saturate((s.velocity.y*1080+128)/255.),path*32/255.,1);
#endif
#endif
}
