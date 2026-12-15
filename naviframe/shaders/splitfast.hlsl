// Each of nine Wave32 waves handles one kernel position.
// Inputs and partial sums use float. Filter coefficients are packed half.
#include "flowfast.hlsl"
groupshared float4 sums[9*64*ROWS];
#ifndef SOFTWARE
[WaveSize(32)]
#endif
[numthreads(288,1,1)]
void split(uint3 group:SV_GroupID,uint tid:SV_GroupIndex){
 uint tap=tid/32,lane=tid%32;
 uint o=group.z*32+(lane/8)*8;
 uint2 origin=group.xy*uint2(4,2*ROWS);
 int2 p=int2(origin+uint2(lane%4,(lane/4)%2)+uint2(tap%3,tap/3))-1;
 float4 lo[ROWS],hi[ROWS];
 [unroll]for(uint j=0;j<ROWS;j++){lo[j]=0;hi[j]=0;}
 [loop]for(uint c=0;c<cin;c+=8){
  [unroll]for(uint r=0;r<8;r+=4){
   float4 v[ROWS];
   [unroll]for(uint j=0;j<ROWS;j++){
    int y=p.y+2*j;
    v[j]=0;
    if(p.x>=0&&p.x<int(iw)&&y>=0&&y<int(ih))v[j]=load4(src+(y*iw+p.x)*cin+c+r);
   }
   [unroll]for(uint k=0;k<4;k++){
    uint offset=(tap*cin+c+r+k)*cout+o;
    float4 a=weight4(offset),b=weight4(offset+4);
    [unroll]for(uint j=0;j<ROWS;j++){lo[j]+=a*v[j][k];hi[j]+=b*v[j][k];}
   }
  }
 }
 [unroll]for(uint j=0;j<ROWS;j++){
  uint i=(tap*ROWS+j)*64+lane;
  sums[i]=lo[j];sums[i+32]=hi[j];
 }
 GroupMemoryBarrierWithGroupSync();
 if(tid<64*ROWS){
  uint2 q=origin+uint2(tid%4,(tid/4)%2+2*(tid/64));
  if(all(q<uint2(ow,oh))){
   uint channel=group.z*32+((tid%32)/8)*8+((tid/32)%2)*4;
   float4 a=load4(bias+channel);
   [unroll]for(uint k=0;k<9;k++)a+=sums[k*64*ROWS+tid];
   uint i=(q.y*ow+q.x)*cout+channel;
   if(mode==2)a+=load4(src+i);
   write4(dst+i,max(a,a*.2f));
  }
 }
}
