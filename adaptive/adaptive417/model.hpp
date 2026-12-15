// Four independently fenced frame slots with four cached tables each.
#include <objbase.h>
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>
#include <cstdio>
#include <vector>
#include <cmath>
#include <algorithm>
#include <stdexcept>
using Microsoft::WRL::ComPtr;
using R=ID3D12Resource;
using Resource=ComPtr<R>;
using U=unsigned;
#define OK(x) do{HRESULT hr=(x);if(FAILED(hr)){fprintf(stderr,"D3D error at %d: %08x\n",__LINE__,hr);throw std::runtime_error("D3D");}}while(0)
extern "C" IMAGE_DOS_HEADER __ImageBase;
static std::vector<BYTE> readData(const char* n,int bank=0){
 auto m=reinterpret_cast<HMODULE>(&__ImageBase);
 int resid=0;
 if(!strcmp(n,"weights.bin"))resid=100;
 if(!strcmp(n,"p3d.bin"))resid=101;
 if(!strcmp(n,"p10d.bin"))resid=102;
 if(!strcmp(n,"p0.bin"))resid=103;
 if(!strcmp(n,"p1.bin"))resid=104;
 if(!strcmp(n,"p2.bin"))resid=105;
 if(!strcmp(n,"p4.bin"))resid=106;
 if(!strcmp(n,"p5.bin"))resid=107;
 if(!strcmp(n,"p6.bin"))resid=108;
 if(!strcmp(n,"p7.bin"))resid=109;
 if(!strcmp(n,"p8.bin"))resid=110;
 if(!strcmp(n,"p9.bin"))resid=111;
 if(!strcmp(n,"p11.bin"))resid=112;
 if(resid>=101)resid+=bank;
 auto r=FindResourceA(m,MAKEINTRESOURCEA(resid),RT_RCDATA);
 if(!r)throw std::runtime_error(n);
 auto p=static_cast<const BYTE*>(LockResource(LoadResource(m,r)));
 if(!p)throw std::runtime_error(n);
 return {p,p+SizeofResource(m,r)};
}
struct Pipeline{
 ID3D12Device* dev;
 ComPtr<ID3D12RootSignature> root;
 ComPtr<ID3D12DescriptorHeap> heap,clearCPU;
 ComPtr<ID3D12PipelineState> ps[12];
 Resource history,latent,reproject,exposure,atomic,mip,scratch,weights,upload;
 U W,H,w,h,step,offset=0;
 static constexpr U stride=36, ways=4, tableSpan=4*ways*3*stride;
 // Reserve the tail after seven reset descriptors for the conversion ring.
 static constexpr U inputBase=tableSpan+7, inputCount=16*6;
 struct Key { GUID id{}; bool valid=false; };
 struct Set { Key keys[4]; UINT64 used=0; };
 Set sets[4][ways]{};
 U nextWay[4]{};
 UINT64 writes=0, dispatches=0, hits=0, fallbacks=0;
 // A resource-private cookie follows the actual D3D object, not its address.
 // The key is shared by all contexts. No references to host resources survive.
 static Key identify(R* r){
  static constexpr GUID key={0x4c3cded1,0xd254,0x4c34,{0x92,0xb9,0x65,0xf5,0xb0,0x7f,0xe4,0xa3}};
  Key k; UINT bytes=sizeof(GUID);
  HRESULT hr=r->GetPrivateData(key,&bytes,&k.id);
  if(hr==DXGI_ERROR_NOT_FOUND){
   if(FAILED(CoCreateGuid(&k.id)) || FAILED(r->SetPrivateData(key,sizeof(GUID),&k.id)))return {};
  }else if(FAILED(hr)||bytes!=sizeof(GUID))return {};
  k.valid=true;return k;
 }
 static bool same(const Key&a,const Key&b){return a.valid && b.valid && IsEqualGUID(a.id,b.id);}
 ~Pipeline(){
  if(GetEnvironmentVariableA("ND_CACHE_STATS",nullptr,0))
   fprintf(stderr,"CACHE|%llu|%llu|%llu|%llu\n",dispatches,writes,hits,fallbacks);
 }
 D3D12_CPU_DESCRIPTOR_HANDLE cpuBase{};
 D3D12_GPU_DESCRIPTOR_HANDLE gpuBase{};
 U tensor[36]={};
 D3D12_CPU_DESCRIPTOR_HANDLE cpu(U i){return {cpuBase.ptr+step*(i+offset)};}
 D3D12_GPU_DESCRIPTOR_HANDLE gpu(U i){return {gpuBase.ptr+step*(i+offset)};}
 Resource alloc(U x,U y,DXGI_FORMAT fmt,bool up=false){
 D3D12_HEAP_PROPERTIES props={};props.Type=up?D3D12_HEAP_TYPE_UPLOAD:D3D12_HEAP_TYPE_DEFAULT;
 D3D12_RESOURCE_DESC a={};a.Dimension=fmt?D3D12_RESOURCE_DIMENSION_TEXTURE2D:D3D12_RESOURCE_DIMENSION_BUFFER;
 a.Width=x;a.Height=y;a.DepthOrArraySize=a.MipLevels=a.SampleDesc.Count=1;a.Format=fmt;
 if(!fmt)a.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
 if(!up)a.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
 Resource v;OK(dev->CreateCommittedResource(&props,D3D12_HEAP_FLAG_NONE,&a,up?D3D12_RESOURCE_STATE_GENERIC_READ:(fmt?D3D12_RESOURCE_STATE_UNORDERED_ACCESS:D3D12_RESOURCE_STATE_COMMON),nullptr,IID_PPV_ARGS(&v)));return v;
 }
 void srv(U slot,R*r){D3D12_SHADER_RESOURCE_VIEW_DESC v={};v.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
 if(r&&r->GetDesc().Dimension==D3D12_RESOURCE_DIMENSION_BUFFER){v.ViewDimension=D3D12_SRV_DIMENSION_BUFFER;v.Format=DXGI_FORMAT_R32_TYPELESS;v.Buffer.NumElements=32768;v.Buffer.Flags=D3D12_BUFFER_SRV_FLAG_RAW;}
 else{v.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;v.Format=r?r->GetDesc().Format:DXGI_FORMAT_R32_FLOAT;v.Texture2D.MipLevels=1;}
 dev->CreateShaderResourceView(r,&v,cpu(slot));}
 void uav(U slot,R*r){D3D12_UNORDERED_ACCESS_VIEW_DESC v={};
 if(r&&r->GetDesc().Dimension==D3D12_RESOURCE_DIMENSION_BUFFER){v.ViewDimension=D3D12_UAV_DIMENSION_BUFFER;v.Format=DXGI_FORMAT_R32_TYPELESS;v.Buffer.NumElements=(U)(r->GetDesc().Width/4);v.Buffer.Flags=D3D12_BUFFER_UAV_FLAG_RAW;}
 else{v.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE2D;v.Format=r?r->GetDesc().Format:DXGI_FORMAT_R32_FLOAT;}
 dev->CreateUnorderedAccessView(r,nullptr,&v,cpu(slot+22));}
 void init(ID3D12Device*d,U X,U Y,U x,U y,int dc,int alt,int post){
 dev=d;W=X;H=Y;w=x;h=y;
 if(!((W==2560&&H==1440&&w==1506&&h==848)||(W==1920&&H==1080&&w==1130&&h==636)))throw std::runtime_error("unsupported size");
 D3D12_DESCRIPTOR_HEAP_DESC hd={D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,inputBase+inputCount,D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
 OK(d->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap)));step=d->GetDescriptorHandleIncrementSize(hd.Type);
 cpuBase=heap->GetCPUDescriptorHandleForHeapStart();
 gpuBase=heap->GetGPUDescriptorHandleForHeapStart();
 constexpr U scales[]={2,1,2,2,4,2,4,8,8};
 for(U i=0;i<9;i++){tensor[4*i]=W/scales[i];tensor[4*i+1]=H/scales[i];}
 D3D12_DESCRIPTOR_RANGE ranges[2]={{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,22,0,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_UAV,14,0,0,22}};
 D3D12_ROOT_PARAMETER rp[3]={};rp[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;rp[0].DescriptorTable={2,ranges};
 for(U i=1;i<=2;i++){rp[i].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;rp[i].Constants={i-1,0,i==1?36u:26u};}
 D3D12_STATIC_SAMPLER_DESC sm={};sm.Filter=D3D12_FILTER_MIN_MAG_MIP_LINEAR;sm.AddressU=sm.AddressV=sm.AddressW=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;sm.ComparisonFunc=D3D12_COMPARISON_FUNC_ALWAYS;sm.MaxLOD=16;sm.MaxAnisotropy=1;
 D3D12_ROOT_SIGNATURE_DESC rd={3,rp,1,&sm};
 ComPtr<ID3DBlob> blob,err;OK(D3D12SerializeRootSignature(&rd,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&err));
 OK(d->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root)));
 for(int i=0;i<(dc?12:11);i++){
 if(H==1440 && i==5)continue; // kernel 4 also clears both kernel 5 planes
 int k=i==8&&alt?11:i==10?post:i;
 char fn[40];sprintf(fn,"p%d%s.bin",k,dc&&(i==3||i==10)?"d":"");auto b=readData(fn,H==1080?20:0);
 D3D12_COMPUTE_PIPELINE_STATE_DESC pd={};pd.pRootSignature=root.Get();pd.CS={b.data(),b.size()};
 OK(d->CreateComputePipelineState(&pd,IID_PPV_ARGS(&ps[i])));
 }
 history=alloc(W,H,DXGI_FORMAT_R16G16B16A16_FLOAT);latent=alloc(W,H,DXGI_FORMAT_R8G8B8A8_UNORM);reproject=alloc(W,H,DXGI_FORMAT_R16G16B16A16_FLOAT);
 exposure=alloc(2,1,DXGI_FORMAT_R32_FLOAT);mip=alloc(64,64,DXGI_FORMAT_R32_FLOAT);atomic=alloc(1,1,DXGI_FORMAT_R32_UINT);
 scratch=alloc(H==1440?67108864u:50397184u,1,DXGI_FORMAT_UNKNOWN);
 weights=alloc(131072,1,DXGI_FORMAT_UNKNOWN);upload=alloc(131072,1,DXGI_FORMAT_UNKNOWN,true);
 auto b=readData("weights.bin");if(b.size()!=131072)throw std::runtime_error("weights");
 void* data;OK(upload->Map(0,nullptr,&data));memcpy(data,b.data(),b.size());upload->Unmap(0,nullptr);
 // Keep matching CPU and GPU UAVs for an explicit temporal reset.
 hd.NumDescriptors=7;hd.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
 OK(d->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&clearCPU)));
 R* clearTargets[]={exposure.Get(),history.Get(),latent.Get(),reproject.Get(),mip.Get(),atomic.Get(),scratch.Get()};
 for(U i=0;i<7;i++){
  D3D12_CPU_DESCRIPTOR_HANDLE dst={clearCPU->GetCPUDescriptorHandleForHeapStart().ptr+step*i};
  D3D12_UNORDERED_ACCESS_VIEW_DESC raw={};
  raw.ViewDimension=D3D12_UAV_DIMENSION_BUFFER;raw.Format=DXGI_FORMAT_R32_TYPELESS;
  raw.Buffer.Flags=D3D12_BUFFER_UAV_FLAG_RAW;raw.Buffer.NumElements=U(scratch->GetDesc().Width/4);
  d->CreateUnorderedAccessView(clearTargets[i],nullptr,i==6?&raw:nullptr,dst);
  d->CopyDescriptorsSimple(1,cpu(tableSpan+i),dst,hd.Type);
 }
 for(offset=0;offset<tableSpan;offset+=3*stride){
 for(U base=0;base<stride*3;base+=stride){for(U i=0;i<22;i++)srv(base+i,nullptr);for(U i=0;i<14;i++)uav(base+i,nullptr);}
 uav(0,atomic.Get());uav(1,mip.Get());uav(2,exposure.Get());
 srv(stride,history.Get());srv(stride+4,latent.Get());srv(stride+17,exposure.Get());srv(stride+21,weights.Get());
 uav(stride+3,reproject.Get());uav(stride+13,scratch.Get());
 srv(2*stride+17,exposure.Get());srv(2*stride+9,reproject.Get());
 uav(2*stride+1,history.Get());uav(2*stride+6,latent.Get());uav(2*stride+13,scratch.Get());}
 }
 // Compile separate binding paths. The direct specialization uses 4.5 identity checks.
 template<bool converted>
 void run(ID3D12GraphicsCommandList*l,R*color,R*depth,R*mv,R*out,float jx,float jy,UINT64 frame,bool reset,ID3D12QueryHeap*qh,const Key* owned){
 auto trans=[&](R*r,D3D12_RESOURCE_STATES a,D3D12_RESOURCE_STATES b){D3D12_RESOURCE_BARRIER t={};t.Transition={r,0,a,b};l->ResourceBarrier(1,&t);};
 const auto u=D3D12_RESOURCE_STATE_UNORDERED_ACCESS,s=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
 auto barrier=[&](){D3D12_RESOURCE_BARRIER b={};b.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;l->ResourceBarrier(1,&b);};
 // Keep transition order and the global UAV dependency intact.
 auto transition=[](R*r,D3D12_RESOURCE_STATES a,D3D12_RESOURCE_STATES b){
  D3D12_RESOURCE_BARRIER t={};t.Transition={r,0,a,b};return t;
 };
 auto bind=[&](U idx){l->SetComputeRootDescriptorTable(0,gpu(idx*stride));};
 auto go=[&](U id,U a,U b){l->SetPipelineState(ps[id].Get());l->Dispatch(a,b,1);if(qh)l->EndQuery(qh,D3D12_QUERY_TYPE_TIMESTAMP,id);};
 // Each way belongs exclusively to its original frame slot. A reset
 // invalidates metadata only. Never touch another in-flight descriptor.
 if(reset){for(auto& row:sets)for(auto& set:row)set=Set{};}
 const U slot=U(frame&3);
 Key now[]={converted?owned[0]:identify(color),converted?owned[1]:identify(mv),converted?owned[2]:identify(depth),identify(out)};
 ++dispatches;
 U way=nextWay[slot];
 if(!same(now[0],sets[slot][way].keys[0])){
  way=0;
  for(U i=0;i<ways;i++){
   if(same(now[0],sets[slot][i].keys[0])){way=i;break;}
   if(sets[slot][i].used<sets[slot][way].used)way=i;
  }
 }
 nextWay[slot]=way;
 sets[slot][way].used=dispatches;
 offset=(slot*ways+way)*3*stride;
 auto& saved=sets[slot][way];
 bool dirty[4]={};
 for(U j=0;j<4;j++){
  dirty[j]=!same(now[j],saved.keys[j]);
  if(!now[j].valid)++fallbacks;
 }
 if(dirty[0]||dirty[1]||dirty[2]||dirty[3]){
  D3D12_SHADER_RESOURCE_VIEW_DESC view={};
  view.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  view.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
  view.Texture2D.MipLevels=1;
  if(dirty[0]){
   view.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
   dev->CreateShaderResourceView(color,&view,cpu(0));
   dev->CreateShaderResourceView(color,&view,cpu(stride+3));
   dev->CreateShaderResourceView(color,&view,cpu(2*stride+3));writes+=3;
  }
  if(dirty[1]){
   view.Format=DXGI_FORMAT_R16G16_FLOAT;
   dev->CreateShaderResourceView(mv,&view,cpu(stride+1));++writes;
  }
  if(dirty[2]){
   view.Format=DXGI_FORMAT_R32_FLOAT;
   dev->CreateShaderResourceView(depth,&view,cpu(stride+2));++writes;
  }
  if(dirty[3]){
   D3D12_UNORDERED_ACCESS_VIEW_DESC dest={};
   dest.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE2D;
   dest.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
   dev->CreateUnorderedAccessView(out,nullptr,&dest,cpu(2*stride+24));++writes;
  }
  for(U j=0;j<4;j++)saved.keys[j]=now[j];
 }else ++hits;
 // Inputs::run already bound this heap on the same command list.
 if constexpr(!converted){auto he=heap.Get();l->SetDescriptorHeaps(1,&he);}
 l->SetComputeRootSignature(root.Get());
 if(!frame){
 trans(weights.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_COPY_DEST);l->CopyBufferRegion(weights.Get(),0,upload.Get(),0,131072);trans(weights.Get(),D3D12_RESOURCE_STATE_COPY_DEST,s);
 
 }else {
  D3D12_RESOURCE_BARRIER start[]={transition(exposure.Get(),s,u),transition(reproject.Get(),s,u),{}};
  start[2].Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
  l->ResourceBarrier(3,start);
 }
 if(reset && frame){
  R* targets[]={exposure.Get(),history.Get(),latent.Get(),reproject.Get(),mip.Get(),atomic.Get(),scratch.Get()};
  const float zero[4]={};
  for(U i=0;i<7;i++){
   D3D12_CPU_DESCRIPTOR_HANDLE c={clearCPU->GetCPUDescriptorHandleForHeapStart().ptr+step*i};
   D3D12_GPU_DESCRIPTOR_HANDLE g={gpuBase.ptr+step*(tableSpan+i)};
   if(i<5)l->ClearUnorderedAccessViewFloat(g,c,targets[i],zero,0,nullptr);
   else {const UINT zeros[4]={};l->ClearUnorderedAccessViewUint(g,c,targets[i],zeros,0,nullptr);}
  }
  barrier();
 }
 U gx=(w+63)/64,gy=(h+63)/64;
 struct{U mips,groups,dx,dy;float ix,iy,pre,pad;}sp={10,gx*gy,0,0,1.f/w,1.f/h,1,0};
 struct{float v[16];U width,height,reset,rw,rh;float pre,prev;U sharp;float strength,pad;}c={{1.f/W,1.f/H,float(W)/w,float(H)/h,float(w)/W,float(h)/H,jx,jy,1.f/w,1.f/h,float(W),float(H),float(W),float(H),0,0},W,H,reset,w,h,1,reset?0.f:1.f,0,.5f,0};

 bind(0);l->SetComputeRoot32BitConstants(1,8,&sp,0);go(0,gx,gy);
 D3D12_RESOURCE_BARRIER preBatch[]={transition(exposure.Get(),u,s),transition(history.Get(),u,s),transition(latent.Get(),u,s)};
 l->ResourceBarrier(3,preBatch);
 bind(1);l->SetComputeRoot32BitConstants(1,36,tensor,0);l->SetComputeRoot32BitConstants(2,26,&c,0);
 U edge=(W+H*3+43)/32;
 go(1,(W+15)/16,(H+15)/16);barrier();go(2,edge,1);barrier();
 if(ps[11]){
  U cols=(W+63)/64, rows=(H+7)/8;
  // Disjoint workgroups share a read-only input. Time both dispatches together.
  l->SetPipelineState(ps[11].Get());l->Dispatch(cols,rows,1);
  go(3,cols-1,rows-1);
 }else go(3,(W+63)/64,(H+7)/8);barrier();go(4,edge,1);if(H==1080)go(5,edge,1);barrier();
 // 1440p kernels 6 and 8 omit the tail guard. 10 x 64 = 640 exactly.
 go(6,(W+255)/256,H/4);barrier();go(7,H==1440?108:edge,1);barrier();
 go(8,(W+255)/256,H/4);barrier();go(9,edge,1);barrier();
 D3D12_RESOURCE_BARRIER postBatch[]={transition(history.Get(),s,u),transition(latent.Get(),s,u),transition(reproject.Get(),u,s)};
 l->ResourceBarrier(3,postBatch);
 bind(2);go(10,(W+31)/32,(H+7)/8);
 }
};
// SPDX-License-Identifier: GPL-2.0-or-later
