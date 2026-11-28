// Single 2D convolution (3x3, stride 1, zero-pad 1 in H) on Intel GNA hardware vs naive int64 reference.
// Usage: conv_test H W C F [accel: hw|sw]   (NHWC input, F filters 3x3xC, int16 in/weights, int32 out)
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
  bool hw = argc<6 || strcmp(argv[5],"sw")!=0;
  const uint32_t KH=3,KW=3; const uint32_t PH=getenv("PH")?atoi(getenv("PH")):1, PW=getenv("PW")?atoi(getenv("PW")):0;
  uint32_t OH=H+2*PH-KH+1, OW=W+2*PW-KW+1;
  srand(1);
  bool w8=getenv("W8")!=nullptr; std::vector<int16_t> in(H*W*C), wt(F*KH*KW*C); std::vector<int32_t> bias(F);
  for (auto& x : in) x = (rand()%101)-50;
  for (auto& x : wt) x = (rand()%21)-10;
  for (auto& x : bias) x = (rand()%2001)-1000;
  uint32_t n; chk(Gna2DeviceGetCount(&n),"count"); uint32_t dev=n-1;
  Gna2DeviceVersion v=Gna2DeviceVersionSoftwareEmulation; Gna2DeviceGetVersion(dev,&v); printf("device version 0x%x\n",(unsigned)v);
  chk(Gna2DeviceOpen(dev),"open");
  auto up=[](uint32_t x){return Gna2RoundUpTo64(x);} ;
  uint32_t sIn=up(in.size()*2), sOut=up(OH*OW*F*4), sW=up(wt.size()*2), sB=up(F*4);
  uint32_t rw=Gna2RoundUp(sIn+sOut,0x1000), req=rw+sW+sB+4096, got; void* mem;
  chk(Gna2MemoryAlloc(req,&got,&mem),"alloc");
  uint8_t* p=(uint8_t*)mem; auto* pin=(int16_t*)p; memcpy(pin,in.data(),in.size()*2); p+=sIn;
  auto* pout=(int32_t*)p; memset(pout,0,sOut); p=(uint8_t*)mem+rw;
  auto* pw=(int16_t*)p; if(w8){ int8_t* q=(int8_t*)pw; for(size_t i=0;i<wt.size();i++) q[i]=(int8_t)wt[i]; } else memcpy(pw,wt.data(),wt.size()*2); p+=sW; auto* pb=(int32_t*)p; memcpy(pb,bias.data(),F*4);
  Gna2Tensor tin=Gna2TensorInit3D(H,W,C,Gna2DataTypeInt16,pin); tin.Shape.NumberOfDimensions=4; tin.Shape.Dimensions[0]=1;tin.Shape.Dimensions[1]=H;tin.Shape.Dimensions[2]=W;tin.Shape.Dimensions[3]=C;
  Gna2Tensor tout=Gna2TensorInit4D(1,OH,OW,F,Gna2DataTypeInt32,pout);
  Gna2Tensor tw=Gna2TensorInit4D(F,KH,KW,C,w8?Gna2DataTypeInt8:Gna2DataTypeInt16,pw);
  Gna2Tensor tb=Gna2TensorInit1D(F,Gna2DataTypeInt32,pb);
  Gna2Tensor tact=Gna2TensorInitDisabled();
  Gna2Shape stride=Gna2ShapeInit2D(1,1); Gna2Shape pad=Gna2ShapeInit2D(PH,PW);
  Gna2Operation op{}; chk(Gna2OperationInitConvolution(&op,customAlloc,&tin,&tout,&tw,&tb,&tact,&stride,nullptr),"initconv");
  op.Parameters[0]=&stride; // zero padding as parameter 5 (see API docs)
  void** params=(void**)customAlloc(sizeof(void*)*6); op.NumberOfParameters=6; for(int i=0;i<6;i++) params[i]=nullptr;
  // re-init with explicit params: stride (0), bias mode default (1), pooling (2,3,4) unused, zeroPadding (5)
  op.Parameters=params; params[0]=&stride; params[5]=&pad;
  Gna2Model model{1,&op}; uint32_t mid; chk(Gna2ModelCreate(dev,&model,&mid),"modelcreate");
  { Gna2ModelError me{}; Gna2ModelGetLastError(&me); std::vector<char> mb(Gna2ModelErrorGetMaxMessageLength()+1,0); Gna2ModelErrorGetMessage(&me,mb.data(),(uint32_t)mb.size()); printf("last model error: reason=%d src.op=%u src.item=%d value=%lld\n  msg: %s\n",(int)me.Reason,me.Source.OperationIndex,(int)me.Source.Type,(long long)me.Value,mb.data()); }
  uint32_t cfg; chk(Gna2RequestConfigCreate(mid,&cfg),"cfgcreate");
  chk(Gna2RequestConfigSetOperandBuffer(cfg,0,0,pin),"in"); chk(Gna2RequestConfigSetOperandBuffer(cfg,0,1,pout),"out");
  chk(Gna2RequestConfigSetAccelerationMode(cfg, hw?Gna2AccelerationModeHardware:Gna2AccelerationModeSoftware),"accel");
  uint32_t rid; chk(Gna2RequestEnqueue(cfg,&rid),"enqueue"); chk(Gna2RequestWait(rid,60000),"wait");
  // reference
  long long bad=0,maxd=0; 
  for(uint32_t oy=0;oy<OH;oy++)for(uint32_t ox=0;ox<OW;ox++)for(uint32_t f=0;f<F;f++){
    long long acc=bias[f];
    for(uint32_t ky=0;ky<KH;ky++)for(uint32_t kx=0;kx<KW;kx++){ int iy=(int)oy+ky-PH, ix=(int)ox+kx-PW; if(iy<0||iy>=(int)H||ix<0||ix>=(int)W) continue;
      for(uint32_t c=0;c<C;c++) acc+=(long long)in[((size_t)iy*W+ix)*C+c]*wt[(((size_t)f*KH+ky)*KW+kx)*C+c]; }
    long long got_=pout[((size_t)oy*OW+ox)*F+f]; long long d=llabs(got_-acc); if(d) bad++; if(d>maxd) maxd=d; }
  printf("conv H=%u W=%u C=%u F=%u mode=%s: mismatches=%lld/%u maxdiff=%lld\n",H,W,C,F,hw?"hardware":"software",bad,OH*OW*F,maxd);
  Gna2RequestConfigRelease(cfg); Gna2ModelRelease(mid); Gna2MemoryFree(mem); Gna2DeviceClose(dev); return 0; }
