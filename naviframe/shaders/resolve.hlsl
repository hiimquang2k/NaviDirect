// NaviFrame 2.3 adaptive 1920x1080 path. All coordinates are pixel centers.
cbuffer Link:register(b0){
 uint rgbNow,rgbOld,featuresNow,featuresOld;
 uint base18,low18,flow4,blendInput;
 uint blendWeights,fw,fh,validH;
}
RWByteAddressBuffer feature:register(u0);
RWByteAddressBuffer flow:register(u1);
RWByteAddressBuffer blend:register(u2);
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
void candidate(float2 uv,float2 v,inout float2 best,inout float bestZ,inout float residual){
 float2 p=uv-.5*v;
 float2 delta=(mvAt(p)-v)*size;
 float err=dot(delta,delta);
 float z=zAt(p);
 if(err<3.0&&(z>bestZ*1.08||(z>=bestZ*.93&&err<residual))){
  best=v;bestZ=z;residual=err;
 }
}
Samples gatherPair(float2 uv,bool full){
 Samples s;
 float2 v=mvAt(uv),best=v;
 float z=-1,err=1e6;
 candidate(uv,v,best,z,err);
 float2 stepUV=max(abs(v)*.65,4./size);
 float2 va=mvAt(uv+float2(stepUV.x,0)),vb=mvAt(uv-float2(stepUV.x,0));
 float2 vc=mvAt(uv+float2(0,stepUV.y)),vd=mvAt(uv-float2(0,stepUV.y));
 float2 diff=(abs(va-vb)+abs(vc-vd))*size;
 // When the same screen position changes depth, the center vector may
 // be background motion even though a foreground edge crossed the midpoint.
 float oldCenter=oldDepth.Load(int3(atMV(uv),0)),newCenter=zAt(uv);
 bool crossing=min(oldCenter,newCenter)<.72*max(oldCenter,newCenter);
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
 s.velocity=best;
 float2 a=uv+.5*best,b=uv-.5*best;
 float za=oldDepth.Load(int3(atMV(a),0)),zb=zAt(b);
 s.va=step(za*.65,zb);s.vb=step(zb*.65,za);
 s.edge=edge?1:0;s.occluded=(z>=0&&s.va*s.vb<.5)?1:0;
 s.a=previous.SampleLevel(linearClamp,a,0).rgb;s.b=current.SampleLevel(linearClamp,b,0).rgb;
 // If no surface maps back to this point, sample the uncovered side
 // using the farthest available motion instead of stretching foreground color.
 if(z<0&&crossing){
  float2 bg=v;
  float minZ=newCenter;
  [unroll]for(int i=0;i<4;i++){
   float2 p=uv+float2(i==0?1:i==1?-1:0,i==2?1:i==3?-1:0)*max(stepUV,14./size);
   float nz=zAt(p);
   if(nz<minZ){bg=mvAt(p);minZ=nz;}
  }
  s.a=previous.SampleLevel(linearClamp,uv+.5*bg,0).rgb;
  s.b=current.SampleLevel(linearClamp,uv-.5*bg,0).rgb;
  s.va=oldCenter<newCenter?1:0;s.vb=1-s.va;s.occluded=1;
 }
 s.f=s.g=0; if(full){
 float4 f=interpFlow(uv);
 s.f=previous.SampleLevel(linearClamp,uv+f.xy,0).rgb;
 s.g=current.SampleLevel(linearClamp,uv+f.zw,0).rgb;
 }
 s.p=previous.SampleLevel(linearClamp,uv,0).rgb;s.q=current.SampleLevel(linearClamp,uv,0).rgb;
 return s;
}
WAVE
[numthreads(8,8,1)]
void prepareBlend(uint3 id:SV_DispatchThreadID){
 if(any(id.xy>=uint2(208,120)))return;
 uint d=4*(blendInput+(id.y*208+id.x)*24);
 if(id.y>=120){[unroll]for(uint k=0;k<6;k++)blend.Store4(d+16*k,0);return;}
 Samples s=gatherPair((id.xy+.5)/float2(208,120),true);
 blend.Store3(d,asuint(s.a));blend.Store3(d+12,asuint(s.b));
 blend.Store3(d+24,asuint(s.f));blend.Store3(d+36,asuint(s.g));
 blend.Store2(d+48,asuint(float2(s.va,s.vb)));
 blend.Store3(d+56,asuint(s.p));blend.Store3(d+68,asuint(s.q));
 blend.Store4(d+80,asuint(abs(float4(luma(s.p-s.q),luma(s.a-s.b),luma(s.a-s.f),luma(s.f-s.g)))));
}
float4 getW(uint2 q){return asfloat(blend.Load4(4*(blendWeights+(q.y*208+q.x)*5)));}
// A single matching pixel also occurs wherever two moving glyph strokes overlap.
// Compare nearby edges with and without motion compensation before locking a HUD pixel.
bool screenLocked(float2 uv,float2 v){
 float fixedError=0,trackedError=0;
 [unroll]for(uint i=0;i<8;i++){
  float2 axis=float2(i%4==0?1:i%4==1?-1:0,i%4==2?1:i%4==3?-1:0);
  float2 p=uv+axis*(i<4?3:8)/size;
  float3 b=current.SampleLevel(linearClamp,p,0).rgb;
  fixedError+=luma(abs(previous.SampleLevel(linearClamp,p,0).rgb-b));
  trackedError+=luma(abs(previous.SampleLevel(linearClamp,p+v,0).rgb-b));
 }
 return fixedError<=trackedError+.035;
}
WAVE
[numthreads(8,8,1)]
void compose(uint3 id:SV_DispatchThreadID){
 if(any(id.xy>=uint2(1920,1080)))return;
 float2 uv=(id.xy+.5)/size;
 Samples s=gatherPair(uv,false);
 float agreement=luma(abs(s.a-s.b));
 float3 projected=(s.a+s.b)*.5;
 float3 outv=projected;
 // Avoid all flow and blend-grid reads when visibility already determines the output.
 [branch] if(s.occluded>.5)outv=s.va>.5?s.a:s.b;
 else if(s.va*s.vb<.5 || agreement>.035){
  float4 flowUV=interpFlow(uv);
  s.f=previous.SampleLevel(linearClamp,uv+flowUV.xy,0).rgb;
  s.g=current.SampleLevel(linearClamp,uv+flowUV.zw,0).rgb;
 float2 coord=clamp(uv*float2(208,120)-.5,0,float2(207,119));
 uint2 a=uint2(coord),b=min(a+1,uint2(207,119));float2 f=coord-a;
 float4 w=lerp(lerp(getW(a),getW(uint2(b.x,a.y)),f.x),lerp(getW(uint2(a.x,b.y)),getW(b),f.x),f.y);
 outv=lerp(s.a,s.b,s.vb)*w.x+lerp(s.b,s.a,s.va)*w.y+s.f*w.z+s.g*w.w+(s.p+s.q)*(.5*saturate(1-dot(w,float4(1,1,1,1))));
  if(s.va*s.vb>.5){
   // Compare support for the two warped colors before committing to an edge average.
   float da=luma(abs(s.f-s.a)),db=luma(abs(s.g-s.b));
   float asymmetric=smoothstep(.08,.30,abs(da-db))*smoothstep(.08,.28,agreement)*s.edge;
   float3 preferred=da<db?s.a:s.b;
   float trust=1-smoothstep(.035,.15,agreement);
   outv=lerp(outv,lerp(projected,preferred,.45*asymmetric),max(trust,.88*s.edge));
  }
 }
 // If only one projected endpoint hits a stationary overlay, restore from its peer.
 [branch] if(agreement>.08 && s.occluded<.5 && max(luma(s.a),luma(s.b))>.76){
  float2 a=uv+.5*s.velocity,b=uv-.5*s.velocity;
  bool ha=luma(s.a)>.76 && luma(abs(s.a-current.SampleLevel(linearClamp,a,0).rgb))<.002;
  bool hb=luma(s.b)>.76 && luma(abs(s.b-previous.SampleLevel(linearClamp,b,0).rgb))<.002;
  if(ha!=hb && screenLocked(ha?a:b,s.velocity))outv=ha?s.b:s.a;
 }
 [branch] if(luma(abs(s.p-s.q))<.002 && luma(s.q)>.76){
  if(screenLocked(uv,s.velocity))outv=s.q;
 }
 result[id.xy]=float4(saturate(outv),1);
}
