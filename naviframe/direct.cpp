// Game-side host for the NaviFrame 2.x graph. Errors become return codes, never process exits.
#define NOMINMAX
#include "naviframe.h"
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <vector>
#include <string>
#include <sstream>
#include <stdexcept>
#include <mutex>
#include <cmath>
#include <algorithm>
#include <memory>
#include <array>
#include <set>
#include <map>
#include <functional>
#include <immintrin.h>
#include "assets.h"
extern "C" IMAGE_DOS_HEADER __ImageBase;
bool NFTestSync=false,NFTestAmd=false;unsigned NFBlock=600;
namespace{
using Microsoft::WRL::ComPtr;
using T=ID3D12Resource;using Tex=ComPtr<T>;using S=D3D12_RESOURCE_STATES;using U=unsigned;
constexpr U W=1920,Y=1080,w=1280,yh=720;constexpr UINT64 MB=1048576;
constexpr auto fmt8=DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr S readState=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,ua=D3D12_RESOURCE_STATE_UNORDERED_ACCESS,src=D3D12_RESOURCE_STATE_COPY_SOURCE,dst=D3D12_RESOURCE_STATE_COPY_DEST;
[[noreturn]] void stop(int line,unsigned code){char s[64];sprintf_s(s,"line %d code %08x",line,code);throw std::runtime_error(s);}
#define STOP(x) stop(__LINE__,unsigned(x))
#define CK(x) do{auto result=(x);if(int(result)<0)STOP(result);}while(0)
#define REQ(x) do{if(!(x))STOP(0);}while(0)
struct AssetStream:std::istringstream{
 static std::string load(const std::string& n){
  for(auto& a:assets)if(n==a.name){
   auto m=(HMODULE)&__ImageBase;auto r=FindResourceW(m,MAKEINTRESOURCEW(a.id),(LPCWSTR)RT_RCDATA);if(!r)STOP(1);
   auto h=LoadResource(m,r);auto p=(const char*)LockResource(h);REQ(p);return std::string(p,SizeofResource(m,r));
  }
  STOP(2);
 }
 AssetStream(const std::string& n,std::ios::openmode=std::ios::in):std::istringstream(load(n),std::ios::in|std::ios::binary){}
};
// Set for the duration of one call, under the lock.
std::mutex gate;bool warp=false;ID3D12Device* dev=nullptr;ID3D12GraphicsCommandList* L=nullptr;
struct Loader{
 ComPtr<ID3D12CommandQueue> q;ComPtr<ID3D12CommandAllocator> a;ComPtr<ID3D12GraphicsCommandList> l;ComPtr<ID3D12Fence> f;HANDLE e=nullptr;UINT64 n=0;
 Loader(){D3D12_COMMAND_QUEUE_DESC d{};d.Type=D3D12_COMMAND_LIST_TYPE_COMPUTE;CK(dev->CreateCommandQueue(&d,IID_PPV_ARGS(&q)));CK(dev->CreateCommandAllocator(d.Type,IID_PPV_ARGS(&a)));
  CK(dev->CreateCommandList(0,d.Type,a.Get(),nullptr,IID_PPV_ARGS(&l)));CK(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&f)));e=CreateEventW(nullptr,FALSE,FALSE,nullptr);REQ(e);}
 ~Loader(){if(e)CloseHandle(e);}
}*loader=nullptr;
void submit(){CK(L->Close());ID3D12CommandList* s[]={L};loader->q->ExecuteCommandLists(1,s);}
void waitgpu(){auto& o=*loader;CK(o.q->Signal(o.f.Get(),++o.n));CK(o.f->SetEventOnCompletion(o.n,o.e));REQ(WaitForSingleObject(o.e,warp?400000:10000)==WAIT_OBJECT_0);CK(o.a->Reset());CK(o.l->Reset(o.a.Get(),nullptr));}
Tex make(UINT64 width,U height,DXGI_FORMAT fmt,S state,D3D12_HEAP_TYPE type=D3D12_HEAP_TYPE_DEFAULT){
 D3D12_HEAP_PROPERTIES h={type};D3D12_RESOURCE_DESC d={};d.Width=width;d.Height=height;d.DepthOrArraySize=d.MipLevels=d.SampleDesc.Count=1;d.Format=fmt;d.Dimension=fmt?D3D12_RESOURCE_DIMENSION_TEXTURE2D:D3D12_RESOURCE_DIMENSION_BUFFER;if(!fmt)d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;if(state==ua||fmt==DXGI_FORMAT_R8G8B8A8_UNORM)d.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
 Tex r;CK(dev->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&d,state,nullptr,IID_PPV_ARGS(&r)));return r;
}
void moveState(T*r,S a,S b){if(a==b)return;D3D12_RESOURCE_BARRIER z{};z.Transition={r,0,a,b};L->ResourceBarrier(1,&z);}
#include "graph.h"
#include "model.h"
thread_local std::string problem;
}
#ifndef NF_FRONT
#define NF_FRONT 1 // 2.10a, the fastest on the RX 5700 XT
#endif
static int front=NF_FRONT;static bool hud=true;static U testLag=0;
// Tests only. The game never calls this.
extern "C" __declspec(dllexport) void NaviFrameTest(int mode,unsigned lag){NFTestSync=true;front=mode&3;hud=(mode&4)==0;NFTestAmd=(mode&8)!=0;if(mode&16)NFBlock=60;testLag=lag;}
struct NFContext{ComPtr<ID3D12Device> device;Tex color,motion,depth,out;std::unique_ptr<NaviGame> g;};
void NFHud(NFContext*s,bool detect){s->g->hud=!hud?0:detect?1:2;}
unsigned NFMotion(NFContext*s){return s->g->activityCount;}
int NFMode(NFContext*s){return s->g->front;}
const char* NFError(){return problem.c_str();}
HRESULT NFCreate(ID3D12Device*d,T*c,T*v,T*z,T*o,NFContext** ret)try{
 std::lock_guard<std::mutex> hold(gate);*ret=nullptr;dev=d;
 ComPtr<IDXGIFactory4> f;ComPtr<IDXGIAdapter3> ad;CK(CreateDXGIFactory2(0,IID_PPV_ARGS(&f)));CK(f->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&ad)));
 DXGI_ADAPTER_DESC1 desc{};CK(ad->GetDesc1(&desc));warp=(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)!=0;
 D3D12_FEATURE_DATA_SHADER_MODEL sm{D3D_SHADER_MODEL_6_6};CK(d->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&sm,sizeof(sm)));REQ(sm.HighestShaderModel>=D3D_SHADER_MODEL_6_6);
 D3D12_FEATURE_DATA_D3D12_OPTIONS4 o4{};CK(d->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS4,&o4,sizeof(o4)));REQ(o4.Native16BitShaderOpsSupported);
 D3D12_FEATURE_DATA_D3D12_OPTIONS1 o1{};CK(d->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS1,&o1,sizeof(o1)));REQ(warp||(o1.WaveLaneCountMin<=32&&o1.WaveLaneCountMax>=32));
 if(!warp){DXGI_QUERY_VIDEO_MEMORY_INFO m{};CK(ad->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&m));if(m.CurrentUsage+512*MB>m.Budget)throw std::runtime_error("not enough free video memory");}
 auto s=std::make_unique<NFContext>();s->device=d;s->color=c;s->motion=v;s->depth=z;s->out=o;
 Loader own;loader=&own;L=own.l.Get();
 try{s->g=std::make_unique<NaviGame>(c,v,z,o);}catch(...){loader=nullptr;L=nullptr;throw;}
 loader=nullptr;L=nullptr;s->g->rows=2;s->g->front=front;s->g->hud=hud;if(testLag)s->g->lag=testLag;
 *ret=s.release();return S_OK;
}catch(const std::exception& e){problem=e.what();return E_FAIL;}
static bool second(NFContext*s,bool reset){return !reset&&s->g->valid&&s->g->ping;}
T* NFColor(NFContext*s,bool reset){return second(s,reset)?s->g->history.Get():s->color.Get();}
T* NFDepth(NFContext*s,bool reset){return second(s,reset)?s->g->oldZ.Get():s->depth.Get();}
HRESULT NFRecord(NFContext*s,ID3D12GraphicsCommandList*l,BOOL reset)try{
 std::lock_guard<std::mutex> hold(gate);dev=s->device.Get();L=l;
 const bool seed=reset||!s->g->valid;s->g->record(seed,nullptr);
 if(seed){ // No pair yet: show the real frame.
  moveState(s->color.Get(),readState,src);moveState(s->out.Get(),ua,dst);L->CopyResource(s->out.Get(),s->color.Get());moveState(s->out.Get(),dst,ua);moveState(s->color.Get(),src,readState);
 }
 L=nullptr;return S_OK;
}catch(const std::exception& e){L=nullptr;problem=e.what();return E_FAIL;}
void NFRelease(NFContext*s){delete s;}
