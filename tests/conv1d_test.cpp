// Single 1D convolution (no padding) on Intel GNA hardware vs naive int64 reference.
// Usage: conv1d_test W F KW [accel: hw|sw]   (input [1,W], filters [F,KW], int16 in/weights, int32 out)
// STRIDE env selects the stride (default 1).
// Native 1D limits: W and KW must be multiples of 8, F must be a multiple of 4.
#include "gna2-api.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <memory>
#include <cinttypes>

static void* customAlloc(uint32_t n){ return malloc(n); }

static void chk(Gna2Status s, const char* w){
  if(s != Gna2StatusSuccess){
    uint32_t sz = Gna2StatusGetMaxMessageLength();
    std::unique_ptr<char[]> m(new char[sz]());
    Gna2StatusGetMessage(s, m.get(), sz);
    printf("FAIL %s: %s\n", w, m.get());
    exit(2);
  }
}

int main(int argc, char** argv){
  if(argc < 4){ printf("usage: %s W F KW [hw|sw]\n", argv[0]); return 1; }
  uint32_t W = atoi(argv[1]), F = atoi(argv[2]), KW = atoi(argv[3]);
  bool hw = argc < 5 || strcmp(argv[4], "sw") != 0;
  uint32_t stride = getenv("STRIDE") ? atoi(getenv("STRIDE")) : 1;
  if(W < KW || stride == 0 || W % 8 || KW % 8 || F % 4){
    printf("invalid shape: W=%u F=%u KW=%u stride=%u (need W%%8=0, KW%%8=0, F%%4=0, W>=KW)\n",
        W, F, KW, stride);
    return 1;
  }
  uint32_t OW = (W - KW) / stride + 1;
  srand(1);
  std::vector<int16_t> in(W), wt(F * KW);
  std::vector<int32_t> bias(F);
  for(auto& x : in) x = (rand() % 101) - 50;
  for(auto& x : wt) x = (rand() % 21) - 10;
  for(auto& x : bias) x = (rand() % 2001) - 1000;

  uint32_t n; chk(Gna2DeviceGetCount(&n), "count"); uint32_t dev = n - 1;
  Gna2DeviceVersion v = Gna2DeviceVersionSoftwareEmulation;
  Gna2DeviceGetVersion(dev, &v); printf("device version 0x%x\n", (unsigned)v);
  chk(Gna2DeviceOpen(dev), "open");

  auto up = [](uint32_t x){ return Gna2RoundUpTo64(x); };
  uint32_t sIn = up(in.size() * 2), sOut = up(OW * F * 4), sW = up(wt.size() * 2), sB = up(F * 4);
  uint32_t rw = Gna2RoundUp(sIn + sOut, 0x1000), req = rw + sW + sB + 4096, got;
  void* mem;
  chk(Gna2MemoryAlloc(req, &got, &mem), "alloc");
  uint8_t* p = (uint8_t*)mem;
  auto* pin = (int16_t*)p; memcpy(pin, in.data(), in.size() * 2); p += sIn;
  auto* pout = (int32_t*)p; memset(pout, 0, sOut); p = (uint8_t*)mem + rw;
  auto* pw = (int16_t*)p; memcpy(pw, wt.data(), wt.size() * 2); p += sW;
  auto* pb = (int32_t*)p; memcpy(pb, bias.data(), F * 4);

  Gna2Tensor tin = Gna2TensorInit2D(1, W, Gna2DataTypeInt16, pin);
  Gna2Tensor tout = Gna2TensorInit3D(1, OW, F, Gna2DataTypeInt32, pout);
  Gna2Tensor tw = Gna2TensorInit2D(F, KW, Gna2DataTypeInt16, pw);
  Gna2Tensor tb = Gna2TensorInit1D(F, Gna2DataTypeInt32, pb);
  Gna2Tensor tact = Gna2TensorInitDisabled();
  Gna2Shape strideSh = Gna2ShapeInit1D(stride);
  Gna2BiasMode biasMode = Gna2BiasModeDefault;
  Gna2Operation op{};
  chk(Gna2OperationInitConvolution(&op, customAlloc, &tin, &tout, &tw, &tb, &tact, &strideSh, &biasMode), "initconv");

  Gna2Model model{1, &op}; uint32_t mid;
  chk(Gna2ModelCreate(dev, &model, &mid), "modelcreate");
  { Gna2ModelError me{}; Gna2ModelGetLastError(&me); std::vector<char> mb(Gna2ModelErrorGetMaxMessageLength() + 1, 0); Gna2ModelErrorGetMessage(&me, mb.data(), (uint32_t)mb.size()); printf("last model error: reason=%d src.op=%u src.item=%d value=%lld\n  msg: %s\n", (int)me.Reason, me.Source.OperationIndex, (int)me.Source.Type, (long long)me.Value, mb.data()); }

  uint32_t cfg; chk(Gna2RequestConfigCreate(mid, &cfg), "cfgcreate");
  chk(Gna2RequestConfigSetOperandBuffer(cfg, 0, 0, pin), "in");
  chk(Gna2RequestConfigSetOperandBuffer(cfg, 0, 1, pout), "out");
  chk(Gna2RequestConfigSetAccelerationMode(cfg, hw ? Gna2AccelerationModeHardware : Gna2AccelerationModeSoftware), "accel");
  uint32_t rid; chk(Gna2RequestEnqueue(cfg, &rid), "enqueue"); chk(Gna2RequestWait(rid, 60000), "wait");

  long long bad = 0, maxd = 0;
  for(uint32_t ox = 0; ox < OW; ox++) for(uint32_t f = 0; f < F; f++){
    long long acc = bias[f];
    for(uint32_t kx = 0; kx < KW; kx++)
      acc += (long long)in[ox * stride + kx] * wt[f * KW + kx];
    long long got_ = pout[ox * F + f]; long long d = llabs(got_ - acc);
    if(d) bad++;
    if(d > maxd) maxd = d;
  }
  printf("conv1d W=%u F=%u KW=%u stride=%u mode=%s: mismatches=%lld/%u maxdiff=%lld\n",
      W, F, KW, stride, hw ? "hardware" : "software", bad, OW * F, maxd);

  Gna2RequestConfigRelease(cfg); Gna2ModelRelease(mid); Gna2MemoryFree(mem); Gna2DeviceClose(dev);
  return 0;
}
