#include "kernels.h"

struct NaviGame{
 ComPtr<ID3D12RootSignature> root;
 ComPtr<ID3D12DescriptorHeap> heap;
 ComPtr<ID3D12PipelineState> ps[47];
 Tex feat,flow,history,oldZ,otherFlow,activity;
 std::vector<Flow::Node> otherNodes;
 std::vector<ComPtr<ID3D12PipelineState>> flowPs;
 // The pipeline owns the PSOs. Plans are built once before the first frame.
 struct Step {ID3D12PipelineState* shader; U x,y,z;};
 std::vector<Step> plans[2];
 void plan(const std::vector<Flow::Node>& nodes, bool fast){
  auto& dst=plans[fast];dst.reserve(nodes.size());
  constexpr U rowsPerGroup=2;
  for(const auto& n:nodes){
   if(n.mode>=5){
    dst.push_back({ps[n.mode==7?9:8].Get(),(n.ow+7)/8,(n.oh+7)/8,n.mode==7?8u:1u});
    continue;
   }
   const U kind=n.mode==0?0:n.mode<=2?1:2;
   const U x=kind==2?n.iw:n.ow,y=kind==2?n.ih:n.oh;
   size_t idx=0;
   for(;idx<std::size(flowKernels);idx++){
    const auto& q=flowKernels[idx];
    if(q.kind==kind&&q.ci==n.ci&&q.co==n.co&&q.rows==rowsPerGroup)break;
   }
   REQ(idx<flowPs.size());
   U step=flowKernels[idx].step;
   dst.push_back({flowPs[idx].Get(),(x+3)/4,(y+rowsPerGroup-1)/rowsPerGroup,(n.co+step-1)/step});
  }
 }
 ID3D12QueryHeap* prof=nullptr;U profCount=0; // set only in untimed frames
 int hud=1; // 1: finds the HUD itself, 2: the frame has no HUD, 0: the 2.10 compose
 int front=0; // 0: 2.9 passes, 1: 2.10 features and compose, 2: also split preparation
 U rows=0; // 0: 2.7 blend kernels, 4 or 2: 2.8 kernels with that many tile rows
 bool high=false;
 U activityCount=0,tick=64,lag=6;volatile U* counters=nullptr;
 void afterFence(){
  // The game never waits for us, so read counters that are several frames old.
  // A count outside the possible range means the GPU has not caught up: keep the last choice.
  if(!counters){void* ptr;CK(activity->Map(0,nullptr,&ptr));counters=(volatile U*)ptr;}
  U delta=counters[(tick-lag)%64]-counters[(tick-lag-1)%64];
  if(delta<=510)activityCount=delta;
 }
 void selectProfile(bool reset){
  bool want=!reset&&(high?activityCount>=50:activityCount>=100);
  if(want!=high){high=want;flow.Swap(otherFlow);fn.swap(otherNodes);}
 }
 std::vector<Flow::Node> fn;

