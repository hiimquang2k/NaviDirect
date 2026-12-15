// Game depth and motion to the fixed 1280x720 inputs of NaviFrame 2.x.
// Depth stays inverted (near is large). Motion becomes a fraction of the screen.
Texture2D<float> depth:register(t0);
Texture2D<float2> mv:register(t1);
RWTexture2D<float> z:register(u0);
RWTexture2D<float2> vel:register(u1);
cbuffer P:register(b0){uint2 size;float2 scale;uint reverseDepth;}
[numthreads(8,8,1)]
void main(uint3 tid:SV_DispatchThreadID){
 uint2 xy=tid.xy;if(any(xy>=uint2(1280,720)))return;
#ifdef EXACT720
 uint2 p=xy;
#else
 uint2 p=min(uint2((xy+.5)*float2(size)/float2(1280,720)),size-1);
#endif
 float d=depth.Load(int3(p,0));z[xy]=reverseDepth?1-d:d;
 float2 v=mv.Load(int3(p,0))*scale;
 vel[xy]=all(isfinite(v))?v:float2(0,0);
}
