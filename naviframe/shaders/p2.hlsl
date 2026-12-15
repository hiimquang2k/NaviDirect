cbuffer Slots:register(b0){uint inputBase;uint outputBase;}
// RGBx half input. Four output channels per thread, stride 2, no padding.
// In-memory weights are pretransposed to [tap][rgb][out] once at load.
cbuffer Sizes:register(b1){uint4 dims;}
RWByteAddressBuffer mem:register(u0);
#ifndef SOFTWARE
[WaveSize(32)]
#endif
[numthreads(8,8,1)]
void main(uint3 tid:SV_DispatchThreadID){
 if(any(tid.xy>=dims.xy))return;
 uint oc=tid.z*4;
 float4 acc=asfloat(mem.Load4(1024+oc*4));
 [unroll]for(uint t=0;t<4;t++){
  uint2 p=tid.xy*2+uint2(t%2,t/2);
  half4 rgb=mem.Load<half4>(inputBase+(480*p.y+p.x)*8);
  [unroll]for(uint c=0;c<3;c++){
   half4 w=mem.Load<half4>(((3*t+c)*32+oc)*2);
#if PACKED
   half4 product=w*rgb[c];
   acc+=float4(product);
#else
   acc+=float4(w)*float(rgb[c]);
#endif
  }
 }
 float4 y=max(acc,acc*0.2f);
 mem.Store<half4>(2097152+(((tid.y+1)*242+tid.x+1)*32+oc)*2,half4(y));
}
