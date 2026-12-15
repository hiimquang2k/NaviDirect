// NaviFrame 2.7 flow kernels. Same weights and arithmetic as 2.4, reorganised so the longest
// chain of dependent memory waits in a group is short. Each Wave32 wave sums one kernel tap
// and one share of the input channels, then the partial sums are added in shared memory.
// KIND 0: 2x2 stride-2 convolution, 1: 3x3 convolution, 2: 2x2 transposed convolution.
cbuffer Node:register(b0){
 uint src,dst,iw,ih;
 uint ow,oh,cin,cout;
 uint weights,bias,mode,scale;
 uint base,prev,flow,validH;
}
RWByteAddressBuffer mem:register(u0);
// This driver turns Load<half4> into four 16-bit reads. Read whole words and unpack instead.
float4 unpack2(uint2 w){return float4(f16tof32(w.x),f16tof32(w.x>>16),f16tof32(w.y),f16tof32(w.y>>16));}
#if KIND==0
#define TAPS 4
#elif KIND==1
#define TAPS 9
#else
#define TAPS 1
#endif
#define WAVES (TAPS*PARTS)
groupshared float4 sums[WAVES*64];
#ifndef SOFTWARE
[WaveSize(32)]
#endif
[numthreads(32*WAVES,1,1)]
void fan(uint3 group:SV_GroupID,uint tid:SV_GroupIndex){
 const uint wave=tid/32,lane=tid%32,tap=wave%TAPS,part=wave/TAPS;
 const uint2 origin=group.xy*uint2(4,2),q=origin+uint2(lane%4,(lane/4)%2);
 const uint o=group.z*32+(lane/8)*8,safeO=min(o,cout-8);
#if KIND==0
 const int2 p=int2(q*2+uint2(tap%2,tap/2));const uint wt=tap;
#elif KIND==1
 const int2 p=int2(q+uint2(tap%3,tap/3))-1;const uint wt=tap;
#else
 const int2 p=int2(q/2);const uint wt=(q.y%2)*2+q.x%2;
#endif
 const bool inside=all(p>=0)&&all(p<int2(iw,ih))&&all(q<uint2(ow,oh))&&o<cout;
 const uint at=4*(src+(uint(max(p.y,0))*iw+uint(max(p.x,0)))*cin);
 float4 lo=0,hi=0;
 if(inside){
  [loop]for(uint c=part*STEP;c<cin;c+=STEP*PARTS){
   // Issue every read of the iteration before using any of them.
   float4 v[STEP/4];uint4 m[STEP];uint i;
   [unroll]for(i=0;i<STEP/4;i++)v[i]=asfloat(mem.Load4(at+4*min(c+4*i,cin-4)));
   [unroll]for(i=0;i<STEP;i++){
    m[i]=mem.Load4(4*weights+2*((wt*cin+min(c+i,cin-1))*cout+safeO));
   }
   [unroll]for(i=0;i<STEP;i++){
    float f=c+(i&~3u)<cin?v[i/4][i%4]:0;
    lo+=unpack2(m[i].xy)*f;hi+=unpack2(m[i].zw)*f;
   }
  }
 }
 sums[wave*64+lane]=lo;sums[wave*64+32+lane]=hi;
 GroupMemoryBarrierWithGroupSync();
#if WAVES==1
 if(tid<32){
  [unroll]for(uint h=0;h<2;h++){
   const uint id=h*32+tid;
#else
 if(tid<64){{
   const uint id=tid;
#endif
   const uint l=id%32,ch=group.z*32+(l/8)*8+(id/32)*4;
   const uint2 r=origin+uint2(l%4,(l/4)%2);
   if(all(r<uint2(ow,oh))&&ch<cout){
    float4 x=asfloat(mem.Load4(4*(bias+ch)));
    [unroll]for(uint k=0;k<WAVES;k++)x+=sums[k*64+id];
    const uint i=(r.y*ow+r.x)*cout+ch;
#if KIND==1
    if(mode==2)x+=asfloat(mem.Load4(4*(src+i)));
#endif
#if KIND==2
    if(mode==3)
#endif
    x=max(x,x*.2f);
    mem.Store4(4*(dst+i),asuint(x));
   }
  }
 }
}