 U ping=0;
 T *color,*depth;
 bool valid=false;
 Tex initData(const void* data,U n){
  auto buf=make(n,1,DXGI_FORMAT_UNKNOWN,ua);
  auto up=make(n,1,DXGI_FORMAT_UNKNOWN,D3D12_RESOURCE_STATE_GENERIC_READ,D3D12_HEAP_TYPE_UPLOAD);
  void* m;CK(up->Map(0,nullptr,&m));memcpy(m,data,n);up->Unmap(0,nullptr);
  moveState(buf.Get(),ua,dst);L->CopyResource(buf.Get(),up.Get());moveState(buf.Get(),dst,ua);submit();waitgpu();
  return buf;
 }
 NaviGame(T* c,T* v,T* z,T* o):color(c),depth(z){
  
  {auto data=features();feat=initData(data.data(),U(data.size()*2));}
  {Flow::Graph g(80,48,45);Flow::Packed set(g,1);
   fn=set.nodes;flow=initData(set.image.data(),U(set.image.size()*4));}
  {Flow::Graph g(112,64,63);Flow::Packed set(g,1);
   otherNodes=set.nodes;otherFlow=initData(set.image.data(),U(set.image.size()*4));}
  activity=make(256,1,DXGI_FORMAT_UNKNOWN,dst,D3D12_HEAP_TYPE_READBACK);
  history=make(W,Y,fmt8,readState);oldZ=make(w,yh,DXGI_FORMAT_R32_FLOAT,readState);
  D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,12,D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
  CK(dev->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap)));
  auto handle=heap->GetCPUDescriptorHandleForHeapStart();
  // Alternate the input and history roles. The upload owner must supply writable slots.
  for(int parity=0;parity<2;++parity){
   T* srvs[]={parity?history.Get():c,parity?c:history.Get(),v,parity?oldZ.Get():z,parity?z:oldZ.Get()};
   for(T* r:srvs){
    dev->CreateShaderResourceView(r,nullptr,handle);
    handle.ptr+=dev->GetDescriptorHandleIncrementSize(hd.Type);
   }
   dev->CreateUnorderedAccessView(o,nullptr,nullptr,handle);
   handle.ptr+=dev->GetDescriptorHandleIncrementSize(hd.Type);
  }
  D3D12_ROOT_PARAMETER rp[6]{};
  for(U i=0;i<2;i++){rp[i].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;rp[i].Constants={i,0,i?4u:16u};}
  for(U i=0;i<3;i++){rp[i+2].ParameterType=D3D12_ROOT_PARAMETER_TYPE_UAV;rp[i+2].Descriptor.ShaderRegister=i;}
  D3D12_DESCRIPTOR_RANGE ranges[]={{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,5,0,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_UAV,1,3,0,5}};
  rp[5].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;rp[5].DescriptorTable={2,ranges};
  D3D12_STATIC_SAMPLER_DESC sampler{};sampler.Filter=D3D12_FILTER_MIN_MAG_MIP_LINEAR;
  sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
  sampler.MaxLOD=16;sampler.MaxAnisotropy=1;sampler.ComparisonFunc=D3D12_COMPARISON_FUNC_ALWAYS;
  D3D12_ROOT_SIGNATURE_DESC rs{6,rp,1,&sampler};
  ComPtr<ID3DBlob> blob;
  CK(D3D12SerializeRootSignature(&rs,D3D_ROOT_SIGNATURE_VERSION_1,&blob,nullptr));
  CK(dev->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root)));
  int i=0;
  for(std::string name:{"ap2","ap4","ap6","ap8","hwide_conv","hwide_tiled","hsplit2","hwide_up","brefine","bpool",
     "hblock48","hblock64","hp154","hp188","hp156","hp166","hup","csoft","greduce","gjoinFeatures","gresize18","gprepareBlend","gcompose","hconv2","hconv3a","hconv3b","hupa","hupb","mb48r4","mb64r4","mb48r2","mb64r2","mdown48","mdown64","mup48","mup32","mhead","mtail","nstem","nbody4","nbody6","ntip","ncompose","nprepareEarly","nprepareLate","vcompose","vplain"}){
   // Keep legacy pipeline indices stable, skipping removed blend and compose kernels.
   if((i>=10 && i<=17) || i==21 || i==22 || (i>=28 && i<=37) || (i>=42 && i<=44)){++i;continue;}
   AssetStream f(name.substr(0,1)+(warp?"cpu_":"")+name.substr(1)+".cso",std::ios::binary);
   std::vector<char> code((std::istreambuf_iterator<char>(f)),{});REQ(!code.empty());
   D3D12_COMPUTE_PIPELINE_STATE_DESC d{};d.pRootSignature=root.Get();d.CS={code.data(),code.size()};
   CK(dev->CreateComputePipelineState(&d,IID_PPV_ARGS(&ps[i])));i++;
  }
  for(const auto& k:flowKernels){
   std::string name=k.name;AssetStream f("s"+std::string(warp?"cpu_":"")+name.substr(1)+".cso",std::ios::binary);
   std::vector<char> code((std::istreambuf_iterator<char>(f)),{});REQ(!code.empty());
   D3D12_COMPUTE_PIPELINE_STATE_DESC d{};d.pRootSignature=root.Get();d.CS={code.data(),code.size()};
   flowPs.emplace_back();CK(dev->CreateComputePipelineState(&d,IID_PPV_ARGS(&flowPs.back())));
  }
  plan(fn,false);plan(otherNodes,true);
 }
 
 void record(bool reset,ID3D12QueryHeap* times){
  auto stamp=[&](U k){if(times)L->EndQuery(times,D3D12_QUERY_TYPE_TIMESTAMP,k);};
  if(reset){ping=0;valid=false;}
  afterFence();selectProfile(reset);
  U fw=fn.back().ow,fh=fn.back().oh;
  U rgb=65536+ping*524288,prev=65536+(1-ping)*524288;
  U out=U((11+ping)*MB),last=U((12-ping)*MB);
  U link[]={rgb,prev,out,last,fn.front().base,fn.front().src,fn.back().flow,0,0,fw,fh,fn.back().validH};
  ID3D12DescriptorHeap* heaps[]={heap.Get()};L->SetDescriptorHeaps(1,heaps);
  L->SetComputeRootSignature(root.Get());auto table=heap->GetGPUDescriptorHandleForHeapStart();
  table.ptr+=ping*6*dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
  L->SetComputeRootDescriptorTable(5,table);
  auto target=[&](Tex& t){L->SetComputeRootUnorderedAccessView(2,t->GetGPUVirtualAddress());};
  target(feat);L->SetComputeRootUnorderedAccessView(3,flow->GetGPUVirtualAddress());

  ID3D12PipelineState* lastPSO=nullptr;
  auto go=[&](ID3D12PipelineState* pso,U x,U y,U z,T* r){
   if(lastPSO!=pso){L->SetPipelineState(pso);lastPSO=pso;}L->Dispatch(x,y,z);
   D3D12_RESOURCE_BARRIER barrier{};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;barrier.UAV.pResource=r;L->ResourceBarrier(1,&barrier);
   if(prof){REQ(profCount<128);L->EndQuery(prof,D3D12_QUERY_TYPE_TIMESTAMP,profCount++);}
  };
  auto run=[&](U idx,U x,U y,U z,T* r){go(ps[idx].Get(),x,y,z,r);};
  if(prof){profCount=0;L->EndQuery(prof,D3D12_QUERY_TYPE_TIMESTAMP,profCount++);}
  U dims[]={120,72,0,0};L->SetComputeRoot32BitConstants(1,4,dims,0);
  L->SetComputeRoot32BitConstants(0,12,link,0);run(18,30,18,1,feat.Get());
  U slots[]={rgb,out};L->SetComputeRoot32BitConstants(0,2,slots,0);
  if(!front){run(0,15,9,8,feat.Get());run(1,15,5,1,feat.Get());run(2,15,5,1,feat.Get());run(3,15,9,1,feat.Get());}
  else{
   run(38,30,18,1,feat.Get());
   run(39,30,18,1,feat.Get());run(40,30,18,1,feat.Get());run(41,15,9,1,feat.Get());
  }
  stamp(2);
  if(valid){
   L->SetComputeRoot32BitConstants(0,12,link,0);
   run(19,fw/8,fh/8,1,flow.Get());run(20,(fw+31)/32,(fh+31)/32,1,flow.Get());
   target(flow);
   const auto& steps=plans[high];
   REQ(steps.size()==fn.size());
   for(size_t i=0;i<steps.size();++i){
    const auto& step=steps[i];
    L->SetComputeRoot32BitConstants(0,16,&fn[i],0);
    go(step.shader,step.x,step.y,step.z,flow.Get());
   }
   target(feat);L->SetComputeRoot32BitConstants(0,12,link,0);
   stamp(3);
   stamp(4);
   run(hud==1?45:46,240,135,1,nullptr);
  }
   else{stamp(3);stamp(4);}
  stamp(5);
  // The four-byte cumulative motion counter lies in the unused gap after P2.
  moveState(feat.Get(),ua,src);
  L->CopyBufferRegion(activity.Get(),4*(tick%64),feat.Get(),4096,4);
  moveState(feat.Get(),src,ua);
  valid=true;ping^=1;tick++;
 }
};
