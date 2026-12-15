#pragma once
#include <windows.h>
#include <wincrypt.h>
#include <mutex>
#include <cstdio>
#pragma comment(lib,"advapi32.lib")
namespace nd {
struct Options {
 bool sr=false,fg=false,flip=false,autoHud=true;
 Options(){
  wchar_t host[32768],path[1024],root[900];
  DWORD n=GetModuleFileNameW(nullptr,host,32768),m=GetEnvironmentVariableW(L"LOCALAPPDATA",root,900);
  if(!n||n>=32768||!m||m>=900)return;
  unsigned long long key=14695981039346656037ull;
  for(DWORD i=0;i<n;i++){unsigned ch=host[i];if(ch>=65&&ch<=90)ch+=32;key=(key^ch)*1099511628211ull;}
  swprintf_s(path,L"%s\\NaviDirect\\Profiles\\%016llx.ini",root,key);
  auto value=[&](const wchar_t* field,bool def){return GetPrivateProfileIntW(L"Game",field,def,path)==1;};
  sr=value(L"OriginalSR",false);fg=value(L"OriginalFG",false);flip=value(L"FlipMotionY",false);autoHud=value(L"UseHudless",true);
 }
};
inline const Options& options(){static Options opt;return opt;}
// Session-scoped live status, one independent mapping per DLL. No per-frame file I/O.
struct Live {
 HANDLE map=nullptr;char* p=nullptr;std::mutex mu;
 Live(){
  wchar_t key[80];swprintf_s(key,L"Local\\NaviDirect.%lu.%s",GetCurrentProcessId(),ND_CHANNEL);
  map=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,512,key);
  if(map)p=(char*)MapViewOfFile(map,FILE_MAP_WRITE,0,0,512);
 }
 ~Live(){if(p)UnmapViewOfFile(p);if(map)CloseHandle(map);}
};
inline void status(const char* msg,unsigned long long n=0,unsigned w=0,unsigned h=0){
 static Live v;if(!v.p)return;
 std::lock_guard<std::mutex> lock(v.mu);
 auto seq=(volatile LONG*)v.p;InterlockedIncrement(seq);
 if(w)sprintf_s(v.p+4,508,"%s  |  %ux%u  |  #%llu",msg,w,h,n);
 else sprintf_s(v.p+4,508,"%s",msg);
 InterlockedIncrement(seq);
}
inline HMODULE verified(const wchar_t* path,const char* expected){
 HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
 if(file==INVALID_HANDLE_VALUE)return nullptr;
 HCRYPTPROV provider=0;HCRYPTHASH hash=0;BYTE buf[16384],sum[32];DWORD n=0,len=32;
 BY_HANDLE_FILE_INFORMATION info{};
 bool ok=GetFileInformationByHandle(file,&info)&&!(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&
 CryptAcquireContextW(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT)&&CryptCreateHash(provider,CALG_SHA_256,0,0,&hash);
 while(ok){ok=ReadFile(file,buf,sizeof buf,&n,nullptr)!=0;if(!ok||!n)break;ok=CryptHashData(hash,buf,n,0)!=0;}
 ok=ok&&CryptGetHashParam(hash,HP_HASHVAL,sum,&len,0)&&len==32;
 const char* hex="0123456789ABCDEF";
 for(unsigned i=0;ok&&i<32;i++)ok=hex[sum[i]>>4]==expected[2*i]&&hex[sum[i]&15]==expected[2*i+1];
 if(hash)CryptDestroyHash(hash);if(provider)CryptReleaseContext(provider,0);
 HMODULE mod=ok?LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32):nullptr;
 CloseHandle(file);return mod;
}
inline DXGI_FORMAT motion(DXGI_FORMAT m){
 switch(m){
 case DXGI_FORMAT_R16G16_TYPELESS:return DXGI_FORMAT_R16G16_FLOAT;
 case DXGI_FORMAT_R32G32_TYPELESS:return DXGI_FORMAT_R32G32_FLOAT;
 case DXGI_FORMAT_R16G16B16A16_TYPELESS:return DXGI_FORMAT_R16G16B16A16_FLOAT;
 case DXGI_FORMAT_R32G32B32A32_TYPELESS:return DXGI_FORMAT_R32G32B32A32_FLOAT;
 case DXGI_FORMAT_R16G16_FLOAT:case DXGI_FORMAT_R32G32_FLOAT:case DXGI_FORMAT_R16G16_SNORM:
 case DXGI_FORMAT_R8G8_SNORM:case DXGI_FORMAT_R8G8B8A8_SNORM:case DXGI_FORMAT_R16G16B16A16_SNORM:
 case DXGI_FORMAT_R16G16B16A16_FLOAT:case DXGI_FORMAT_R32G32B32A32_FLOAT:return m;
 default:return DXGI_FORMAT_UNKNOWN;
 }
}
}
// SPDX-License-Identifier: GPL-2.0-or-later
