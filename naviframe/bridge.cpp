#define NOMINMAX
#include "naviframe.h"
#include <wrl/client.h>
#include <mutex>
#include <atomic>
#include <memory>
#include <unordered_map>
#include <cstdio>
#include <cstdarg>
#include <cmath>
#include <future>
#include <vector>
#include <algorithm>
#include "ffx_framegeneration.h"
#include "dx12/ffx_api_dx12.h"
#include "prep.h"
#include "exact.h"
#include "convert.h"
#include "merge.h"
extern "C" IMAGE_DOS_HEADER __ImageBase;
#define ND_CHANNEL L"fg"
#include "runtime.hpp"
namespace {
using Microsoft::WRL::ComPtr;
using R=ID3D12Resource;using T=ComPtr<R>;using L=ID3D12GraphicsCommandList;
using S=D3D12_RESOURCE_STATES;
using U=unsigned;using U64=uint64_t;
constexpr S rd=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,ua=D3D12_RESOURCE_STATE_UNORDERED_ACCESS,src=D3D12_RESOURCE_STATE_COPY_SOURCE,dst=D3D12_RESOURCE_STATE_COPY_DEST;
void traceW3(const char* fmt,...){
 static std::mutex lock;std::lock_guard<std::mutex> g(lock);
 static FILE*f=[](){wchar_t path[MAX_PATH+60]{};DWORD n=GetTempPathW(MAX_PATH,path);if(!n||n>=MAX_PATH)return (FILE*)nullptr;wcscat_s(path,L"NaviFrame-W3.log");return _wfsopen(path,L"w",_SH_DENYWR);}();
 if(f){va_list args;va_start(args,fmt);vfprintf(f,fmt,args);va_end(args);fputc('\n',f);fflush(f);}
}
struct AMD{
 PfnFfxCreateContext create{};PfnFfxDestroyContext destroy{};PfnFfxConfigure config{};PfnFfxDispatch dispatch{};PfnFfxQuery query{};
 AMD(){
  wchar_t path[1024]{};DWORD n=GetModuleFileNameW((HMODULE)&__ImageBase,path,980);if(!n||n>=980)return;
  auto pos=wcsrchr(path,L'\\');if(!pos)return;
  wcscpy_s(pos+1,1024-(pos+1-path),L"NaviFrame-AMD-original.dll");
  HMODULE m=nd::verified(path,"02297BEEDD285E822D3A64F314CF00FAF378DCEC0EDC47FF0C4DD71B3A8C2F18");
  if(!m||m==(HMODULE)&__ImageBase){traceW3("Original unavailable %lu",GetLastError());return;}
  create=(PfnFfxCreateContext)GetProcAddress(m,"ffxCreateContext");
  destroy=(PfnFfxDestroyContext)GetProcAddress(m,"ffxDestroyContext");
  config=(PfnFfxConfigure)GetProcAddress(m,"ffxConfigure");
  dispatch=(PfnFfxDispatch)GetProcAddress(m,"ffxDispatch");
  query=(PfnFfxQuery)GetProcAddress(m,"ffxQuery");
  traceW3("W3 NaviFrame 1.0 bridge loaded, original=%d",int(create&&destroy&&config&&dispatch&&query));
 }
};
AMD& amd(){static AMD a;return a;}
bool state(U s,S& x){
 if(s==1||s==128){x=D3D12_RESOURCE_STATE_COMMON;return true;}
 if((s&~1u)==2){x=ua;return true;}
 if(s==32){x=dst;return true;}
 if(!s||(s&~29u))return false;
 x=S((s&4?rd:0)|(s&8?D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE:0)|(s&16?src:0));return true;
}
void move(L*l,R*r,S a,S b){
 if(a==b)return;
 D3D12_RESOURCE_BARRIER t{};t.Transition={r,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,a,b};l->ResourceBarrier(1,&t);
}
// Compute lists reject transitions from or to the pixel shader state.
bool allowed(L*l,S s){return l->GetType()==D3D12_COMMAND_LIST_TYPE_DIRECT||!(s&D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);}
bool flat(R*r,U w,U h,bool exact){
 if(!r)return false;auto a=r->GetDesc();
 return a.Dimension==D3D12_RESOURCE_DIMENSION_TEXTURE2D&&a.SampleDesc.Count==1&&a.DepthOrArraySize==1&&a.MipLevels==1&&
 (exact?(a.Width==w&&a.Height==h):(a.Width>=w&&a.Height>=h));
}
#define TEST(x) if(FAILED(x))return false
// GPU cost of one generated frame, NaviFrame and AMD kept apart.
struct Timer{
 struct Sample{float frame,gpu;bool moving;};std::vector<Sample> pairs;float frameMs[16]{};bool movingNow[16]{};LARGE_INTEGER last{};UINT64 idle=0,busy=0;ComPtr<IDXGIAdapter3> adapter;
 // Time since the previous real frame, measured where the game asks for the generated one.
 void tick(bool moving){LARGE_INTEGER t,f;QueryPerformanceCounter(&t);QueryPerformanceFrequency(&f);frameMs[n%16]=last.QuadPart?float(1000.*(t.QuadPart-last.QuadPart)/f.QuadPart):0;movingNow[n%16]=moving;last=t;}
 void report(){
  auto line=[&](const char* name,int want){
   std::vector<float> f,g;for(auto& p:pairs)if(want<0||p.moving==(want!=0)){f.push_back(p.frame);g.push_back(p.gpu);}
   if(f.size()<NFBlock/10)return;double sum=0;for(float x:f)sum+=x;std::sort(f.begin(),f.end());std::sort(g.begin(),g.end());const size_t k=f.size();
   traceW3("FPS %s real avg=%.1f 1%%low=%.1f worst=%.1f ms | NaviFrame median=%.2f p95=%.2f ms | %u frames",name,1000*k/sum,1000/f[k*99/100],f[k-1],g[k/2],g[k*95/100],U(k));};
  line("all   ",-1);line("still ",0);line("moving",1);
  // In the slowest frames, did NaviFrame take longer too?
  auto v2=pairs;std::sort(v2.begin(),v2.end(),[](auto& a,auto& b){return a.frame>b.frame;});const size_t k=v2.size()/20;double a=0,b=0,c=0,e=0;
  for(size_t i=0;i<v2.size();i++)if(i<k){a+=v2[i].frame;b+=v2[i].gpu;}else{c+=v2[i].frame;e+=v2[i].gpu;}
  FILETIME i1,k1,u1;GetSystemTimes(&i1,&k1,&u1);auto q=[](FILETIME x){return UINT64(x.dwHighDateTime)<<32|x.dwLowDateTime;};UINT64 in=q(i1),all=q(k1)+q(u1);
  double cpu=busy&&all>busy?100.*(1-double(in-idle)/double(all-busy)):0;idle=in;busy=all;
  DXGI_QUERY_VIDEO_MEMORY_INFO m{};if(adapter)adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&m);
  if(k)traceW3("SLOWEST 5%%: frame %.1f ms, NaviFrame %.2f ms | others: frame %.1f ms, NaviFrame %.2f ms | CPU %.0f%% | game VRAM %llu of %llu MB",a/k,b/k,c/(v2.size()-k),e/(v2.size()-k),cpu,m.CurrentUsage>>20,m.Budget>>20);
  pairs.clear();
 }
 ComPtr<ID3D12QueryHeap> heap;T back;UINT64* map=nullptr;double ms=0;U n=0;int kind[16]{};std::vector<float> v[2];
 void init(ID3D12Device* d){
  D3D12_QUERY_HEAP_DESC q{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,32};if(FAILED(d->CreateQueryHeap(&q,IID_PPV_ARGS(&heap))))return;
  D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_READBACK};D3D12_RESOURCE_DESC r{};r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=256;
  r.Height=r.DepthOrArraySize=r.MipLevels=r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  ComPtr<ID3D12CommandQueue> q2;D3D12_COMMAND_QUEUE_DESC qd{};UINT64 hz=0;
  if(FAILED(d->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,dst,nullptr,IID_PPV_ARGS(&back)))||FAILED(back->Map(0,nullptr,(void**)&map))||
   FAILED(d->CreateCommandQueue(&qd,IID_PPV_ARGS(&q2)))||FAILED(q2->GetTimestampFrequency(&hz))||!hz){map=nullptr;return;}
  ms=1000./hz;ComPtr<IDXGIFactory4> f;if(SUCCEEDED(CreateDXGIFactory2(0,IID_PPV_ARGS(&f))))f->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter));
  FILETIME i1,k1,u1;GetSystemTimes(&i1,&k1,&u1);auto num=[](FILETIME x){return UINT64(x.dwHighDateTime)<<32|x.dwLowDateTime;};idle=num(i1);busy=num(k1)+num(u1);
 }
 void begin(L*l){if(map)l->EndQuery(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,(n%16)*2);}
 void end(L*l,int which){
  if(!map)return;U s=n%16;
  if(n>=16){double t=double(map[s*2+1]-map[s*2])*ms;auto& a=v[kind[s]];const double most=NFBlock<600?1e5:200;if(t>0&&t<most)a.push_back(float(t));
   if(t>0&&t<most&&frameMs[s]>0&&frameMs[s]<most*2.5&&!kind[s])pairs.push_back({frameMs[s],float(t),movingNow[s]});
   if(a.size()>=NFBlock){const size_t k=a.size();std::sort(a.begin(),a.end());traceW3("GPU %s median=%.2f p95=%.2f p99=%.2f max=%.2f ms, %u frames",kind[s]?"AMD FSR":"NaviFrame",a[k/2],a[k*95/100],a[k*99/100],a[k-1],U(k));a.clear();if(!kind[s])report();}}
  l->EndQuery(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,s*2+1);l->ResolveQueryData(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,s*2,2,back.Get(),s*16);kind[s]=which;n++;
 }
};
struct Slot{T z,v;U64 id=0;bool valid=false;};
#include "dispatch.h"
struct Bridge{
 DispatchStats prepHost,genHost;U bound[16]{};U reused=0;
 T hudless,final;bool native=false,amdGap=false;U64 amdId[4]={~0ull,~0ull,~0ull,~0ull};U held=0;S hudlessState{};U64 hudlessId=0;bool generating=false,usedHudless=false;U hudlessFrames=0,mismatch=0,layerStep=0;
 ComPtr<ID3D12RootSignature> layerRoot;ComPtr<ID3D12PipelineState> convertPso,mergePso;ComPtr<ID3D12DescriptorHeap> layerHeap;
 std::mutex lock;
 U flags=0,W=0,H=0,w=0,h=0,step=0,prepared=0,frames=0,fallback=0;
 U64 previous=0;bool reset=true,broken=false;
 ComPtr<ID3D12Device> device;
 ComPtr<ID3D12DescriptorHeap> heap;
 ComPtr<ID3D12RootSignature> root;ComPtr<ID3D12PipelineState> pipeline,exactPrep;
 Slot ring[4]; T depth,motion,color,output;NFContext* nf=nullptr;std::future<NFContext*> loading;Timer timer;DXGI_FORMAT format{};
 ~Bridge(){if(loading.valid())nf=loading.get();NFRelease(nf);}
 bool tex(T& target,U width,U height,DXGI_FORMAT fmt,S initial){
  D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};D3D12_RESOURCE_DESC r{};
  r.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;r.Width=width;r.Height=height;r.Format=fmt;
  r.SampleDesc.Count=r.DepthOrArraySize=r.MipLevels=1;r.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  return SUCCEEDED(device->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,initial,nullptr,IID_PPV_ARGS(&target)));
 }
 bool init(L*l){
  TEST(l->GetDevice(IID_PPV_ARGS(&device)));
  for(auto& a:ring)if(!tex(a.z,1280,720,DXGI_FORMAT_R32_FLOAT,src)||!tex(a.v,1280,720,DXGI_FORMAT_R16G16_FLOAT,src))return false;
  if(!tex(depth,1280,720,DXGI_FORMAT_R32_FLOAT,rd)||!tex(motion,1280,720,DXGI_FORMAT_R16G16_FLOAT,rd))return false;
  D3D12_DESCRIPTOR_RANGE ranges[]={{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,2,0,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_UAV,2,0,0,2}};
  D3D12_ROOT_PARAMETER params[2]{};params[0].DescriptorTable={2,ranges};
  params[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;params[1].Constants={0,0,5};
  D3D12_ROOT_SIGNATURE_DESC rs{2,params};ComPtr<ID3DBlob> bin;
  TEST(D3D12SerializeRootSignature(&rs,D3D_ROOT_SIGNATURE_VERSION_1,&bin,nullptr));
  TEST(device->CreateRootSignature(0,bin->GetBufferPointer(),bin->GetBufferSize(),IID_PPV_ARGS(&root)));
  D3D12_COMPUTE_PIPELINE_STATE_DESC pd{};pd.pRootSignature=root.Get();pd.CS={prep,sizeof(prep)};
  TEST(device->CreateComputePipelineState(&pd,IID_PPV_ARGS(&pipeline)));
  pd.CS={exact720,sizeof(exact720)};TEST(device->CreateComputePipelineState(&pd,IID_PPV_ARGS(&exactPrep)));
  D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,64,D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
  TEST(device->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap)));step=device->GetDescriptorHandleIncrementSize(hd.Type);return true;
 }
 bool layers(){
  if(layerHeap)return mergePso.Get()!=nullptr;
  D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,128,D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
  TEST(device->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&layerHeap)));
  D3D12_DESCRIPTOR_RANGE ranges[]={{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,3,0,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_UAV,1,0,0,3}};
  D3D12_ROOT_PARAMETER q[2]{};q[0].DescriptorTable={2,ranges};
  D3D12_ROOT_SIGNATURE_DESC rs{1,q};ComPtr<ID3DBlob> bin;TEST(D3D12SerializeRootSignature(&rs,D3D_ROOT_SIGNATURE_VERSION_1,&bin,nullptr));
  TEST(device->CreateRootSignature(0,bin->GetBufferPointer(),bin->GetBufferSize(),IID_PPV_ARGS(&layerRoot)));
  D3D12_COMPUTE_PIPELINE_STATE_DESC pd{};pd.pRootSignature=layerRoot.Get();pd.CS={convert,sizeof(convert)};TEST(device->CreateComputePipelineState(&pd,IID_PPV_ARGS(&convertPso)));
  pd.CS={merge,sizeof(merge)};TEST(device->CreateComputePipelineState(&pd,IID_PPV_ARGS(&mergePso)));
  return true;
 }
 static DXGI_FORMAT readable(DXGI_FORMAT f){
  switch(f){case DXGI_FORMAT_R8G8B8A8_TYPELESS:case DXGI_FORMAT_R8G8B8A8_UNORM:return DXGI_FORMAT_R8G8B8A8_UNORM;case DXGI_FORMAT_B8G8R8A8_TYPELESS:case DXGI_FORMAT_B8G8R8A8_UNORM:return DXGI_FORMAT_B8G8R8A8_UNORM;
   case DXGI_FORMAT_R10G10B10A2_TYPELESS:case DXGI_FORMAT_R10G10B10A2_UNORM:return DXGI_FORMAT_R10G10B10A2_UNORM;case DXGI_FORMAT_R16G16B16A16_TYPELESS:case DXGI_FORMAT_R16G16B16A16_FLOAT:return DXGI_FORMAT_R16G16B16A16_FLOAT;
   case DXGI_FORMAT_R11G11B10_FLOAT:return f;default:return DXGI_FORMAT_UNKNOWN;}
 }
 // One slot per dispatch, same 32-entry rotation as 2.18. Cache only
 // resources whose lifetime is the entire context, never a game texture.
 struct LayerSlot {bool valid=false;R *second=nullptr,*third=nullptr,*target=nullptr;};
 LayerSlot layerSlots[32]{};
 UINT64 skipped=0;
 void layer(L*l,ID3D12PipelineState* pso,R* a,DXGI_FORMAT f,R* b,R* c,R* to){
  auto cpu=layerHeap->GetCPUDescriptorHandleForHeapStart();
  auto gpu=layerHeap->GetGPUDescriptorHandleForHeapStart();
  const U index=layerStep++%32,at=index*4*step;
  auto& slot=layerSlots[index];
  cpu.ptr+=at;gpu.ptr+=at;
  auto srv=[&](R* r,DXGI_FORMAT format){
   D3D12_SHADER_RESOURCE_VIEW_DESC v{};
   v.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
   v.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;v.Texture2D.MipLevels=1;v.Format=format;
   device->CreateShaderResourceView(r,&v,cpu);
  };
  srv(a,f);cpu.ptr+=step;
  if(!slot.valid||slot.second!=b)srv(b,DXGI_FORMAT_R8G8B8A8_UNORM);else ++skipped;
  cpu.ptr+=step;
  if(!slot.valid||slot.third!=c)srv(c,DXGI_FORMAT_R8G8B8A8_UNORM);else ++skipped;
  cpu.ptr+=step;
  const bool internal=pso==convertPso.Get();
  if(!internal||!slot.valid||slot.target!=to)device->CreateUnorderedAccessView(to,nullptr,nullptr,cpu);
  else ++skipped;
  slot={true,b,c,internal?to:nullptr};
  ID3D12DescriptorHeap* h[]={layerHeap.Get()};l->SetDescriptorHeaps(1,h);l->SetComputeRootSignature(layerRoot.Get());l->SetPipelineState(pso);l->SetComputeRootDescriptorTable(0,gpu);l->Dispatch(240,135,1);
 }
 // Called for every settings message. The game may pass its HUD-free frame here.
 void configure(const ffxConfigureDescFrameGeneration& a){
  auto r=(R*)a.HUDLessColor.resource;const bool had=!!hudless,on=a.frameGenerationEnabled;
  if(on!=generating||!!r!=had||(r&&r!=hudless.Get()&&hudlessFrames<3)){
   auto d=r?r->GetDesc():D3D12_RESOURCE_DESC{};
   traceW3("CONFIG enabled=%d hudless=%d %ux%u format=%u state=%x id=%llu drawcallback=%d async=%d flags=%x",on,!!r,U(d.Width),d.Height,d.Format,a.HUDLessColor.state,a.frameID,!!a.presentCallback,a.allowAsyncWorkloads,a.flags);
  }
  generating=on;hudless=r;hudlessId=a.frameID;if(r&&!state(a.HUDLessColor.state,hudlessState))hudless.Reset();
 }
 bool prepare(const ffxDispatchDescFrameGenerationPrepare& d){
  auto& a=ring[d.frameID%4];a.valid=false;
  auto l=(L*)d.commandList;auto z=(R*)d.depth.resource;auto v=(R*)d.motionVectors.resource;
  U x=d.renderSize.width,y=d.renderSize.height;S zs,vs;
  if(!l||!x||!y||x>W||y>H||(flags&6)||!flat(z,x,y,false)||!flat(v,x,y,false)||z==v||
    !state(d.depth.state,zs)||!state(d.motionVectors.state,vs)||!std::isfinite(d.motionVectorScale.x)||!std::isfinite(d.motionVectorScale.y))return false;
  auto dz=z->GetDesc(),dv=v->GetDesc();
  if((dz.Flags|dv.Flags)&D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE)return false;
  auto f=dz.Format,m=nd::motion(dv.Format);if(f==DXGI_FORMAT_R16_TYPELESS)f=DXGI_FORMAT_R16_UNORM;
  if(f==DXGI_FORMAT_R32G8X24_TYPELESS)f=DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
  if(f==DXGI_FORMAT_R32_TYPELESS)f=DXGI_FORMAT_R32_FLOAT;
  if(f==DXGI_FORMAT_R24G8_TYPELESS)f=DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
  if(f!=DXGI_FORMAT_R32_FLOAT&&f!=DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS&&f!=DXGI_FORMAT_R24_UNORM_X8_TYPELESS&&f!=DXGI_FORMAT_R16_UNORM&&f!=DXGI_FORMAT_R16_FLOAT)return false;
  if(!m)return false;
  if(!heap){w=x;h=y;if(!init(l)){broken=true;return false;}}
  auto cpu=heap->GetCPUDescriptorHandleForHeapStart();auto gpu=heap->GetGPUDescriptorHandleForHeapStart();
  UINT offset=(prepared%16)*4*step;cpu.ptr+=offset;gpu.ptr+=offset;
  for(auto r:{z,v}){
   D3D12_SHADER_RESOURCE_VIEW_DESC view{};view.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
   view.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;view.Texture2D.MipLevels=1;view.Format=r==z?f:m;
   device->CreateShaderResourceView(r,&view,cpu);cpu.ptr+=step;
  }

  const U slot=prepared%16,key=1+U(d.frameID%4);
  if(bound[slot]!=key){
   for(auto r:{a.z.Get(),a.v.Get()}){device->CreateUnorderedAccessView(r,nullptr,nullptr,cpu);cpu.ptr+=step;}
   bound[slot]=key;
  }else ++reused;

  auto transition=[&](bool restore){
   D3D12_RESOURCE_BARRIER barriers[4]{};U n=0;
   auto add=[&](R* r,S before,S after){
    if(before==after)return;
    barriers[n++].Transition={r,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,restore?after:before,restore?before:after};
   };
   add(z,zs,rd);add(v,vs,rd);add(a.z.Get(),src,ua);add(a.v.Get(),src,ua);
   l->ResourceBarrier(n,barriers);
  };
  transition(false);
  ID3D12DescriptorHeap* heaps[]={heap.Get()};l->SetDescriptorHeaps(1,heaps);
  struct{U x,y;float sx,sy;U inv;} k{x,y,d.motionVectorScale.x/x,d.motionVectorScale.y/y*(nd::options().flip?-1.f:1.f),U(!(flags&8))};
  l->SetComputeRootSignature(root.Get());l->SetPipelineState(x==1280&&y==720?exactPrep.Get():pipeline.Get());l->SetComputeRootDescriptorTable(0,gpu);
  l->SetComputeRoot32BitConstants(1,5,&k,0);l->Dispatch(160,90,1);
  transition(true);
  a.valid=true;a.id=d.frameID;++prepared;return true;
 }

 bool generate(const ffxDispatchDescFrameGeneration& d){
  auto& a=ring[d.frameID%4];auto l=(L*)d.commandList;auto in=(R*)d.presentColor.resource;auto out=(R*)d.outputs[0].resource;
  auto r=d.generationRect;S is,os;
  if(!a.valid||a.id!=d.frameID||!l||d.numGeneratedFrames!=1||!flat(in,W,H,true)||!flat(out,W,H,true)||in==out||
   !state(d.presentColor.state,is)||!state(d.outputs[0].state,os)||!allowed(l,is)||!allowed(l,os)||r.left||r.top||(r.width&&r.width!=W)||(r.height&&r.height!=H)||d.backbufferTransferFunction!=0)return false;
  auto fmt=in->GetDesc().Format;
  if(fmt!=out->GetDesc().Format||fmt!=DXGI_FORMAT_R8G8B8A8_UNORM)return false;
  if(!nf&&!loading.valid()){
   format=fmt;
   if(!tex(color,W,H,fmt,rd)||!tex(output,W,H,fmt,ua)||
    false){broken=true;return false;}
   // Full telemetry includes synchronous DXGI queries, sorting and logging.
   // Keep it out of ordinary frame recording. External timestamps are independent.
   wchar_t option[2]{};
   if(GetEnvironmentVariableW(L"NAVIFRAME_PROFILE",option,2)==1 && option[0]==L'1')timer.init(device.Get());
   traceW3("Detailed GPU profiling=%d",int(timer.map!=nullptr));
   // Weights and about 90 shaders take a moment. AMD draws until they are ready.
   loading=std::async(std::launch::async,[this]{NFContext* p=nullptr;HRESULT hr=NFCreate(device.Get(),color.Get(),motion.Get(),depth.Get(),output.Get(),&p);
    if(FAILED(hr))traceW3("NaviFrame unavailable hr=%08x %s",unsigned(hr),NFError());return p;});
   if(NFTestSync)loading.wait();
  }
  if(!nf){
   if(loading.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return false;
   nf=loading.get();if(!nf){broken=true;return false;}
   traceW3("NaviFrame %s ready",NFMode(nf)==1?"1.0":NFMode(nf)==2?"2.10b":"2.9a");
  }
  if(fmt!=format)return false;
  a.valid=false;
  auto copy=[&](R*to,S ts,R*from,S fs){
   move(l,to,ts,dst);move(l,from,fs,src);l->CopyResource(to,from);move(l,from,src,fs);move(l,to,dst,ts);
  };
  bool seed=reset||d.reset||previous+1!=d.frameID;
  bool useLayer=nd::options().autoHud&&hudless&&hudlessId==d.frameID&&((hudlessState&rd)||allowed(l,hudlessState))&&flat(hudless.Get(),W,H,true)&&hudless.Get()!=in&&readable(hudless->GetDesc().Format)&&!((hudless->GetDesc().Flags|in->GetDesc().Flags)&D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE);
  if(useLayer&&hudlessId!=d.frameID&&mismatch++<5)traceW3("HUD-free frame id=%llu, generated id=%llu",hudlessId,d.frameID);
  if(useLayer&&!layers()){traceW3("HUD layer unavailable");useLayer=false;hudless.Reset();}
  if(useLayer!=usedHudless||!frames)traceW3("HUD method: %s",useLayer?"HUD-free frame from the game":"detected from motion");
  seed=seed||useLayer!=usedHudless;usedHudless=useLayer;NFHud(nf,!useLayer);
  // Both ring sources already have COPY_SOURCE state after prepare.
  // Group the independent destinations without changing history parity.
  R* zTarget=NFDepth(nf,seed);
  D3D12_RESOURCE_BARRIER pair[2]{};
  auto transitionPair=[&](S before,S after){
   pair[0].Transition={motion.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,before,after};
   pair[1].Transition={zTarget,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,before,after};
   l->ResourceBarrier(2,pair);
  };
  transitionPair(rd,dst);
  l->CopyResource(motion.Get(),a.v.Get());
  l->CopyResource(zTarget,a.z.Get());
  transitionPair(dst,rd);
  if(timer.map){timer.tick(NFMotion(nf)>=100);timer.begin(l);}R* clean=NFColor(nf,seed);
  if(useLayer){
   auto h=hudless.Get();const S before=(hudlessState&rd)?rd:hudlessState;move(l,h,before,rd); // Already readable: leave it alone.
   move(l,clean,rd,ua);
   layer(l,convertPso.Get(),h,readable(h->GetDesc().Format),nullptr,nullptr,clean);
   move(l,clean,ua,rd);move(l,h,rd,before);
  }else copy(clean,rd,in,is);
  if(FAILED(NFRecord(nf,l,seed))){broken=true;return false;}
  if(useLayer){
   move(l,output.Get(),ua,rd);move(l,in,is,rd);
   // The game's output texture can normally be written directly.
   const bool direct=os==ua&&(out->GetDesc().Flags&D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
   if(!direct&&!final&&!tex(final,W,H,DXGI_FORMAT_R8G8B8A8_UNORM,ua)){broken=true;return false;}
   ++hudlessFrames;layer(l,mergePso.Get(),in,DXGI_FORMAT_R8G8B8A8_UNORM,clean,output.Get(),direct?out:final.Get());
   move(l,in,rd,is);move(l,output.Get(),rd,ua);
   if(direct){D3D12_RESOURCE_BARRIER u{};u.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;u.UAV.pResource=out;l->ResourceBarrier(1,&u);}else copy(out,os,final.Get(),ua);
  }else copy(out,os,output.Get(),ua);
  if(timer.map)timer.end(l,0);previous=d.frameID;reset=false;++frames;if(frames==1||frames%30==0||seed)nd::status(useLayer?"NaviFrame 1.0 / HUD-free":"NaviFrame 1.0 / motion HUD",frames,W,H);
  if(frames<5||(timer.map&&frames%300==0))traceW3("NAVIFRAME count=%u id=%llu seed=%d format=%u queue=%s",frames,previous,seed,fmt,l->GetType()==D3D12_COMMAND_LIST_TYPE_COMPUTE?"compute":"direct");
  return true;
 }
 // AMD has not seen this frame's depth and motion: show the real frame once instead.
 bool hold(const ffxDispatchDescFrameGeneration& d){
  auto l=(L*)d.commandList;auto in=(R*)d.presentColor.resource;auto out=(R*)d.outputs[0].resource;S is,os;
  if(!l||!flat(in,W,H,true)||!flat(out,W,H,true)||in==out||in->GetDesc().Format!=out->GetDesc().Format||!state(d.presentColor.state,is)||!state(d.outputs[0].state,os)||!allowed(l,is)||!allowed(l,os))return false;
  move(l,out,os,dst);move(l,in,is,src);l->CopyResource(out,in);move(l,in,src,is);move(l,out,dst,os);
  nd::status("Real frame / waiting for AMD");if(held++<5)traceW3("HOLD id=%llu",d.frameID);return true;
 }
};
std::mutex mapLock;
std::unordered_map<void*,std::shared_ptr<Bridge>> contexts;
std::shared_ptr<Bridge> find(ffxContext*c){
 if(!c)return {};std::lock_guard<std::mutex> guard(mapLock);auto i=contexts.find(*c);return i==contexts.end()?nullptr:i->second;
}
}
extern "C" ffxReturnCode_t ffxCreateContext(ffxContext*c,ffxCreateContextDescHeader*d,const ffxAllocationCallbacks*m){
 if(!amd().create){nd::status("AMD backup unavailable");return 3;}
 auto rc=amd().create(c,d,m);
 if(d)traceW3("CREATE type=%x rc=%u",unsigned(d->type),rc);
 if(!rc&&c&&*c&&d&&d->type==0x20001)try{
  auto& a=*(ffxCreateContextDescFrameGeneration*)d;auto s=std::make_shared<Bridge>();
  s->flags=a.flags;s->W=a.displaySize.width;s->H=a.displaySize.height;
  traceW3("FG flags=%x %ux%u bb=%u",a.flags,s->W,s->H,a.backBufferFormat);
  if(!nd::options().fg&&s->W==1920&&s->H==1080&&!(a.flags&~(1u|8u|16u|64u))){
   nd::status("NaviFrame 1.0 ready");
   std::lock_guard<std::mutex> g(mapLock);contexts[*c]=s;
  }else nd::status("AMD ready / profile or unsupported mode");
 }catch(...){traceW3("Tracking unavailable");}
 return rc;
}
extern "C" ffxReturnCode_t ffxDestroyContext(ffxContext*c,const ffxAllocationCallbacks*m){
 if(!amd().destroy)return 3;
 auto key=c?*c:nullptr;auto s=find(c);auto rc=amd().destroy(c,m);
 if(!rc&&s){
  std::lock_guard<std::mutex> g(mapLock);contexts.erase(key);
  traceW3("LAYER skipped=%llu",s->skipped);
  s->prepHost.report("prepare",traceW3);s->genHost.report("generate",traceW3);traceW3("PREP reused UAV pairs=%u",s->reused);
  traceW3("DESTROY prepared=%u direct=%u fallback=%u",s->prepared,s->frames,s->fallback);
 }
 return rc;
}
extern "C" ffxReturnCode_t ffxQuery(ffxContext*c,ffxQueryDescHeader*d){return amd().query?amd().query(c,d):3;}
extern "C" ffxReturnCode_t ffxConfigure(ffxContext*c,const ffxConfigureDescHeader*d){
 if(d&&d->type==0x20002){
  auto& a=*(const ffxConfigureDescFrameGeneration*)d;
  if(auto s=find(c)){std::lock_guard<std::mutex> g(s->lock);s->configure(a);}
 }
 if(d&&d->type==0x30002){static std::atomic<int> was{-1};auto r=((const ffxConfigureDescFrameGenerationSwapChainRegisterUiResourceDX12*)d)->uiResource.resource;int now=!!r;if(was.exchange(now)!=now)traceW3("SEPARATE HUD IMAGE registered=%d",now);}
 return amd().config?amd().config(c,d):3;
}
extern "C" ffxReturnCode_t ffxDispatch(ffxContext*c,const ffxDispatchDescHeader*d){
 if(!amd().dispatch)return 3;
 auto s=find(c);
 if(!s||!d){
  auto rc=amd().dispatch(c,d);
  if(d&&d->type==0x20003){
   auto& a=*(const ffxDispatchDescFrameGeneration*)d;
   static std::atomic<unsigned> n{0};auto i=++n;
   if(rc||i==1||i%30==0)nd::status(rc?"AMD dispatch failed":nd::options().fg?"AMD / profile":"AMD / unsupported mode",i,a.presentColor.description.width,a.presentColor.description.height);
  }
  return rc;
 }
 if(d->type==0x20004||d->type==0x2000c){
  std::lock_guard<std::mutex> g(s->lock);
  DispatchStats::Scope elapsed(s->prepHost);
  auto& p=*(const ffxDispatchDescFrameGenerationPrepare*)d;
  // AMD needs its own preparation only while it draws. Skip that work once NaviFrame has taken over.
  ffxReturnCode_t rc=0;bool skipped=s->native;
  if(!skipped){rc=amd().dispatch(c,d);if(rc)return rc;s->amdId[p.frameID%4]=p.frameID;}
  bool active=!s->broken&&s->prepare(p);
  if(skipped&&!active){rc=amd().dispatch(c,d);if(rc)return rc;s->amdId[p.frameID%4]=p.frameID;skipped=false;}
  if(skipped)s->amdGap=true;
  static std::atomic<unsigned> prepTrace{0};if(prepTrace++<8)traceW3("PREP type=%x id=%llu ok=%d %ux%u z=%u mv=%u states=%x/%x scales=%.2f,%.2f",unsigned(d->type),p.frameID,active,p.renderSize.width,p.renderSize.height,p.depth.description.format,p.motionVectors.description.format,p.depth.state,p.motionVectors.state,p.motionVectorScale.x,p.motionVectorScale.y);
  return rc;
 }
 if(d->type==0x20003){
  std::lock_guard<std::mutex> g(s->lock);
  DispatchStats::Scope elapsed(s->genHost);
  auto& a=*(const ffxDispatchDescFrameGeneration*)d;
  // Scroll Lock switches between NaviFrame and AMD while playing.
  static std::atomic<bool> useAmd{false},down{false};bool key=(GetAsyncKeyState(VK_SCROLL)&0x8000)!=0;
  if(key&&!down.exchange(key)){useAmd=!useAmd;traceW3("SWITCH to %s",useAmd?"AMD FSR":"NaviFrame");}else down=key;
  if(!useAmd&&!NFTestAmd&&!s->broken&&s->generate(a)){if(!s->native)traceW3("AMD preparation off");s->native=true;return 0;}
  if(s->native){s->native=false;traceW3("AMD preparation on");}
  s->reset=true;
  if(++s->fallback<=5||s->fallback%300==0)traceW3("AMD fallback=%u id=%llu n=%u color=%u out=%u states=%x/%x tf=%u rect=%dx%d",s->fallback,a.frameID,a.numGeneratedFrames,a.presentColor.description.format,a.outputs[0].description.format,a.presentColor.state,a.outputs[0].state,a.backbufferTransferFunction,a.generationRect.width,a.generationRect.height);
  s->timer.last.QuadPart=0;
  if(s->amdId[a.frameID%4]!=a.frameID&&s->hold(a))return 0;
  auto again=a;if(s->amdGap){again.reset=true;s->amdGap=false;d=&again.header;}
  bool timed=s->timer.map&&a.commandList;if(timed)s->timer.begin((L*)a.commandList);
  auto rc=amd().dispatch(c,d);if(timed)s->timer.end((L*)a.commandList,1);
  if(rc||s->fallback<3||s->fallback%30==0)nd::status(rc?"AMD dispatch failed":"AMD / fallback",s->fallback,s->W,s->H);return rc;
 }
 return amd().dispatch(c,d);
}
