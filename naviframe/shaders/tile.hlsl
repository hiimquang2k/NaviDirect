// Each group produces 8x16 pixels and all 32 channels.
// Wave groups share a 10x18 halo, with channel pairs in separate planes.
cbuffer Sizes:register(b1){uint4 dims;}
RWByteAddressBuffer mem:register(u0);
groupshared half2 tile[16*180];
#ifndef SOFTWARE
[WaveSize(32)]
#endif
[numthreads(128,1,1)]
void main(uint3 gid:SV_GroupID,uint lane:SV_GroupIndex){
 uint2 origin=gid.xy*uint2(8,16);
 // Four cooperating lanes per pixel load eight FP16 channels each.
 for(uint n=lane;n<720;n+=128){
  uint px=n/4, pair=(n%4)*4;
  uint2 xy=origin+uint2(px%10,px/10);
  uint src=INPUT+(xy.y*242+xy.x)*64+pair*4;
  bool valid=all(xy<dims.xy+2);
  [unroll]for(uint i=0;i<4;i++){
   half2 v=0;
   if(valid)v=mem.Load<half2>(src+4*i);
   tile[(pair+i)*180+px]=v;
  }
 }
 GroupMemoryBarrierWithGroupSync();
 uint oc=(lane/32)*8;
 uint2 local=uint2(lane%8,(lane/8)%4);
 float4 lo[4],hi[4];
 [unroll]for(uint j=0;j<4;j++){
  lo[j]=asfloat(mem.Load4(WEIGHTS+18432+oc*4));
  hi[j]=asfloat(mem.Load4(WEIGHTS+18448+oc*4));
 }
 [loop]for(uint t=0;t<9;t++){
  uint base=(local.y+t/3)*10+local.x+t%3;
  [loop]for(uint c=0;c<32;c+=4){
   [unroll]for(uint k=0;k<4;k+=2){
    half2 x[4];
    [unroll]for(uint j=0;j<4;j++)x[j]=tile[(c+k)/2*180+base+j*40];
    [unroll]for(uint m=0;m<2;m++){
     uint addr=WEIGHTS+((t*32+c+k+m)*32+oc)*2;
     half4 a=mem.Load<half4>(addr),b=mem.Load<half4>(addr+8);
     [unroll]for(uint j=0;j<4;j++){
#if PACKED
      lo[j]+=float4(a*x[j][m]); hi[j]+=float4(b*x[j][m]);
#else
      lo[j]+=float4(a)*float(x[j][m]); hi[j]+=float4(b)*float(x[j][m]);
#endif
     }
    }
   }
  }
 }
 [unroll]for(uint j=0;j<4;j++){
  uint2 q=origin+local+uint2(0,j*4);
  if(all(q<dims.xy)){
   uint dst=OUTPUT+(((q.y+1)*242+q.x+1)*32+oc)*2;
   mem.Store<half4>(dst,half4(max(lo[j],lo[j]*0.2f)));
   mem.Store<half4>(dst+8,half4(max(hi[j],hi[j]*0.2f)));
  }
 }
}
