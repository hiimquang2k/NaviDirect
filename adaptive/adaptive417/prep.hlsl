// Converts game inputs to the layout the model was built for, or upscales plainly.
cbuffer K:register(b0){uint2 size;uint2 src;float2 scale;uint invert;uint pad;float2 uvScale;float2 uvMax;}
Texture2D<float4> color:register(t0);Texture2D<float> depth:register(t1);Texture2D<float2> motion:register(t2);
RWTexture2D<float4> outColor:register(u0);RWTexture2D<float> outDepth:register(u1);RWTexture2D<float2> outMotion:register(u2);
SamplerState linearClamp:register(s0);
[numthreads(8,8,1)] void convert(uint3 id:SV_DispatchThreadID){
 if(any(id.xy>=size))return;
 if(any(id.xy>=src)){outColor[id.xy]=0;outDepth[id.xy]=0;outMotion[id.xy]=0;return;}
 uint2 p=id.xy;
 float d=depth[p];
 outColor[id.xy]=color[p];
 outDepth[id.xy]=invert?1-d:d;
 outMotion[id.xy]=motion[p]*scale;
}
[numthreads(8,8,1)] void blit(uint3 id:SV_DispatchThreadID){
 if(any(id.xy>=size))return;
 outColor[id.xy]=color.SampleLevel(linearClamp,min((id.xy+.5)*uvScale,uvMax),0);
}
// SPDX-License-Identifier: GPL-2.0-or-later
