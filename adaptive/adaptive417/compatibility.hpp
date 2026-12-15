#pragma once
#include <cwchar>
#include <cerrno>
#include <cmath>
struct Profile {
 bool force=false,allowPlain=true,priority=true,fast=true;
 int diagnostics=0;
 float x=1,y=1;
 wchar_t exe[MAX_PATH]={};
 unsigned errors=0;
 void load(){
  wchar_t path[MAX_PATH]={},host[MAX_PATH]={};
  DWORD n=GetModuleFileNameW((HMODULE)&__ImageBase,path,MAX_PATH);
  DWORD m=GetModuleFileNameW(nullptr,host,MAX_PATH);
  if(!n||n>=MAX_PATH||!m||m>=MAX_PATH){++errors;return;}
  auto a=wcsrchr(path,L'\\'),b=wcsrchr(host,L'\\');
  if(!a||!b||a-path+24>=MAX_PATH){++errors;return;}
  wcscpy_s(exe,b+1);wcscpy_s(a+1,MAX_PATH-(a+1-path),L"NaviDirect.ini");
  if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES)return;
  auto read=[&](const wchar_t* section,const wchar_t* key,double current,int mode){
   wchar_t buf[64]={},*end=nullptr;
   DWORD len=GetPrivateProfileStringW(section,key,L"",buf,64,path);
   if(!len)return current;
   errno=0;double v=wcstod(buf,&end);
   if(len>=63||errno||!end||*end||!std::isfinite(v)||
      (mode==0 && v!=0 && v!=1) ||
      (mode==1 && (fabs(v)<0.0001||fabs(v)>16384)) ||
      (mode==2 && (v<0||v>32||floor(v)!=v))){++errors;return current;}
   return v;
  };
  const wchar_t* sections[]={L"Default",exe};
  for(auto s:sections){
   force=read(s,L"ForceConversion",force,0)!=0;
   allowPlain=read(s,L"AllowPlain",allowPlain,0)!=0;
   priority=read(s,L"ThreadPriority",priority,0)!=0;
   fast=read(s,L"FastWake",fast,0)!=0;
   diagnostics=int(read(s,L"TraceFrames",diagnostics,2));
   x=float(read(s,L"MotionX",x,1));y=float(read(s,L"MotionY",y,1));
  }
 }
};
inline bool colorView(DXGI_FORMAT f){
 switch(f){
 case DXGI_FORMAT_R16G16B16A16_FLOAT:case DXGI_FORMAT_R32G32B32A32_FLOAT:
 case DXGI_FORMAT_R11G11B10_FLOAT:case DXGI_FORMAT_R10G10B10A2_UNORM:
 case DXGI_FORMAT_R16G16B16A16_UNORM:case DXGI_FORMAT_R8G8B8A8_UNORM:
 case DXGI_FORMAT_B8G8R8A8_UNORM:case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
 case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:case DXGI_FORMAT_B8G8R8X8_UNORM:case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB:return true;
 default:return false;}
}
inline bool motionView(DXGI_FORMAT f){
 switch(f){
 case DXGI_FORMAT_R16G16_FLOAT:case DXGI_FORMAT_R32G32_FLOAT:
 case DXGI_FORMAT_R16G16_SNORM:case DXGI_FORMAT_R8G8_SNORM:
 case DXGI_FORMAT_R16G16B16A16_FLOAT:case DXGI_FORMAT_R32G32B32A32_FLOAT:return true;
 default:return false;}
}
inline bool depthView(DXGI_FORMAT f){
 switch(f){
 case DXGI_FORMAT_R32_FLOAT:case DXGI_FORMAT_R16_FLOAT:case DXGI_FORMAT_R16_UNORM:
 case DXGI_FORMAT_R32_TYPELESS:case DXGI_FORMAT_R16_TYPELESS:
 case DXGI_FORMAT_R32G8X24_TYPELESS:case DXGI_FORMAT_R24G8_TYPELESS:
 case DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS:case DXGI_FORMAT_R24_UNORM_X8_TYPELESS:return true;
 default:return false;}
}
// SPDX-License-Identifier: GPL-2.0-or-later
