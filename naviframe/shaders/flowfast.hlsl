// Indices are FP32 elements. All tensor channels padded to a multiple of 4.
cbuffer Node:register(b0){
 uint src,dst,iw,ih;
 uint ow,oh,cin,cout;
 uint weights,bias,mode,scale;
 uint base,prev,flow,validH;
}
RWByteAddressBuffer mem:register(u0);
// This driver turns Load<half4> into four 16-bit reads. Read whole words and unpack instead.
float4 unpack2(uint2 w){return float4(f16tof32(w.x),f16tof32(w.x>>16),f16tof32(w.y),f16tof32(w.y>>16));}
float4 load4(uint i){return asfloat(mem.Load4(4*i));}
float val(uint i){return asfloat(mem.Load(4*i));}
void write4(uint i,float4 x){mem.Store4(4*i,asuint(x));}

// All offsets are expressed in 4-byte units. FP16 arrays pack pairs from that base.
float4 weight4(uint q){return unpack2(mem.Load2(4*weights+2*q));}
float4 feature(uint q){
#if SMALL
 if(mode!=4)return load4(src+q);
 return float4(mem.Load<half4>(4*src+2*q));
#else
 return load4(src+q);
#endif
}
void storeFeature(uint q,float4 v){
#if SMALL
 if(mode!=3)write4(dst+q,v);
 else mem.Store<half4>(4*dst+2*q,half4(v));
#else
 write4(dst+q,v);
#endif
}
#ifndef SOFTWARE
[WaveSize(32)]
#endif
[numthreads(8,4,1)]
void conv(uint3 id:SV_DispatchThreadID){
 // Reuse each weight vector across four horizontal positions.
 uint x=id.x*4,y=id.y,o=id.z*4;
 if(x>=ow||y>=oh)return;
 float4 acc[4];
 [unroll]for(uint j=0;j<4;j++)acc[j]=load4(bias+o);
 [loop]for(uint t=0;t<(mode==0?4:9);t++){
  int dx=mode==0?int(t%2):int(t%3)-1;
  int sy=mode==0?int(y*2+t/2):int(y+t/3)-1;
  if(sy<0||sy>=int(ih))continue;
  [loop]for(uint c=0;c<cin;c+=4){
   float4 v[4];
   [unroll]for(uint j=0;j<4;j++){
    int sx=int((x+j)*(mode==0?2:1))+dx;
    v[j]=0;
    if(sx>=0&&sx<int(iw))v[j]=load4(src+(sy*iw+sx)*cin+c);
   }
   [unroll]for(uint k=0;k<4;k++){
    float4 m=weight4((t*cin+c+k)*cout+o);
    [unroll]for(uint j=0;j<4;j++)acc[j]+=v[j][k]*m;
   }
  }
 }
 [unroll]for(uint j=0;j<4;j++)if(x+j<ow){
  uint q=(y*ow+x+j)*cout+o;
  float4 a=acc[j];
  if(mode==2)a+=load4(src+q);
  storeFeature(q,max(a,a*.2f));
 }
}
#ifndef SOFTWARE
[WaveSize(32)]
#endif
[numthreads(8,4,1)]
void up(uint3 id:SV_DispatchThreadID){
 if(id.x>=iw||id.y>=ih)return;
 uint o=id.z*4;
 float4 a[4];
 [unroll]for(uint j=0;j<4;j++)a[j]=load4(bias+o);
 [loop]for(uint c=0;c<cin;c+=4){
  float4 v=feature((id.y*iw+id.x)*cin+c);
  [unroll]for(uint k=0;k<4;k++)
   [unroll]for(uint j=0;j<4;j++)a[j]+=v[k]*weight4((j*cin+c+k)*cout+o);
 }
 [unroll]for(uint j=0;j<4;j++){
  uint pixel=(2*id.y+j/2)*ow+2*id.x+j%2;
  if(mode==3)storeFeature(pixel*cout+o,max(a[j],a[j]*.2f));else write4(dst+pixel*cout+o,a[j]);
 }
}

// One wave owns 8x4 spatial outputs x 32 channels. Each lane handles
// four vertical samples x eight adjacent channels. A 10x6 patch supplies
// the full 3x3 footprint. Load 16 channels per iteration including tails.
groupshared float4 patchData[4*60];
#ifndef SOFTWARE
[WaveSize(32)]
#endif
[numthreads(32,1,1)]
void tiled(uint3 group:SV_GroupID,uint lane:SV_GroupIndex){
 uint2 origin=group.xy*uint2(8,4);
 uint x=lane%8,o=group.z*32+(lane/8)*8;
 uint safeO=min(o,cout-8);
 float4 lo[4],hi[4];
 [unroll]for(uint j=0;j<4;j++){
  lo[j]=load4(bias+safeO);hi[j]=load4(bias+safeO+4);
 }
 [loop]for(uint chunk=0;chunk<cin;chunk+=16){
  GroupMemoryBarrierWithGroupSync();
  [unroll]for(uint i=0;i<8;i++){
   uint id=i*32+lane,px=id/4,plane=id%4;
   int2 pos=int2(origin)+int2(px%10,px/10)-1;
   uint c=chunk+plane*4;
   float4 v=0;
   if(all(pos>=0)&&all(pos<int2(iw,ih))&&c<cin)v=feature((pos.y*iw+pos.x)*cin+c);
   if(px<60)patchData[plane*60+px]=v;
  }
  GroupMemoryBarrierWithGroupSync();
  [loop]for(uint t=0;t<9;t++){
   uint q=x+t%3+(t/3)*10;
   [loop]for(uint b=0;b<min(4u,(cin-chunk)/4);b++){
    float4 v[4];
    [unroll]for(uint j=0;j<4;j++)v[j]=patchData[b*60+q+j*10];
    [unroll]for(uint k=0;k<4;k++){
     uint wi=(t*cin+chunk+4*b+k)*cout+safeO;
     float4 a=weight4(wi),d=weight4(wi+4);
     [unroll]for(uint j=0;j<4;j++){
      lo[j]+=a*v[j][k];hi[j]+=d*v[j][k];
     }
    }
   }
  }
 }
 [unroll]for(uint j=0;j<4;j++){
  uint2 loc=origin+uint2(x,j);
  if(all(loc<uint2(ow,oh))&&o<cout){
   uint q=(loc.y*ow+loc.x)*cout+o;
   if(mode==2){lo[j]+=feature(q);hi[j]+=feature(q+4);}
   storeFeature(q,max(lo[j],lo[j]*.2f));storeFeature(q+4,max(hi[j],hi[j]*.2f));
  }
 }
}
