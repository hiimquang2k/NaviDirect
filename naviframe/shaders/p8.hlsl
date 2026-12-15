cbuffer Slots:register(b0){uint inputBase;uint outputBase;}
// One 8x8 tile of 32-channel features feeds four 8x8 subpixel planes.
// The four waves share the same input through LDS. Each output has six channels.
cbuffer Sizes:register(b1){uint4 dims;}
RWByteAddressBuffer mem:register(u0);
groupshared half4 features[8*64];
#ifndef SOFTWARE
[WaveSize(32)]
#endif
[numthreads(128,1,1)]
void main(uint3 gid:SV_GroupID,uint lane:SV_GroupIndex){
 uint2 origin=gid.xy*8;
 [unroll]for(uint i=0;i<4;i++){
  uint n=lane+128*i,p=n/8,c=n%8;
  uint2 q=origin+uint2(p%8,p/8);
  half4 v=0;
  if(all(q<dims.xy))v=mem.Load<half4>(8388608+((q.y+1)*242+q.x+1)*64+c*8);
  features[c*64+p]=v;
 }
 GroupMemoryBarrierWithGroupSync();
 uint tap=lane/32;
 float4 a[2];float2 b[2];
 [unroll]for(uint j=0;j<2;j++){
  a[j]=asfloat(mem.Load4(57344+2048));
  b[j]=asfloat(mem.Load2(57344+2064));
 }
 [loop]for(uint c=0;c<32;c+=4){
  half4 x=features[(c/4)*64+lane%32],y=features[(c/4)*64+lane%32+32];
  [unroll]for(uint k=0;k<4;k++){
   uint addr=57344+(tap*32+c+k)*16;
   float4 m=float4(mem.Load<half4>(addr));
   float2 n=float2(mem.Load<half2>(addr+8));
   a[0]+=m*float(x[k]); b[0]+=n*float(x[k]);
   a[1]+=m*float(y[k]); b[1]+=n*float(y[k]);
  }
 }
 [unroll]for(uint j=0;j<2;j++){
  uint2 q=origin+uint2(lane%8,(lane%32)/8+j*4);
  if(all(q<dims.xy)){
   uint2 xy=q*2+uint2(tap%2,tap/2);
   uint dst=outputBase+(xy.y*480+xy.x)*12;
   mem.Store<half4>(dst,half4(a[j]));
   mem.Store<half2>(dst+8,half2(b[j]));
  }
 }
}
