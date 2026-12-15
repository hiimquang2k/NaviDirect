
// Wall time inside serialized recording. No GPU waits or file I/O per sample.
struct DispatchStats {
 unsigned long long bins[128]={},count=0;
 double total=0,peak=0;
 struct Scope {
  DispatchStats& stats; LARGE_INTEGER start;
  explicit Scope(DispatchStats& s):stats(s){QueryPerformanceCounter(&start);}
  ~Scope(){
   LARGE_INTEGER end;QueryPerformanceCounter(&end);
   static const double us=[](){LARGE_INTEGER f;QueryPerformanceFrequency(&f);return 1e6/f.QuadPart;}();
   double t=(end.QuadPart-start.QuadPart)*us;
   ++stats.bins[t>=3175?127:unsigned(t/25)];++stats.count;stats.total+=t;if(t>stats.peak)stats.peak=t;
  }
 };
 void report(const char* phase,void(*log)(const char*,...)){
  if(!count)return;
  unsigned i=0;unsigned long long n=0;
  while(i<127 && (n+=bins[i])*100<count*99)++i;
  log("HOST %s calls=%llu mean=%.1f us p99_bin=%u%s us max=%.1f us",phase,count,total/count,i*25,i==127?"+":"..(+25)",peak);
 }
};
