// NaviFrame 2.10 feature extraction. Same weights, layout and rounding points as the 2.0 branch.
// Tiles of 4x4 pixels. Each weight is read by one lane of a quad and shared with the other three.
cbuffer Slots:register(b0){uint inputBase;uint outputBase;}
cbuffer Sizes:register(b1){uint4 dims;}
RWByteAddressBuffer mem:register(u0);
half4 wh(uint2 w){return asfloat16(uint16_t4(uint16_t(w.x),uint16_t(w.x>>16),uint16_t(w.y),uint16_t(w.y>>16)));}
#ifndef SOFTWARE
#define WAVE [WaveSize(32)]
#else
#define WAVE
#endif
#ifdef STEM
// 2x2 stride 2, RGB to 32 channels.
WAVE
[numthreads(32,1,1)]
void stem(uint3 group:SV_GroupID,uint lane:SV_GroupIndex){
 const uint x=lane%4,o=(lane/4)*4;uint j,n;
 uint2 w[3],c[16];
 [unroll]for(n=0;n<3;n++)w[n]=mem.Load2(((4*n+x)*32+o)*2);
 [unroll]for(n=0;n<16;n++){
  const uint2 p=(group.xy*4+uint2(x,n/4))*2+uint2(n%2,(n/2)%2);
  c[n]=mem.Load2(inputBase+(480*p.y+p.x)*8);
 }
 const float4 b=asfloat(mem.Load4(1024+o*4));
 float4 a[4];
 [unroll]for(j=0;j<4;j++)a[j]=b;
 [unroll]for(n=0;n<12;n++){
  const half4 f=wh(QuadReadLaneAt(w[n/4],n%4));
  [unroll]for(j=0;j<4;j++)a[j]+=float4(f)*float(wh(c[j*4+n/3])[n%3]);
 }
 [unroll]for(j=0;j<4;j++){
  const uint2 q=group.xy*4+uint2(x,j);
  if(all(q<dims.xy))mem.Store<half4>(2097152+(((q.y+1)*242+q.x+1)*32+o)*2,half4(max(a[j],a[j]*.2f)));
 }
}
#endif
#ifdef BODY
// 3x3, 32 to 32 channels. Three waves take 96 of the 288 tap and channel pairs each.
#define S 3
#define N 96
groupshared float4 tile[384];
WAVE
[numthreads(96,1,1)]
void body(uint3 group:SV_GroupID,uint tid:SV_GroupIndex){
 const uint lane=tid%32,part=tid/32,x=lane%4,o=(lane/4)*4;uint j,n;
 [unroll]for(n=0;n<3;n++){
  const uint i=tid+96*n,pix=i/8,ch=i%8;
  // The stored planes have a one pixel border, so these are already shifted by one.
  const uint2 p=group.xy*4+uint2(pix%6,pix/6);
  float4 z=0;
  if(all(p<dims.xy+2))z=float4(wh(mem.Load2(INPUT+(p.y*242+p.x)*64+ch*8)));
  tile[ch*36+pix]=z;
 }
 uint2 w[N/4];
 [unroll]for(n=0;n<N/4;n++)w[n]=mem.Load2(WEIGHTS+((part*N+4*n+x)*32+o)*2);
 GroupMemoryBarrierWithGroupSync();
 float4 a[4];
 [unroll]for(j=0;j<4;j++)a[j]=0;
 [unroll]for(n=0;n<N;n+=4){
  const uint k=part*N+n,t=k/32,ch=(k%32)/4;
  float4 v[4];
  [unroll]for(j=0;j<4;j++)v[j]=tile[ch*36+(j+t/3)*6+x+t%3];
  [unroll]for(uint e=0;e<4;e++){
   const half4 f=wh(QuadReadLaneAt(w[n/4],e));
   [unroll]for(j=0;j<4;j++)a[j]+=float4(f)*v[j][e];
  }
 }
 GroupMemoryBarrierWithGroupSync();
 [unroll]for(j=0;j<4;j++)tile[j*96+tid]=a[j];
 GroupMemoryBarrierWithGroupSync();
 if(part==0){
  const float4 b=asfloat(mem.Load4(WEIGHTS+18432+o*4));
  [unroll]for(j=0;j<4;j++){
   const uint2 q=group.xy*4+uint2(x,j);
   if(all(q<dims.xy)){
    const float4 s=b+tile[j*96+lane]+tile[j*96+32+lane]+tile[j*96+64+lane];
    mem.Store<half4>(OUTPUT+(((q.y+1)*242+q.x+1)*32+o)*2,half4(max(s,s*.2f)));
   }
  }
 }
}
#endif
#ifdef TIP
// 2x2 transposed, 32 to 6 channels. One wave per output corner, all weights read up front.
groupshared float4 feat[8*64];
WAVE
[numthreads(128,1,1)]
void tip(uint3 group:SV_GroupID,uint tid:SV_GroupIndex){
 const uint2 origin=group.xy*8;const uint tap=tid/32,lane=tid%32;uint j,n;
 [unroll]for(n=0;n<4;n++){
  const uint i=tid+128*n,p=i/8,ch=i%8;const uint2 q=origin+uint2(p%8,p/8);
  float4 v=0;
  if(all(q<dims.xy))v=float4(wh(mem.Load2(8388608+((q.y+1)*242+q.x+1)*64+ch*8)));
  feat[ch*64+p]=v;
 }
 // Lanes in a quad split the 32 input channels.
 uint3 w[8];
 [unroll]for(n=0;n<8;n++)w[n]=mem.Load3(57344+(tap*32+4*n+lane%4)*16);
 float4 a[2];float2 b[2];
 a[0]=a[1]=asfloat(mem.Load4(57344+2048));b[0]=b[1]=asfloat(mem.Load2(57344+2064));
 GroupMemoryBarrierWithGroupSync();
 [unroll]for(n=0;n<32;n+=4){
  float4 v[2];
  [unroll]for(j=0;j<2;j++)v[j]=feat[(n/4)*64+lane+32*j];
  [unroll]for(uint e=0;e<4;e++){
   const uint3 u=QuadReadLaneAt(w[n/4],e);
   const half4 f=wh(u.xy);const half2 g=asfloat16(uint16_t2(uint16_t(u.z),uint16_t(u.z>>16)));
   [unroll]for(j=0;j<2;j++){a[j]+=float4(f)*v[j][e];b[j]+=float2(g)*v[j][e];}
  }
 }
 [unroll]for(j=0;j<2;j++){
  const uint2 q=origin+uint2(lane%8,lane/8+j*4);
  if(all(q<dims.xy)){
   const uint2 xy=q*2+uint2(tap%2,tap/2);const uint at=outputBase+(xy.y*480+xy.x)*12;
   mem.Store<half4>(at,half4(a[j]));mem.Store<half2>(at+8,half2(b[j]));
  }
 }
}
#endif
