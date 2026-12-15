#include <array>
#include <immintrin.h>
#include <string>
using H=unsigned short;
H trunc16(float a){return H(_mm_cvtsi128_si32(_mm_cvtps_ph(_mm_set_ss(a),3)));}
H halfbits(float a){return H(_mm_cvtsi128_si32(_mm_cvtps_ph(_mm_set_ss(a),0)));}
float fp(H a){return _mm_cvtss_f32(_mm_cvtph_ps(_mm_cvtsi32_si128(a)));}
constexpr U bytes=144*MB;
namespace Flow{
struct Node{
 U src,dst,iw,ih,ow,oh,ci,co,weights,bias,mode,scale,base,prev,flow,validH;
 U pass,raw,bo;
};
struct Graph{
 std::vector<float> a;
 std::vector<Node> nodes;
 std::vector<H> raw;
 U W,Ht,valid,base;
 U alloc(U n){U start=U(a.size());a.resize(start+n,0);REQ(a.size()*4<bytes);return start;}
 Graph(U w,U h,U vh):W(w),Ht(h),valid(vh){
  raw.resize(10354496/2);AssetStream model("bflow.local",std::ios::binary);
  REQ(model.read((char*)raw.data(),10354496));
  AssetStream table("blayers.csv");std::string line;getline(table,line);
  base=alloc(w*h*20);U seed=429;
  // Synthetic RGB pair and extracted-feature stand-ins at the pyramid boundary.
  for(U y=0;y<h;y++)for(U x=0;x<w;x++)for(U c=0;c<18;c++){
   seed=seed*1664525+1013904223;
   if(y<vh)a[base+(y*w+x)*20+c]=fp(halfbits((int(seed>>20)-(c<6?0:2048))/4096.f));
  }
  U input=alloc(w*h/16*20);
  for(U y=0;y<h/4;y++)for(U x=0;x<w/4;x++)for(U c=0;c<18;c++){
   U pos=base+((4*y+1)*w+4*x+1)*20+c;
   auto avg=[&](U i){return fp(trunc16((a[i]+a[i+20])*.5f));};
   a[input+(y*w/4+x)*20+c]=fp(trunc16((avg(pos)+avg(pos+w*20))*.5f));
  }
  U prev=0;
  for(U lv=0;lv<4;lv++){
   U mid=std::array<U,4>{96,64,48,24}[lv],bot=mid*2;
   U scale=lv==0?4:lv==1?2:1,iw=w/scale,ih=h/scale,ci=lv?32:20;
   for(U layer=0;layer<13;layer++){
    U mode=layer==0||layer==2?0:layer==1?1:layer<11?2:layer==11?3:4;
    U co=layer<2||layer==11?mid:layer==12?16:bot;
    U ow=mode==0?iw/2:mode>=3?iw*2:iw,oh=mode==0?ih/2:mode>=3?ih*2:ih;
    U taps=mode==1||mode==2?9:4,pass,off,bo;
    REQ(bool(getline(table,line))&&sscanf_s(line.c_str(),"%u,%u,%u",&pass,&off,&bo)==3);
    U blocks=(ci+15)/16;
    REQ(bo-off==blocks*((co+15)/16)*taps*512);
    U wt=alloc(taps*ci*co),bias=alloc(co),dst=alloc(ow*oh*co);
    for(U t=0;t<taps;t++)for(U c=0;c<ci;c++)for(U o=0;o<co;o++){
     U idx=((((o/16)*blocks+c/16)*taps+t)*16+o%16)*16+c%16;
     a[wt+(t*ci+c)*co+o]=fp(raw[off/2+idx]);
    }
    memcpy(a.data()+bias,raw.data()+bo/2,co*4);
    nodes.push_back({input,dst,iw,ih,ow,oh,ci,co,wt,bias,mode,scale,base,0,0,vh,pass,off,bo});
    input=dst;iw=ow;ih=oh;ci=co;
   }
   U flow=alloc(w*h*4),packed=lv==3?0:alloc(w*h*32);
   nodes.push_back({input,packed,iw,ih,w,h,16,32,0,0,lv==3?6u:5u,scale,base,prev,flow,vh,std::array<U,4>{54,83,112,149}[lv]});
   prev=flow;input=packed;
   if(!lv){
    input=alloc(w*h*8);
    nodes.push_back({packed,input,w,h,w/2,h/2,32,32,0,0,7,scale,base,0,0,vh,55});
   }
  }
  REQ(nodes.size()==57);
 }
 void validate(float* gpu,bool quant);
};

struct Packed{
 std::vector<Node> nodes;
 std::vector<float> image;
 struct Span{U from,to,count;bool half;};
 std::vector<Span> spans;
 U variant;
 Packed(Graph& g,U v):nodes(g.nodes),variant(v){
  // Compress selected contiguous arrays, keeping root addresses word-aligned.
  std::vector<std::pair<U,U>> ranges;
  for(auto n:nodes)if(n.mode<5){
   if(v)ranges.emplace_back(n.weights,n.bias-n.weights);
   if(v==2&&n.mode==3)ranges.emplace_back(n.dst,n.ow*n.oh*n.co);
  }
  U at=0;
  auto add=[&](U end,bool half){
   U start=U(image.size()),count=end-at;
   if(!count)return;
   REQ(end>=at&&count%4==0);
   image.resize(start+(half?count/2:count));
   if(half){
    auto h=(H*)(image.data()+start);
    for(U j=0;j<count;j++)h[j]=halfbits(g.a[at+j]);
   }else memcpy(image.data()+start,g.a.data()+at,count*4);
   spans.push_back({at,start,count,half});at=end;
  };
  for(auto [start,count]:ranges){add(start,false);add(start+count,true);}
  add(U(g.a.size()),false);
  auto translate=[&](U i)->U{
   for(auto r:spans)if(i>=r.from&&i<r.from+r.count){
    REQ(!r.half||i==r.from);return r.to+i-r.from;
   }
   STOP(22);return 0;
  };

  for(auto& n:nodes){

   for(U* pos:{&n.src,&n.dst,&n.weights,&n.bias,&n.base,&n.prev,&n.flow})*pos=translate(*pos);
  }
 }
};

}
namespace Blend{
struct Node{
 U src,dst,iw,ih,ow,oh,ci,co,wt,bias,mode,skip,head,pass,zero=0,pad=0;
 U off,bo;
};
constexpr U BASE=10354560;
float f8(unsigned char v){
 int e=(v>>3)&15,m=v&7;
 return (v&128?-1.f:1.f)*std::ldexp(float(e?8+m:m),e?e-10:-9);
}
struct Graph{
 std::vector<float>a;
 std::vector<Node> nodes;
 std::vector<unsigned char> raw;
 U W,Ht,input=0,result=0;
 U alloc(U count){U i=U(a.size());REQ(4*(i+count)<bytes);a.resize(i+count);return i;}
 Graph(U W,U Ht,bool forceReuse=false):W(W),Ht(Ht){
  raw.resize(302528);AssetStream f("cblend.local",std::ios::binary);REQ(f.read((char*)raw.data(),raw.size()));
  AssetStream table("clayers.csv");std::string line;getline(table,line);
  bool reuse=W>64||forceReuse;
  U slots[6]{};
  if(reuse)for(U& pos:slots)pos=alloc(W*Ht*32);
  input=reuse?slots[0]:alloc(W*Ht*24);
  U s=input,w=W,h=Ht,C=24,res=0,skip48=0;
  auto add=[&](U pass,U mode,U out,U head=0){
   U wo=0,bo=0,id=0;
   if(mode!=7){
    REQ(bool(getline(table,line))&&sscanf_s(line.c_str(),"%u,%u,%u",&id,&wo,&bo)==3&&id==pass);
    wo-=BASE;bo-=BASE;
   }
   U ow=mode==1?w/2:(mode==5||mode==6?w*2:w),oh=mode==1?h/2:(mode==5||mode==6?h*2:h);
   if(mode==2)res=s;
   U ci=mode==3?(out/2):C;
   U n=mode==2?head:ci;
   U taps=mode==0||mode==2?9:mode==1||mode==5||mode==6?4:1;
   U skip=mode==5?skip48:mode==3||mode==4?res:0;
   U wt=0,bias=0;
   if(mode!=7){
    bool fp16=pass==154||pass==156||pass==188;
    U blocks=(n+15)/16;
    REQ(bo-wo==blocks*16*out*taps*(fp16?2:1));
    wt=alloc(taps*n*out/2);bias=alloc(out);memcpy(a.data()+bias,raw.data()+bo,out*4);
    for(U t=0;t<taps;t++)for(U c=0;c<n;c++)for(U o=0;o<out;o++){
     U j=mode==5?(t*out+o)*n+c:((((o/16)*blocks+c/16)*taps+t)*16+o%16)*16+c%16;
     H v=fp16?((H*)(raw.data()+wo))[j]:halfbits(f8(raw[wo+j]));
     ((H*)(a.data()+wt))[(t*n+c)*out+o]=v;
    }
   }
   U d=0;
   if(!reuse)d=alloc(ow*oh*out);
   else{
    bool found=false;
    for(U addr:slots)if(addr!=input&&addr!=s&&addr!=skip48&&addr!=skip&&(mode!=2||addr!=res)){
     d=addr;found=true;break;
    }
    REQ(found);
   }
   nodes.push_back({s,d,w,h,ow,oh,ci,out,wt,bias,mode,skip,head?head:n,pass,0,0,wo,bo});
   s=d;w=ow;h=oh;C=out;
  };
  auto block=[&](U pass,U channels,U partial){
   add(pass,2,partial,partial);add(pass,3,channels*2,partial);add(pass,4,channels);
  };
  add(154,0,32);add(156,1,48);
  for(U i=158;i<=164;i+=2)block(i,48,16);
  skip48=s;add(166,1,64);
  for(U i=168;i<=176;i+=2)block(i,64,32);
  add(176,5,48);skip48=0;
  for(U i=178;i<=184;i+=2)block(i,48,16);
  add(186,6,32);add(188,0,16);add(188,7,5);
  REQ(nodes.size()==46&&w==W&&h==Ht);result=s;
 }
};

}

std::vector<H> features(){
 std::vector<H> raw(45568/2),data(16*MB/2,0);
 AssetStream model("abranch.local",std::ios::binary);
 REQ(model.read((char*)raw.data(),45568));
 const U offsets[]={0,4224,22784,41344},bias[]={4096,22656,41216,45440};
 const U weights[]={0,8192,32768,57344},bo[]={1024,18432,18432,2048};
 const U output[]={2*MB,5*MB,8*MB,11*MB};
 float biases[4][32]{};
 for(U i=0;i<4;i++){
  U taps=(i==1||i==2)?9:4,C=i?32:3,N=i==3?6:32;
  for(U t=0;t<taps;t++)for(U c=0;c<C;c++)for(U o=0;o<N;o++){
   U src=(((o/16*(i?2:1)+c/16)*taps+t)*16+o%16)*16+c%16;
   data[weights[i]/2+(t*C+c)*(i==3?8:32)+o]=raw[offsets[i]/2+src+(i==0)];
  }
  memcpy(biases[i],raw.data()+bias[i]/2,N*4);
  memcpy(data.data()+(weights[i]+bo[i])/2,biases[i],N*4);
 }
 return data;
}
