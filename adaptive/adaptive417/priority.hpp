#pragma once
#include <windows.h>
#include <cstdio>
// Only the host owns the fence. Favor the recurring producer when it becomes
// runnable. No timers, busy waits, affinity changes or extra submissions.
class DispatchPriority {
 HANDLE thread=nullptr;
 DWORD first=0;
 bool disabled=false,lost=false;
 int owned=THREAD_PRIORITY_ABOVE_NORMAL;
 unsigned streak=0,errors=0;
 LARGE_INTEGER hz{},last{};
 DispatchPriority(const DispatchPriority&)=delete;
 DispatchPriority& operator=(const DispatchPriority&)=delete;
 bool change(int desired) noexcept {
  if(!thread||lost)return false;
  for(int i=0;i<3;i++){
   int p=GetThreadPriority(thread);
   if(p==THREAD_PRIORITY_ERROR_RETURN){++errors;continue;}
   if(p!=owned){lost=disabled=true;return false;}
   if(SetThreadPriority(thread,desired)){owned=desired;return true;}
   ++errors;
  }
  return false;
 }
 void release() noexcept {
  if(!thread)return;
  int before=GetThreadPriority(thread);
  change(THREAD_PRIORITY_NORMAL);
  if(GetEnvironmentVariableA("ND_CACHE_STATS",nullptr,0)){
   fprintf(stderr,"ADAPT|%u|%u|%d\n",entries,errors,int(lost));
   fprintf(stderr,"PRIORITY|0|%d|%d\n",before,GetThreadPriority(thread));
  }
  CloseHandle(thread);thread=nullptr;
 }
public:
 unsigned entries=0;
 unsigned long long elevated=0;
 DispatchPriority()=default;
 ~DispatchPriority(){release();}
 void idle() noexcept {
  streak=0;last.QuadPart=0;
  if(owned==THREAD_PRIORITY_HIGHEST)change(THREAD_PRIORITY_ABOVE_NORMAL);
 }
#ifndef PRIORITY_TEST
private:
#endif
 void sample(LONGLONG dt,LONGLONG frequency) noexcept {
  if(dt<=0 || dt>frequency/40){idle();return;}
  if(owned==THREAD_PRIORITY_ABOVE_NORMAL){
   if(dt<frequency/4000 || dt>frequency*18/1000){streak=0;return;}
   if(++streak>=12){
    streak=0;
    if(GetPriorityClass(GetCurrentProcess())==NORMAL_PRIORITY_CLASS &&
       change(THREAD_PRIORITY_HIGHEST))++entries;
   }
  }
  if(owned==THREAD_PRIORITY_HIGHEST)++elevated;
 }
public:
 void observe(bool fast=true) noexcept {
  if(disabled)return;
  DWORD id=GetCurrentThreadId();
  if(!first){first=id;return;}
  if(id!=first){release();disabled=true;return;}
  if(!thread){
   disabled=true;
   if(GetEnvironmentVariableA("ND_DISABLE_PRIORITY",nullptr,0) ||
      GetThreadPriority(GetCurrentThread())!=THREAD_PRIORITY_NORMAL ||
      GetPriorityClass(GetCurrentProcess())!=NORMAL_PRIORITY_CLASS)return;
   HANDLE h=nullptr;
   if(!DuplicateHandle(GetCurrentProcess(),GetCurrentThread(),GetCurrentProcess(),&h,
       THREAD_SET_INFORMATION|THREAD_QUERY_INFORMATION|SYNCHRONIZE,FALSE,0))return;
   if(!SetThreadPriority(h,THREAD_PRIORITY_ABOVE_NORMAL)){CloseHandle(h);return;}
   thread=h;disabled=false;
   if(fast)QueryPerformanceFrequency(&hz);
  }
  if(!fast||!hz.QuadPart)return;
  LARGE_INTEGER now{};
  if(!QueryPerformanceCounter(&now)){idle();return;}
  if(last.QuadPart)sample(now.QuadPart-last.QuadPart,hz.QuadPart);
  last=now;
 }
};
// SPDX-License-Identifier: GPL-2.0-or-later
