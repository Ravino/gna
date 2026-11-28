// Layout regression: separate bias allocation after a multi-page buffer.
#include "gna2-api.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <memory>
#include <cinttypes>
static void* customAlloc(uint32_t n){ return malloc(n); }
static void chk(Gna2Status s,const char* w){
  if(s!=Gna2StatusSuccess){ uint32_t sz=Gna2StatusGetMaxMessageLength(); std::unique_ptr<char[]> m(new char[sz]()); Gna2StatusGetMessage(s,m.get(),sz); printf("FAIL %s: %s\n",w,m.get()); exit(2);} }
int main(int argc,char**argv){
  uint32_t H=atoi(argv[1]),W=atoi(argv[2]),C=atoi(argv[3]),F=atoi(argv[4]);
  const uint32_t KH=3,KW=3,PH=1,PW=0;
  uint32_t OH=H+2*PH-KH+1, OW=W+2*PW-KW+1;
  srand(1);
  std::vector<int16_t> in(H*W*C), wt(F*KH*KW*C); std::vector<int32_t> bias(F);
  for (auto& x : in) x = (rand()%101)-50;
  for (auto& x : wt) x = (rand()%21)-10;
  for (auto& x : bias) x = (rand()%2001)-1000;
  uint32_t n; chk(Gna2DeviceGetCount(&n),"count"); uint32_t dev=n-1;
  chk(Gna2DeviceOpen(dev),"open");
  auto up=[](uint32_t x){return Gna2RoundUpTo64(x);} ;
  uint32_t sIn=up(in.size()*2), sOut=up(OH*OW*F*4), sW=up(wt.size()*2), sB=up(F*4);
  uint32_t rw=Gna2RoundUp(sIn+sOut,0x1000);
  uint32_t gotA; void* memA; chk(Gna2MemoryAlloc(rw+sW,&gotA,&memA),"allocA");
  uint8_t* p=(uint8_t*)memA; auto* pin=(int16_t*)p; memcpy(pin,in.data(),in.size()*2);
  auto* pout=(int32_t*)((uint8_t*)memA+sIn); memset(pout,0,sOut);
  auto* pw=(int16_t*)((uint8_t*)memA+rw); memcpy(pw,wt.data(),wt.size()*2);
  uint32_t gotB; void* memB; chk(Gna2MemoryAlloc(sB,&gotB,&memB),"allocB");
  auto* pb=(int32_t*)memB; memcpy(pb,bias.data(),F*4);
  printf("sizes: sIn=%u sOut=%u rw=%u sW=%u sB=%u serr=0 gotA=%u gotB=%u\n",sIn,sOut,rw,sW,sB,gotA,gotB);
  Gna2Tensor tin=Gna2TensorInit4D(1,H,W,C,Gna2DataTypeInt16,pin);
  Gna2Tensor tout=Gna2TensorInit4D(1,OH,OW,F,Gna2DataTypeInt32,pout);
  Gna2Tensor tw=Gna2TensorInit4D(F,KH,KW,C,Gna2DataTypeInt16,pw);
  Gna2Tensor tb=Gna2TensorInit1D(F,Gna2DataTypeInt32,pb);
  Gna2Tensor tact=Gna2TensorInitDisabled();
  Gna2Shape stride=Gna2ShapeInit2D(1,1); Gna2Shape pad=Gna2ShapeInit2D(PH,PW);
  Gna2Operation op{}; chk(Gna2OperationInitConvolution(&op,customAlloc,&tin,&tout,&tw,&tb,&tact,&stride,nullptr),"initconv");
  void** params=(void**)customAlloc(sizeof(void*)*6); op.NumberOfParameters=6; for(int i=0;i<6;i++) params[i]=nullptr;
  op.Parameters=params; params[0]=&stride; params[5]=&pad;
  Gna2Model model{1,&op}; uint32_t mid; chk(Gna2ModelCreate(dev,&model,&mid),"modelcreate");
  uint32_t cfg; chk(Gna2RequestConfigCreate(mid,&cfg),"cfgcreate");
  chk(Gna2RequestConfigSetOperandBuffer(cfg,0,0,pin),"in"); chk(Gna2RequestConfigSetOperandBuffer(cfg,0,1,pout),"out");
  chk(Gna2RequestConfigSetAccelerationMode(cfg,Gna2AccelerationModeHardware),"accel");
  uint32_t rid; chk(Gna2RequestEnqueue(cfg,&rid),"enqueue"); chk(Gna2RequestWait(rid,60000),"wait");
  long long bad=0,maxd=0;
  for(uint32_t oy=0;oy<OH;oy++)for(uint32_t ox=0;ox<OW;ox++)for(uint32_t f=0;f<F;f++){
    long long acc=bias[f];
    for(uint32_t ky=0;ky<KH;ky++)for(uint32_t kx=0;kx<KW;kx++){ int iy=(int)oy+ky-PH, ix=(int)ox+kx-PW; if(iy<0||iy>=(int)H||ix<0||ix>=(int)W) continue;
      for(uint32_t c=0;c<C;c++) acc+=(long long)in[((size_t)iy*W+ix)*C+c]*wt[(((size_t)f*KH+ky)*KW+kx)*C+c]; }
    long long d=llabs(pout[((size_t)oy*OW+ox)*F+f]-acc); if(d) bad++; if(d>maxd) maxd=d; }
  printf("bias-sep conv H=%u W=%u C=%u F=%u: mismatches=%lld/%u maxdiff=%lld\n",H,W,C,F,bad,OH*OW*F,maxd);
  Gna2RequestConfigRelease(cfg); Gna2ModelRelease(mid); Gna2MemoryFree(memA); Gna2MemoryFree(memB); Gna2DeviceClose(dev); return bad ? 1 : 0;
}
