// HUD path: interpolate the game's HUD-free frame, then put the HUD of the newest real frame back on top.
Texture2D<float4> first:register(t0);   // clean: the game's HUD-free frame. merge: the finished frame
Texture2D<float4> clean:register(t1);
Texture2D<float4> middle:register(t2);  // generated scenery
RWTexture2D<float4> target:register(u0);
[numthreads(8,8,1)]
void convert(uint3 id:SV_DispatchThreadID){
 if(all(id.xy<uint2(1920,1080)))target[id.xy]=float4(saturate(first[id.xy].rgb),1);
}
[numthreads(8,8,1)]
void merge(uint3 id:SV_DispatchThreadID){
 if(any(id.xy>=uint2(1920,1080)))return;
 float3 full=first[id.xy].rgb,d=full-clean[id.xy].rgb,g=middle[id.xy].rgb;
 float m=max(abs(d.r),max(abs(d.g),abs(d.b)));
 float k=smoothstep(2./255,12./255,m);
 target[id.xy]=float4(saturate(lerp(g+(m>1.5/255?d:0),full,k)),1);
}
