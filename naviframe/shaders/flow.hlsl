// Indices are FP32 elements. All tensor channels padded to a multiple of 4.
cbuffer Node:register(b0){
 uint src,dst,iw,ih;
 uint ow,oh,cin,cout;
 uint weights,bias,mode,scale;
 uint base,prev,flow,validH;
}
RWByteAddressBuffer mem:register(u0);
float4 load4(uint i){return asfloat(mem.Load4(4*i));}
float val(uint i){return asfloat(mem.Load(4*i));}
void write4(uint i,float4 x){mem.Store4(4*i,asuint(x));}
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
    float4 m=load4(weights+((t*cin+c+k)*cout+o));
    [unroll]for(uint j=0;j<4;j++)acc[j]+=v[j][k]*m;
   }
  }
 }
 [unroll]for(uint j=0;j<4;j++)if(x+j<ow){
  uint q=(y*ow+x+j)*cout+o;
  float4 a=acc[j];
  if(mode==2)a+=load4(src+q);
  write4(dst+q,max(a,a*.2f));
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
  float4 v=load4(src+(id.y*iw+id.x)*cin+c);
  [unroll]for(uint k=0;k<4;k++)
   [unroll]for(uint j=0;j<4;j++)a[j]+=v[k]*load4(weights+((j*cin+c+k)*cout+o));
 }
 [unroll]for(uint j=0;j<4;j++){
  uint pixel=(2*id.y+j/2)*ow+2*id.x+j%2;
  write4(dst+pixel*cout+o,mode==3?max(a[j],a[j]*.2f):a[j]);
 }
}
float sample1(uint start,uint pitch,uint channels,uint ch,float2 coord,uint2 size){
 float2 p=clamp(coord,0,float2(size-1));uint2 a=uint2(p),b=min(a+1,size-1);
 float2 f=p-a;
 uint l=start+ch+(a.y*pitch+a.x)*channels;
 uint rx=(b.x-a.x)*channels,ry=(b.y-a.y)*pitch*channels;
 return lerp(lerp(val(l),val(l+rx),f.x),lerp(val(l+ry),val(l+rx+ry),f.x),f.y);
}
#ifndef SOFTWARE
[WaveSize(32)]
#endif
[numthreads(8,8,1)]
void refine(uint3 id:SV_DispatchThreadID){
 if(id.x>=ow||id.y>=oh)return;
 uint pixel=id.y*ow+id.x;
 float2 coord=(float2(id.xy)+.5f)/float(scale)-.5f;
 float4 motion;
 [unroll]for(uint c=0;c<4;c++)motion[c]=sample1(src,iw,16,c,coord,uint2(iw,ih))*scale;
 if(prev!=0)motion+=load4(prev+4*pixel);
 write4(flow+4*pixel,motion);
 if(mode==6)return;
 uint q=dst+pixel*32;
 [loop]for(uint c=0;c<18;c++){
  bool second=(c>=3&&c<6)||c>=12;
  float2 p=float2(id.xy)+(second?motion.zw:motion.xy);
  mem.Store(4*(q+c),asuint(sample1(base,ow,20,c,p,uint2(ow,validH))));
 }
 mem.Store(4*(q+18),asuint(.5f));
 [loop]for(uint c=0;c<9;c++)mem.Store(4*(q+19+c),asuint(sample1(src,iw,16,4+c,coord,uint2(iw,ih))));
 write4(q+28,motion*(scale==4?.5f:1.f));
}
#ifndef SOFTWARE
[WaveSize(32)]
#endif
[numthreads(8,8,1)]
void pool(uint3 id:SV_DispatchThreadID){
 if(id.x>=ow||id.y>=oh)return;
 uint a=src+(id.y*2*iw+2*id.x)*32+id.z*4;
 write4(dst+(id.y*ow+id.x)*32+id.z*4,(load4(a)+load4(a+32)+load4(a+iw*32)+load4(a+iw*32+32))*.25f);
}
