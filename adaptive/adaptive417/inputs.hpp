#pragma once
#include "convert.h"
#include "blit.h"
// Owns converted copies of the game inputs at the model's render size.
struct Inputs{
 static constexpr U slots=16,perSlot=6;
 ID3D12Device* dev=nullptr;U w=0,h=0,step=0;UINT64 count=0;
 ComPtr<ID3D12RootSignature> root;ComPtr<ID3D12PipelineState> convert,plain;ComPtr<ID3D12DescriptorHeap> heap;
 Resource color,depth,motion;
 // No retained game resource references. Slots rotate exactly as in 4.5.
 struct Binding { Pipeline::Key src[3]{}; bool converted=false; };
 Binding binding[slots]{};
 Pipeline::Key owned[3]{};
 UINT64 writes=0,hits=0,misses=0;
 D3D12_CPU_DESCRIPTOR_HANDLE cpuBase{};
 D3D12_GPU_DESCRIPTOR_HANDLE gpuBase{};
 struct K{U size[2],src[2];float scale[2];U invert,pad;float uvScale[2],uvMax[2];};
 static DXGI_FORMAT view(DXGI_FORMAT f){
  switch(f){
  case DXGI_FORMAT_R8G8B8A8_TYPELESS:return DXGI_FORMAT_R8G8B8A8_UNORM;
  case DXGI_FORMAT_B8G8R8A8_TYPELESS:return DXGI_FORMAT_B8G8R8A8_UNORM;
  case DXGI_FORMAT_B8G8R8X8_TYPELESS:return DXGI_FORMAT_B8G8R8X8_UNORM;
  case DXGI_FORMAT_R10G10B10A2_TYPELESS:return DXGI_FORMAT_R10G10B10A2_UNORM;
  case DXGI_FORMAT_R16_TYPELESS:return DXGI_FORMAT_R16_UNORM;
  case DXGI_FORMAT_R32G32_TYPELESS:return DXGI_FORMAT_R32G32_FLOAT;
  case DXGI_FORMAT_R32G32B32A32_TYPELESS:return DXGI_FORMAT_R32G32B32A32_FLOAT;
  case DXGI_FORMAT_R32G8X24_TYPELESS:case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:return DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
  case DXGI_FORMAT_R32_TYPELESS:case DXGI_FORMAT_D32_FLOAT:return DXGI_FORMAT_R32_FLOAT;
  case DXGI_FORMAT_R24G8_TYPELESS:case DXGI_FORMAT_D24_UNORM_S8_UINT:return DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
  case DXGI_FORMAT_R16G16B16A16_TYPELESS:return DXGI_FORMAT_R16G16B16A16_FLOAT;
  case DXGI_FORMAT_R16G16_TYPELESS:return DXGI_FORMAT_R16G16_FLOAT;
  default:return f;}
 }
 Resource texture(DXGI_FORMAT f){
  D3D12_HEAP_PROPERTIES p={};p.Type=D3D12_HEAP_TYPE_DEFAULT;
  D3D12_RESOURCE_DESC a={};a.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;a.Width=w;a.Height=h;a.DepthOrArraySize=a.MipLevels=a.SampleDesc.Count=1;a.Format=f;a.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  Resource r;OK(dev->CreateCommittedResource(&p,D3D12_HEAP_FLAG_NONE,&a,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(&r)));return r;
 }
 void init(ID3D12Device* d,const Pipeline& model,U x,U y){
  dev=d;w=x;h=y;
  D3D12_DESCRIPTOR_RANGE g[2]={{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,3,0,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_UAV,3,0,0,3}};
  D3D12_ROOT_PARAMETER p[2]={};p[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;p[0].DescriptorTable={2,g};
  p[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;p[1].Constants={0,0,sizeof(K)/4};
  D3D12_STATIC_SAMPLER_DESC s={};s.Filter=D3D12_FILTER_MIN_MAG_MIP_LINEAR;s.AddressU=s.AddressV=s.AddressW=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;s.ComparisonFunc=D3D12_COMPARISON_FUNC_ALWAYS;s.MaxLOD=16;s.MaxAnisotropy=1;
  D3D12_ROOT_SIGNATURE_DESC r={2,p,1,&s};ComPtr<ID3DBlob> b,e;
  OK(D3D12SerializeRootSignature(&r,D3D_ROOT_SIGNATURE_VERSION_1,&b,&e));OK(d->CreateRootSignature(0,b->GetBufferPointer(),b->GetBufferSize(),IID_PPV_ARGS(&root)));
  D3D12_COMPUTE_PIPELINE_STATE_DESC c={};c.pRootSignature=root.Get();
  c.CS={g_convert,sizeof g_convert};OK(d->CreateComputePipelineState(&c,IID_PPV_ARGS(&convert)));
  c.CS={g_blit,sizeof g_blit};OK(d->CreateComputePipelineState(&c,IID_PPV_ARGS(&plain)));
  static_assert(slots*perSlot==Pipeline::inputCount);
  heap=model.heap;step=model.step;
  cpuBase=model.cpuBase;gpuBase=model.gpuBase;
  cpuBase.ptr+=SIZE_T(step)*Pipeline::inputBase;
  gpuBase.ptr+=UINT64(step)*Pipeline::inputBase;
 }
 // Serialized by the context lock. Commit the complete set together.
 void ensureConversion(){
  if(color)return;
  auto c=texture(DXGI_FORMAT_R16G16B16A16_FLOAT);
  auto d=texture(DXGI_FORMAT_R32_FLOAT);
  auto m=texture(DXGI_FORMAT_R16G16_FLOAT);
  color.Swap(c);depth.Swap(d);motion.Swap(m);
  // The model binds these in color, motion, depth order.
  owned[0]=Pipeline::identify(color.Get());owned[1]=Pipeline::identify(motion.Get());owned[2]=Pipeline::identify(depth.Get());
 }
 void bind(ID3D12GraphicsCommandList* l,R* c,R* d,R* m,R* u0,R* u1,R* u2,const K& k,ID3D12PipelineState* ps,const DXGI_FORMAT* formats=nullptr){
  const U base=U(count++%slots)*perSlot;
  auto& saved=binding[base/perSlot];
  const bool conversion=ps==convert.Get();
  const bool reuse=conversion && saved.converted;
  bool clean=reuse;
  auto at=[&](U i){return D3D12_CPU_DESCRIPTOR_HANDLE{cpuBase.ptr+SIZE_T(step)*(base+i)};};
  R* in[]={c,d,m};R* out[]={u0,u1,u2};const DXGI_FORMAT f[]={DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R32_FLOAT,DXGI_FORMAT_R16G16_FLOAT};
  for(U i=0;i<3;i++){
   const auto key=conversion?Pipeline::identify(in[i]):Pipeline::Key{};
   if(conversion && !key.valid)++misses;
   if(!reuse || !Pipeline::same(key,saved.src[i])){
   D3D12_SHADER_RESOURCE_VIEW_DESC v={};v.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;v.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;v.Texture2D.MipLevels=1;v.Format=formats?formats[i]:(in[i]?view(in[i]->GetDesc().Format):f[i]);
   dev->CreateShaderResourceView(in[i],&v,at(i));
   saved.src[i]=key;clean=false;++writes;
   }
   // Destinations are context-owned and immutable. Blits overwrite the
   // complete slot and invalidate all conversion bindings for its next use.
   if(reuse)continue;
   D3D12_UNORDERED_ACCESS_VIEW_DESC w={};w.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE2D;w.Format=f[i];
   dev->CreateUnorderedAccessView(out[i],nullptr,&w,at(3+i));++writes;
  }
  saved.converted=conversion;if(clean)++hits;
  auto he=heap.Get();l->SetDescriptorHeaps(1,&he);l->SetComputeRootSignature(root.Get());l->SetPipelineState(ps);
  l->SetComputeRootDescriptorTable(0,{gpuBase.ptr+UINT64(step)*base});
  l->SetComputeRoot32BitConstants(1,sizeof(K)/4,&k,0);l->Dispatch((k.size[0]+7)/8,(k.size[1]+7)/8,1);
 }
 void run(ID3D12GraphicsCommandList* l,R* c,R* d,R* m,U sw,U sh,float mx,float my,bool invert,const DXGI_FORMAT* formats=nullptr){
  ensureConversion();
  auto move=[&](D3D12_RESOURCE_STATES a,D3D12_RESOURCE_STATES b){
   D3D12_RESOURCE_BARRIER t[3]={};R* r[]={color.Get(),depth.Get(),motion.Get()};
   for(U i=0;i<3;i++)t[i].Transition={r[i],0,a,b};l->ResourceBarrier(3,t);};
  move(D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
  // Explicit zero guard for the exposure pass's 64-pixel boundary and
  // reconstruction taps. Do not sample the stale part of a shrunken frame.
  K k={{std::min(w,sw+64),std::min(h,sh+64)},{sw,sh},{mx,my},invert,0,{},{}};
  bind(l,c,d,m,color.Get(),depth.Get(),motion.Get(),k,convert.Get(),formats);
  move(D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
 }
 // rw,rh: the area of the color texture that holds the picture
 void blit(ID3D12GraphicsCommandList* l,R* c,R* out,U rw,U rh,U W,U H){
  auto q=c->GetDesc();const float tw=float(q.Width),th=float(q.Height);
  rw=std::min<U>(rw,U(q.Width));rh=std::min<U>(rh,q.Height);
  K k={{W,H},{rw,rh},{1,1},0,0,{rw/tw/W,rh/th/H},{(rw-.5f)/tw,(rh-.5f)/th}};
  bind(l,c,nullptr,nullptr,out,nullptr,nullptr,k,plain.Get());
 }
};

// SPDX-License-Identifier: GPL-2.0-or-later
