// Adaptive 4.17 variable render-size adapter.
// Log: %TEMP%\NaviDirect-A49.log
#define NOMINMAX
#include "model.hpp"
#include "inputs.hpp"
#include "compatibility.hpp"
#include <new>
#include <cstdarg>
#include <memory>
#include <mutex>
#include <string>
#include "ffx_upscale.h"
#include "dx12/ffx_api_dx12.h"
#include "priority.hpp"
#define ND_CHANNEL L"sr"
#include "../compat/runtime.hpp"

namespace {
constexpr U bad=FFX_API_RETURN_ERROR_PARAMETER, unsupported=FFX_API_RETURN_NO_PROVIDER, unknown=FFX_API_RETURN_ERROR_UNKNOWN_DESCTYPE;
constexpr uint64_t id=0x4e41564900010001ull;
constexpr char name[]="NaviDirect Adaptive 4.17 / RX 5700 XT";
std::mutex logLock;
void note(const char* f,...){
 std::lock_guard<std::mutex> g(logLock);
 static int lines=0;static FILE* file=[]{wchar_t p[MAX_PATH+40]={};DWORD n=GetTempPathW(MAX_PATH,p);if(!n||n>=MAX_PATH)return (FILE*)nullptr;wcscat_s(p,L"NaviDirect-A49.log");return _wfsopen(p,L"w",_SH_DENYWR);}();
 if(!file||lines>=1000)return;
 SYSTEMTIME t;GetLocalTime(&t);fprintf(file,"%02d:%02d:%02d.%03d ",t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
 va_list a;va_start(a,f);vfprintf(file,f,a);va_end(a);fputc('\n',file);fflush(file);++lines;
}
struct AMD{
 PfnFfxCreateContext create{};PfnFfxDestroyContext destroy{};PfnFfxConfigure config{};PfnFfxDispatch dispatch{};PfnFfxQuery query{};
 AMD(){
  wchar_t path[1024]{};DWORD n=GetModuleFileNameW((HMODULE)&__ImageBase,path,980);if(!n||n>=980)return;
  auto pos=wcsrchr(path,L'\\');if(!pos)return;
  wcscpy_s(pos+1,1024-(pos+1-path),L"amd_fidelityfx_upscaler_dx12.dll.4.1.1.2740.bak");
  HMODULE m=nd::verified(path,"D0DCCCC74A43C44BA435B7A369B456E0970D8A4464E4BD683119B374F2C9FB46");
  if(!m||m==(HMODULE)&__ImageBase){note("Original unavailable %lu",GetLastError());return;}
  create=(PfnFfxCreateContext)GetProcAddress(m,"ffxCreateContext");
  destroy=(PfnFfxDestroyContext)GetProcAddress(m,"ffxDestroyContext");
  config=(PfnFfxConfigure)GetProcAddress(m,"ffxConfigure");
  dispatch=(PfnFfxDispatch)GetProcAddress(m,"ffxDispatch");
  query=(PfnFfxQuery)GetProcAddress(m,"ffxQuery");
  note("Adaptive bridge loaded, original=%d",int(create&&destroy&&config&&dispatch&&query));
 }
};
AMD& amd(){static AMD a;return a;}
std::mutex debugLock;
ffxApiMessage debugFn=nullptr; U debugLevel=0;
void notify(U kind,const wchar_t* text){
 ffxApiMessage fn=nullptr;
 {std::lock_guard<std::mutex> g(debugLock);if(debugLevel>kind)fn=debugFn;}
 if(fn)fn(kind,text);
}
struct State{
 Profile profile;
 ffxAllocationCallbacks allocator{};
 bool custom=false;
 U traces=0;
 DXGI_FORMAT lastC=DXGI_FORMAT_UNKNOWN,lastD=DXGI_FORMAT_UNKNOWN,lastM=DXGI_FORMAT_UNKNOWN;
 U lastW=0,lastH=0;
 DispatchPriority priority;
 Pipeline p;
 Inputs in;
 ComPtr<ID3D12Device> device;
 UINT64 frame=0,plain=0,direct=0,changes=0;
 bool invert=false,gap=false;
 std::string last;
 std::mutex lock;
};
void dispose(State* st){
 if(!st)return;
 if(!st->custom){delete st;return;}
 const auto a=st->allocator;
 st->~State();a.dealloc(a.pUserData,st);
}
uint64_t footprint(State& st){
 auto& p=st.p;auto& in=st.in;
 R* resources[]={p.history.Get(),p.latent.Get(),p.reproject.Get(),p.exposure.Get(),p.mip.Get(),p.atomic.Get(),p.scratch.Get(),p.weights.Get(),p.upload.Get(),in.color.Get(),in.depth.Get(),in.motion.Get()};
 uint64_t bytes=0;
 for(auto r:resources)if(r){
  auto d=r->GetDesc();
  auto v=st.device->GetResourceAllocationInfo(0,1,&d);
  if(v.SizeInBytes==UINT64_MAX){note("MEMORY invalid %u %llu %u %u",unsigned(d.Dimension),d.Width,d.Height,unsigned(d.Format));return 0;}
  bytes+=v.SizeInBytes;
 }
 return bytes;
}
bool balanced(U W,U H,U& w,U& h){
 if(W==2560&&H==1440){w=1506;h=848;return true;}
 if(W==1920&&H==1080){w=1130;h=636;return true;}
 return false;
}
constexpr float ratios[]={1.f,1.5f,1.7f,2.f,3.f};
bool exact(const D3D12_RESOURCE_DESC& d,U w,U h,DXGI_FORMAT f){
 return d.Width==w && d.Height==h && d.Format==f && d.MipLevels==1;
}
bool readable(const FfxApiResource& v,const D3D12_RESOURCE_DESC& d){
 if(!v.resource)return false;
 return d.Dimension==D3D12_RESOURCE_DIMENSION_TEXTURE2D&&d.DepthOrArraySize==1&&d.SampleDesc.Count==1&&!(d.Flags&D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE)&&
  (v.state==FFX_API_RESOURCE_STATE_COMMON||(v.state&FFX_API_RESOURCE_STATE_COMPUTE_READ));
}
bool covers(const D3D12_RESOURCE_DESC& d,U w,U h){return d.Width>=w&&d.Height>=h;}
D3D12_RESOURCE_DESC describe(const FfxApiResource& v){return v.resource?static_cast<R*>(v.resource)->GetDesc():D3D12_RESOURCE_DESC{};}
bool writable(const FfxApiResource& v,U W,U H){
 if(!v.resource)return false;
 auto d=static_cast<R*>(v.resource)->GetDesc();
 return d.Dimension==D3D12_RESOURCE_DIMENSION_TEXTURE2D&&d.Width>=W&&d.Height>=H&&d.DepthOrArraySize==1&&d.SampleDesc.Count==1&&Inputs::view(d.Format)==DXGI_FORMAT_R16G16B16A16_FLOAT&&
  (d.Flags&D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS)&&(v.state&FFX_API_RESOURCE_STATE_UNORDERED_ACCESS);
}
}
static ffxReturnCode_t localCreateContext(ffxContext* out,ffxCreateContextDescHeader* head,const ffxAllocationCallbacks* mem){
 if(!out||!head)return bad;
 if(head->type!=FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE)return unsupported;
 if(mem && (!mem->alloc || !mem->dealloc)){note("REFUSED incomplete allocator");return bad;}
 auto& c=*reinterpret_cast<ffxCreateContextDescUpscale*>(head);
 const U W=c.maxUpscaleSize.width,H=c.maxUpscaleSize.height;
 note("CREATE flags=0x%x maxRender=%ux%u maxUpscale=%ux%u",c.flags,c.maxRenderSize.width,c.maxRenderSize.height,W,H);
 // Display-resolution or jittered motion and gamma-encoded color are not converted.
 constexpr U allowed=FFX_UPSCALE_ENABLE_HIGH_DYNAMIC_RANGE|FFX_UPSCALE_ENABLE_DEPTH_INVERTED|FFX_UPSCALE_ENABLE_DEPTH_INFINITE|FFX_UPSCALE_ENABLE_AUTO_EXPOSURE|FFX_UPSCALE_ENABLE_DYNAMIC_RESOLUTION|FFX_UPSCALE_ENABLE_DEBUG_CHECKING;
 if(c.flags&~allowed){note("REFUSED unsupported flags=0x%x",c.flags&~allowed);notify(FFX_API_MESSAGE_TYPE_ERROR,L"Adaptive 4.17: unsupported upscaler flags");return unsupported;}
 ID3D12Device* dev=nullptr;U count=0;
 for(auto h=head->pNext;h;h=h->pNext){
  if(++count>8)return bad;
  if(h->type==FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12)dev=reinterpret_cast<ffxCreateBackendDX12Desc*>(h)->device;
  else if(h->type==FFX_API_DESC_TYPE_OVERRIDE_VERSION){if(reinterpret_cast<ffxOverrideVersion*>(h)->versionId!=id){note("  refused: version");return unsupported;}}
  else {note("  refused: extension 0x%llx",(unsigned long long)h->type);return unknown;}
 }
 if(!dev)return bad;
 U w,h;if(!balanced(W,H,w,h)){note("REFUSED output size %ux%u; use 1920x1080 or 2560x1440",W,H);notify(FFX_API_MESSAGE_TYPE_ERROR,L"Adaptive 4.17: unsupported output resolution");return unsupported;}
 try{
  std::unique_ptr<State,decltype(&dispose)> state(nullptr,&dispose);
  if(mem){
   void* ptr=mem->alloc(mem->pUserData,sizeof(State));if(!ptr)return FFX_API_RETURN_ERROR_MEMORY;
   if(uintptr_t(ptr)%alignof(State)){mem->dealloc(mem->pUserData,ptr);return bad;}
   try{state.reset(new(ptr) State{});}catch(...){mem->dealloc(mem->pUserData,ptr);throw;}
   state->allocator=*mem;state->custom=true;
  }else state.reset(new State{});
  state->profile.load();const auto& cfg=state->profile;
  note("PROFILE exe=%ls force=%d motion=%g,%g allowPlain=%d priority=%d trace=%d invalid=%u",cfg.exe,int(cfg.force),cfg.x,cfg.y,int(cfg.allowPlain),int(cfg.priority),cfg.diagnostics,cfg.errors);
  state->device=dev;state->invert=(c.flags&FFX_UPSCALE_ENABLE_DEPTH_INVERTED)!=0;
  state->p.init(dev,W,H,w,h,1,0,10);
  // Only inverted depth is guaranteed to need conversion. Allocate its textures
  // before rendering. Other contexts allocate once on first conversion.
  state->in.init(dev,state->p,std::min(W,std::max(w,c.maxRenderSize.width)),std::min(H,std::max(h,c.maxRenderSize.height)));
  if(state->invert||cfg.force)state->in.ensureConversion();
  *out=state.release();note("  created, model render size %ux%u",w,h);return 0;
 }catch(const std::exception& e){note("  failed: %s",e.what());return 3;}catch(...){return 3;}
}
static ffxReturnCode_t localDestroyContext(ffxContext* context,const ffxAllocationCallbacks* mem){
 if(!context||!*context)return bad;
 auto st=static_cast<State*>(*context);
 if(mem && (!st->custom||st->allocator.alloc!=mem->alloc||st->allocator.dealloc!=mem->dealloc||st->allocator.pUserData!=mem->pUserData))return bad;
 note("WAKE enabled=%d entries=%u elevated_dispatches=%llu",int(st->profile.fast&&st->profile.priority),st->priority.entries,st->priority.elevated);
 note("BIND calls=%llu writes=%llu hits=%llu missing=%llu",st->in.count,st->in.writes,st->in.hits,st->in.misses);note("conversionTextures=%d",int(st->in.color.Get()!=nullptr));note("DYNAMIC direct=%llu converted=%llu switches=%llu",st->direct,st->frame-st->direct,st->changes);note("DESTROY model frames=%llu plain frames=%llu",(unsigned long long)st->frame,(unsigned long long)st->plain);
 *context=nullptr;dispose(st);return 0;
}
static ffxReturnCode_t localDispatch(ffxContext* context,const ffxDispatchDescHeader* head){
 if(!context||!*context||!head)return bad;
 if(head->type!=FFX_API_DISPATCH_DESC_TYPE_UPSCALE){note("DECLINE dispatch type=0x%llx",head->type);return unknown;}
 auto& d=*reinterpret_cast<const ffxDispatchDescUpscale*>(head);
 auto& st=*static_cast<State*>(*context);auto& p=st.p;
 if(!d.commandList)return bad;
 std::lock_guard<std::mutex> guard(st.lock);
 const U uw=d.upscaleSize.width?d.upscaleSize.width:p.W,uh=d.upscaleSize.height?d.upscaleSize.height:p.H;
 const U rw=d.renderSize.width,rh=d.renderSize.height;
 auto tell=[&](const std::string& s){
  if(s==st.last)return;st.last=s;
  note("%s | render=%ux%u upscale=%ux%u motionScale=%g,%g sharpen=%d/%g preExposure=%g reset=%d",s.c_str(),rw,rh,uw,uh,d.motionVectorScale.x,d.motionVectorScale.y,(int)d.enableSharpening,d.sharpness,d.preExposure,(int)d.reset);
 };
 const auto dc=describe(d.color);
 const auto& cfg=st.profile;
 const float mx=d.motionVectorScale.x*cfg.x,my=d.motionVectorScale.y*cfg.y*(nd::options().flip?-1.f:1.f);
 if(!colorView(Inputs::view(dc.Format))){tell("REFUSED color-format "+std::to_string(unsigned(dc.Format)));return unsupported;}
 if(!readable(d.color,dc)||!rw||!rh){tell("REFUSED color");return unsupported;}
 if(uw>p.W||uh>p.H||!writable(d.output,uw,uh)){tell("REFUSED output");return unsupported;}
 const auto dd=describe(d.depth),dm=describe(d.motionVectors);
 if(st.traces<U(cfg.diagnostics)||st.lastC!=dc.Format||st.lastD!=dd.Format||st.lastM!=dm.Format||st.lastW!=rw||st.lastH!=rh){
  if(st.traces<64){
   note("INPUT frame=%llu render=%ux%u DXGI color=%u depth=%u motion=%u output=%u effectiveScale=%g,%g inverted=%d",st.frame,rw,rh,dc.Format,dd.Format,dm.Format,describe(d.output).Format,mx,my,int(st.invert));++st.traces;
  }
  st.lastC=dc.Format;st.lastD=dd.Format;st.lastM=dm.Format;st.lastW=rw;st.lastH=rh;
 }
 std::string why;
 if(head->pNext)why+=" dispatch-extension";
 if(uw!=p.W||uh!=p.H)why+=" upscale-size";
 if(rw>st.in.w||rh>st.in.h||rw<p.W/3||rh<p.H/3)why+=" render-size";
 if(!covers(dc,rw,rh))why+=" color-size";
 if(!readable(d.depth,dd)||!covers(dd,rw,rh))why+=" depth";
 else if(!depthView(dd.Format))why+=" depth-format";
 if(!readable(d.motionVectors,dm)||!covers(dm,rw,rh))why+=" motion";
 else if(!nd::motion(dm.Format))why+=" motion-format";
 if(!std::isfinite(d.jitterOffset.x)||!std::isfinite(d.jitterOffset.y)||!std::isfinite(mx)||!std::isfinite(my))why+=" values";
 auto l=static_cast<ID3D12GraphicsCommandList*>(d.commandList);
 auto color=static_cast<R*>(d.color.resource),depth=static_cast<R*>(d.depth.resource),mv=static_cast<R*>(d.motionVectors.resource),out=static_cast<R*>(d.output.resource);
 try{
  if(why.empty()){
   // The inputs are addressed in pixels. History, latent, and skip tensors
   // remain at the same output scale across all compatible size changes.
   const bool resized=st.frame && (p.w!=rw||p.h!=rh);
   const bool direct=!cfg.force && !st.invert && mx==1.f && my==1.f &&
    exact(dc,rw,rh,DXGI_FORMAT_R16G16B16A16_FLOAT) &&
    exact(dd,rw,rh,DXGI_FORMAT_R32_FLOAT) && exact(dm,rw,rh,DXGI_FORMAT_R16G16_FLOAT);
   if(direct)++st.direct;
   else {
    const DXGI_FORMAT formats[]={Inputs::view(dc.Format),Inputs::view(dd.Format),Inputs::view(dm.Format)};
    st.in.run(l,color,depth,mv,rw,rh,mx,my,st.invert,formats);
    color=st.in.color.Get();depth=st.in.depth.Get();mv=st.in.motion.Get();
   }
   if(resized)++st.changes;
   p.w=rw;p.h=rh;
   if(direct)p.run<false>(l,color,depth,mv,out,d.jitterOffset.x,d.jitterOffset.y,st.frame,!st.frame||d.reset||st.gap,nullptr,nullptr);
   else p.run<true>(l,color,depth,mv,out,d.jitterOffset.x,d.jitterOffset.y,st.frame,!st.frame||d.reset||st.gap,nullptr,st.in.owned);
   ++st.frame;if(st.frame==1||st.frame%30==0||resized)nd::status(direct?"Adaptive 4.17 / direct":"Adaptive 4.17 / converted",st.frame,rw,rh);st.gap=false;if(cfg.priority)st.priority.observe(cfg.fast);tell(direct?"MODEL direct":"MODEL converted");
  }else{
   st.priority.idle();tell("AMD preflight:"+why);return unsupported;
  }
  D3D12_RESOURCE_BARRIER b={};b.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;b.UAV.pResource=out;l->ResourceBarrier(1,&b);
  return 0;
 }catch(const std::exception& e){note("dispatch failed: %s",e.what());return 3;}catch(...){return 3;}
}
static ffxReturnCode_t localConfigure(ffxContext* context,const ffxConfigureDescHeader* head){
 if(!head)return bad;
 if(head->type==FFX_API_CONFIGURE_DESC_TYPE_GLOBALDEBUG1 && (!context||!*context)){
  const auto& d=*reinterpret_cast<const ffxConfigureDescGlobalDebug1*>(head);
  std::lock_guard<std::mutex> g(debugLock);debugFn=d.fpMessage;debugLevel=d.debugLevel;return 0;
 }
 note("DECLINE configure type=0x%llx",head->type);return unknown;
}
static ffxReturnCode_t localQuery(ffxContext* context,ffxQueryDescHeader* head){
 if(!head)return bad;
 switch(head->type){
 case FFX_API_QUERY_DESC_TYPE_UPSCALE_GPU_MEMORY_USAGE:{
  auto& v=*reinterpret_cast<ffxQueryDescUpscaleGetGPUMemoryUsage*>(head);
  if(!context||!*context||!v.gpuMemoryUsageUpscaler)return bad;
  auto& st=*static_cast<State*>(*context);std::lock_guard<std::mutex> g(st.lock);
  uint64_t bytes=footprint(st);if(!bytes)return FFX_API_RETURN_ERROR_RUNTIME_ERROR;
  *v.gpuMemoryUsageUpscaler={bytes,0};return 0;}
 case FFX_API_QUERY_DESC_TYPE_GET_VERSIONS:{
  auto& v=*reinterpret_cast<ffxQueryDescGetVersions*>(head);
  if(!v.outputCount)return bad;
  if(v.createDescType!=FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE){*v.outputCount=0;return 0;}
  if(*v.outputCount){if(v.versionIds)v.versionIds[0]=id;if(v.versionNames)v.versionNames[0]=name;}
  *v.outputCount=1;return 0;}
 case FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION:{
  if(!context||!*context)return bad;
  auto& v=*reinterpret_cast<ffxQueryGetProviderVersion*>(head);v.versionId=id;v.versionName=name;return 0;}
 case FFX_API_QUERY_DESC_TYPE_UPSCALE_GETRENDERRESOLUTIONFROMQUALITYMODE:{
  auto& v=*reinterpret_cast<ffxQueryDescUpscaleGetRenderResolutionFromQualityMode*>(head);
  if(!v.pOutRenderWidth||!v.pOutRenderHeight||v.qualityMode>4)return bad;
  U w,h;
  if(v.qualityMode!=2||!balanced(v.displayWidth,v.displayHeight,w,h)){
   const float ratio=ratios[v.qualityMode];
   w=std::max(1u,U(v.displayWidth/ratio+.5f));h=std::max(1u,U(v.displayHeight/ratio+.5f));
  }
  *v.pOutRenderWidth=w;*v.pOutRenderHeight=h;return 0;}
 case FFX_API_QUERY_DESC_TYPE_UPSCALE_GETUPSCALERATIOFROMQUALITYMODE:{
  auto& v=*reinterpret_cast<ffxQueryDescUpscaleGetUpscaleRatioFromQualityMode*>(head);
  if(!v.pOutUpscaleRatio||v.qualityMode>4)return bad;*v.pOutUpscaleRatio=ratios[v.qualityMode];return 0;}
 case FFX_API_QUERY_DESC_TYPE_UPSCALE_GETJITTERPHASECOUNT:{
  auto& v=*reinterpret_cast<ffxQueryDescUpscaleGetJitterPhaseCount*>(head);
  if(!v.pOutPhaseCount||!v.renderWidth||!v.displayWidth)return bad;
  const double ratio=double(v.displayWidth)/v.renderWidth;if(8*ratio*ratio>INT_MAX)return bad;*v.pOutPhaseCount=std::max(1,int(8*ratio*ratio));return 0;}
 case FFX_API_QUERY_DESC_TYPE_UPSCALE_GETJITTEROFFSET:{
  auto& v=*reinterpret_cast<ffxQueryDescUpscaleGetJitterOffset*>(head);
  if(!v.pOutX||!v.pOutY||v.phaseCount<1||v.index<0)return bad;
  auto sample=[](int i,int b){float f=1,a=0;while(i){f/=b;a+=f*(i%b);i/=b;}return a-.5f;};
  int i=v.index%v.phaseCount+1;*v.pOutX=sample(i,2);*v.pOutY=sample(i,3);return 0;}
 default:note("DECLINE query type=0x%llx",head->type);return unknown;
 }
}

#include "route.hpp"
// SPDX-License-Identifier: GPL-2.0-or-later
