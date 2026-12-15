// NaviFrame 2.9 flow kernels. Same weights, bias, residual and activation as 2.4.
// Inputs are read once per group into shared memory. Each weight is read by one lane of a
// quad and passed to the other three. All reads are issued up front, so there is one wait.
// KIND 0: 2x2 stride-2 convolution, 1: 3x3 convolution, 2: 2x2 transposed convolution.
// CI/CO channels, Q output quads per group, S shares of the tap and input list, N inputs each.
cbuffer Node:register(b0){
 uint src,dst,iw,ih;
 uint ow,oh,cin,cout;
 uint weights,bias,mode,scale;
 uint base,prev,flow,validH;
}
RWByteAddressBuffer mem:register(u0);
half4 wh(uint2 w){return asfloat16(uint16_t4(uint16_t(w.x),uint16_t(w.x>>16),uint16_t(w.y),uint16_t(w.y>>16)));}
#if KIND==0
#define TW 8
#define TH (2*ROWS)
#define OUTS 1
#elif KIND==1
#define TW 6
#define TH (ROWS+2)
#define OUTS 1
#else
#define TW 4
#define TH ROWS
#define OUTS 4
#endif
#define LANES (4*Q)
#define THREADS (LANES*S*OUTS)
#define IN_SIZE (TW*TH*CI/4)
#define SUM_SIZE (THREADS*ROWS)
#if IN_SIZE>SUM_SIZE
groupshared float4 tile[IN_SIZE];
#else
groupshared float4 tile[SUM_SIZE];
#endif
#ifndef SOFTWARE
[WaveSize(32)]
#endif
[numthreads(THREADS,1,1)]
void share(uint3 group:SV_GroupID,uint tid:SV_GroupIndex){
 const uint lane=tid%LANES,part=(tid/LANES)%S,corner=tid/(LANES*S);
 const uint x=lane%4,o=group.z*4*Q+(lane/4)*4,safeO=min(o,CO-4);uint j,n;
#if KIND==0
 const int2 first=int2(group.xy*uint2(8,2*ROWS));
#elif KIND==1
 const int2 first=int2(group.xy*uint2(4,ROWS))-1;
#else
 const int2 first=int2(group.xy*uint2(4,ROWS));
#endif
 [loop]for(uint i=tid;i<IN_SIZE;i+=THREADS){
  const uint pix=i/(CI/4),ch=i%(CI/4);
  const int2 p=first+int2(pix%TW,pix/TW);
  float4 z=0;
  if(all(p>=0)&&all(p<int2(iw,ih)))z=asfloat(mem.Load4(4*(src+(p.y*iw+p.x)*CI+4*ch)));
  tile[ch*TW*TH+pix]=z;
 }
 uint2 w[N/4];
 [unroll]for(n=0;n<N/4;n++)w[n]=mem.Load2(4*weights+2*(((corner*CI+part*N)+4*n+x)*CO+safeO));
 GroupMemoryBarrierWithGroupSync();
 float4 a[ROWS];
 [unroll]for(j=0;j<ROWS;j++)a[j]=0;
 [unroll]for(n=0;n<N;n+=4){
  const uint k=part*N+n,t=k/CI,ch=(k%CI)/4;
  float4 v[ROWS];
  [unroll]for(j=0;j<ROWS;j++){
#if KIND==0
   v[j]=tile[ch*TW*TH+(2*j+t/2)*TW+2*x+t%2];
#elif KIND==1
   v[j]=tile[ch*TW*TH+(j+t/3)*TW+x+t%3];
#else
   v[j]=tile[ch*TW*TH+j*TW+x];
#endif
  }
  [unroll]for(uint e=0;e<4;e++){
   const half4 f=wh(QuadReadLaneAt(w[n/4],e));
   [unroll]for(j=0;j<ROWS;j++)a[j]+=float4(f)*v[j][e];
  }
 }
 GroupMemoryBarrierWithGroupSync();
 [unroll]for(j=0;j<ROWS;j++)tile[((corner*ROWS+j)*S+part)*LANES+lane]=a[j];
 GroupMemoryBarrierWithGroupSync();
 if(part==0&&o<CO){
  const float4 b=asfloat(mem.Load4(4*(bias+o)));
  [unroll]for(j=0;j<ROWS;j++){
#if KIND==2
   const uint2 q=(group.xy*uint2(4,ROWS)+uint2(x,j))*2+uint2(corner%2,corner/2);
#else
   const uint2 q=group.xy*uint2(4,ROWS)+uint2(x,j);
#endif
   if(all(q<uint2(ow,oh))){
    float4 s=b;
    [unroll]for(uint k=0;k<S;k++)s+=tile[((corner*ROWS+j)*S+k)*LANES+lane];
    const uint at=(q.y*ow+q.x)*CO+o;
#if KIND==1
    if(mode==2)s+=asfloat(mem.Load4(4*(src+at)));
#endif
#if KIND==2
    if(mode==3)
#endif
    s=max(s,s*.2f);
    mem.Store4(4*(dst+at),asuint(s));
   }
  }
 }
}
