// Retain the Adaptive resources until context destruction, even after a switch.
// Never replay a command list if recording has already started.
namespace {
struct Route {
 ffxContext model=nullptr,stock=nullptr;
 ffxCreateContextDescUpscale saved{};
 ffxCreateBackendDX12Desc backend{};
 ffxAllocationCallbacks callbacks{};bool custom=false,switched=false;
 std::mutex mutex;
 UINT64 count=0;
};
bool available(){auto& a=amd();return a.create&&a.destroy&&a.query&&a.config&&a.dispatch;}
ffxReturnCode_t startAMD(Route& r,ffxCreateContextDescHeader* desc){
 if(!available()){nd::status("AMD backup unavailable");return unsupported;}
 ffxContext next=nullptr;
 auto rc=amd().create(&next,desc,r.custom?&r.callbacks:nullptr);
 note("AMD context rc=%u",rc);
 if(rc||!next){nd::status("AMD context failed");return rc?rc:bad;}
 r.stock=next;r.switched=true;nd::status("AMD ready / awaiting dispatch");return 0;
}
}
extern "C" ffxReturnCode_t ffxCreateContext(ffxContext* out,ffxCreateContextDescHeader* head,const ffxAllocationCallbacks* mem){
 if(!out||!head||(mem&&(!mem->alloc||!mem->dealloc)))return bad;
 if(head->type!=FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE)return unsupported;
 std::unique_ptr<Route> r(new(std::nothrow) Route);if(!r)return FFX_API_RETURN_ERROR_MEMORY;
 if(mem){r->custom=true;r->callbacks=*mem;}
 auto rc=nd::options().sr?unsupported:localCreateContext(&r->model,head,mem);
 if(rc){
  if(rc==bad)return rc;
  note("AMD route reason=%s rc=%u",nd::options().sr?"profile":"unsupported context",rc);
  rc=startAMD(*r,head);if(rc)return rc;
 }else{
  r->saved=*(ffxCreateContextDescUpscale*)head;
  for(auto h=head->pNext;h;h=h->pNext)if(h->type==FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12)r->backend=*(ffxCreateBackendDX12Desc*)h;
  r->saved.header.pNext=&r->backend.header;r->backend.header.pNext=nullptr;
  // The local model owns the device reference. No game descriptor chain is retained.
  nd::status("Adaptive 4.17 ready");
 }
 *out=r.release();return 0;
}
extern "C" ffxReturnCode_t ffxDispatch(ffxContext* c,const ffxDispatchDescHeader* h){
 if(!c||!*c||!h)return bad;
 auto& r=*(Route*)*c;std::lock_guard<std::mutex> lock(r.mutex);
 bool first=false;
 if(!r.switched){
  auto rc=localDispatch(&r.model,h);
  if(rc!=unsupported&&rc!=unknown)return rc;
  note("AMD route preflight type=%llx",h->type);
  auto result=startAMD(r,&r.saved.header);if(result)return result;
  first=true;
 }
 if(h->type!=FFX_API_DISPATCH_DESC_TYPE_UPSCALE)return amd().dispatch(&r.stock,h);
 auto d=*(const ffxDispatchDescUpscale*)h;
 if(first)d.reset=true;
 auto rc=amd().dispatch(&r.stock,&d.header);
 if(rc)nd::status("AMD dispatch failed");
 else if(++r.count==1||r.count%30==0)nd::status(nd::options().sr?"AMD / profile":"AMD / fallback",r.count,d.renderSize.width,d.renderSize.height);
 return rc;
}
extern "C" ffxReturnCode_t ffxDestroyContext(ffxContext* c,const ffxAllocationCallbacks* mem){
 if(!c||!*c)return bad;auto r=(Route*)*c;
 if(mem&&(!r->custom||r->callbacks.alloc!=mem->alloc||r->callbacks.dealloc!=mem->dealloc||r->callbacks.pUserData!=mem->pUserData))return bad;
 if(r->stock){auto rc=amd().destroy(&r->stock,r->custom?&r->callbacks:nullptr);if(rc)return rc;}
 if(r->model){auto rc=localDestroyContext(&r->model,mem);if(rc)return rc;}
 delete r;*c=nullptr;nd::status("Context closed");return 0;
}
extern "C" ffxReturnCode_t ffxQuery(ffxContext* c,ffxQueryDescHeader* h){
 if(!h)return bad;
 if(c&&*c){auto& r=*(Route*)*c;std::lock_guard<std::mutex> lock(r.mutex);return r.switched?amd().query(&r.stock,h):localQuery(&r.model,h);}
 if(nd::options().sr&&available())return amd().query(c,h);
 auto rc=localQuery(c,h);return rc==unknown&&available()?amd().query(c,h):rc;
}
extern "C" ffxReturnCode_t ffxConfigure(ffxContext* c,const ffxConfigureDescHeader* h){
 if(!h)return bad;
 if(c&&*c){auto& r=*(Route*)*c;std::lock_guard<std::mutex> lock(r.mutex);return r.switched?amd().config(&r.stock,h):localConfigure(&r.model,h);}
 auto rc=localConfigure(c,h);
 if(available()){auto code=amd().config(c,h);if(rc==unknown)return code;}
 return rc;
}
// SPDX-License-Identifier: GPL-2.0-or-later
