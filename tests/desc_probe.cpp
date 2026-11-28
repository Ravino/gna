// Descriptor probe: single 2D convolution on GNA with configurable kernel,
// stride and zero padding.  Runs the model on hardware (or software with
// GNA_ACCEL=sw) and checks every output against a naive int64 reference.
//
// Usage: desc_probe H W C F [KH KW PH PW SH SW]
// Defaults: KH=KW=3 PH=1 PW=0 SH=SW=1
// Env: W8=1 selects int8 filter weights, GNA_ACCEL=sw forces software mode.
#include "gna2-api.h"

#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

static void* customAlloc(uint32_t n) { return malloc(n); }

static void chk(Gna2Status s, const char* w)
{
    if (s != Gna2StatusSuccess)
    {
        uint32_t sz = Gna2StatusGetMaxMessageLength();
        std::unique_ptr<char[]> m(new char[sz]());
        Gna2StatusGetMessage(s, m.get(), sz);
        std::printf("FAIL %s: %s\n", w, m.get());
        std::exit(2);
    }
}

static uint32_t arg(int argc, char** argv, int i, uint32_t def)
{
    return (i < argc) ? static_cast<uint32_t>(std::atoi(argv[i])) : def;
}

int main(int argc, char** argv)
{
    if (argc < 5)
    {
        std::printf("usage: %s H W C F [KH KW PH PW SH SW]\n", argv[0]);
        return 2;
    }

    const uint32_t H = arg(argc, argv, 1, 16);
    const uint32_t W = arg(argc, argv, 2, 16);
    const uint32_t C = arg(argc, argv, 3, 16);
    const uint32_t F = arg(argc, argv, 4, 8);
    const uint32_t KH = arg(argc, argv, 5, 3);
    const uint32_t KW = arg(argc, argv, 6, 3);
    const uint32_t PH = arg(argc, argv, 7, 1);
    const uint32_t PW = arg(argc, argv, 8, 0);
    const uint32_t SH = arg(argc, argv, 9, 1);
    const uint32_t SW = arg(argc, argv, 10, 1);

    if (SH == 0 || SW == 0 || KH == 0 || KW == 0 ||
        H + 2 * PH < KH || W + 2 * PW < KW)
    {
        std::printf("invalid shape\n");
        return 2;
    }

    const uint32_t OH = (H + 2 * PH - KH) / SH + 1;
    const uint32_t OW = (W + 2 * PW - KW) / SW + 1;
    const bool w8 = std::getenv("W8") != nullptr;
    const char* accelEnv = std::getenv("GNA_ACCEL");
    const bool useSoftware = accelEnv && std::strcmp(accelEnv, "sw") == 0;

    std::srand(1);
    std::vector<int16_t> in(H * W * C);
    std::vector<int16_t> wt(F * KH * KW * C);
    std::vector<int32_t> bias(F);
    for (auto& x : in) x = (std::rand() % 101) - 50;
    for (auto& x : wt) x = (std::rand() % 21) - 10;
    for (auto& x : bias) x = (std::rand() % 2001) - 1000;

    uint32_t n = 0;
    chk(Gna2DeviceGetCount(&n), "count");
    const uint32_t dev = n - 1;
    Gna2DeviceVersion v = Gna2DeviceVersionSoftwareEmulation;
    Gna2DeviceGetVersion(dev, &v);
    std::printf("device version 0x%x\n", static_cast<unsigned>(v));
    chk(Gna2DeviceOpen(dev), "open");

    auto up = [](uint32_t x) { return Gna2RoundUpTo64(x); };
    const uint32_t sIn = up(static_cast<uint32_t>(in.size() * 2));
    const uint32_t sOut = up(OH * OW * F * 4);
    const uint32_t sW = up(static_cast<uint32_t>(wt.size() * 2));
    const uint32_t sB = up(F * 4);
    const uint32_t rw = Gna2RoundUp(sIn + sOut, 0x1000);
    const uint32_t req = rw + sW + sB + 4096;
    uint32_t got = 0;
    void* mem = nullptr;
    chk(Gna2MemoryAlloc(req, &got, &mem), "alloc");

    uint8_t* p = static_cast<uint8_t*>(mem);
    auto* pin = reinterpret_cast<int16_t*>(p);
    std::memcpy(pin, in.data(), in.size() * 2);
    p += sIn;
    auto* pout = reinterpret_cast<int32_t*>(p);
    std::memset(pout, 0, sOut);
    p = static_cast<uint8_t*>(mem) + rw;
    auto* pw = reinterpret_cast<int16_t*>(p);
    if (w8)
    {
        auto* q = reinterpret_cast<int8_t*>(pw);
        for (size_t i = 0; i < wt.size(); i++) q[i] = static_cast<int8_t>(wt[i]);
    }
    else
    {
        std::memcpy(pw, wt.data(), wt.size() * 2);
    }
    p += sW;
    auto* pb = reinterpret_cast<int32_t*>(p);
    std::memcpy(pb, bias.data(), F * 4);

    Gna2Tensor tin = Gna2TensorInit3D(H, W, C, Gna2DataTypeInt16, pin);
    tin.Shape.NumberOfDimensions = 4;
    tin.Shape.Dimensions[0] = 1;
    tin.Shape.Dimensions[1] = H;
    tin.Shape.Dimensions[2] = W;
    tin.Shape.Dimensions[3] = C;
    Gna2Tensor tout = Gna2TensorInit4D(1, OH, OW, F, Gna2DataTypeInt32, pout);
    Gna2Tensor tw = Gna2TensorInit4D(F, KH, KW, C,
        w8 ? Gna2DataTypeInt8 : Gna2DataTypeInt16, pw);
    Gna2Tensor tb = Gna2TensorInit1D(F, Gna2DataTypeInt32, pb);
    Gna2Tensor tact = Gna2TensorInitDisabled();
    Gna2Shape stride = Gna2ShapeInit2D(SH, SW);
    Gna2Shape pad = Gna2ShapeInit2D(PH, PW);

    Gna2Operation op{};
    chk(Gna2OperationInitConvolution(&op, customAlloc, &tin, &tout, &tw, &tb,
        &tact, &stride, nullptr), "initconv");

    void** params = static_cast<void**>(customAlloc(sizeof(void*) * 6));
    op.NumberOfParameters = 6;
    for (int i = 0; i < 6; i++) params[i] = nullptr;
    op.Parameters = params;
    params[0] = &stride;
    params[5] = &pad;

    Gna2Model model{1, &op};
    uint32_t mid = 0;
    const Gna2Status createStatus = Gna2ModelCreate(dev, &model, &mid);
    {
        Gna2ModelError me{};
        Gna2ModelGetLastError(&me);
        std::vector<char> mb(Gna2ModelErrorGetMaxMessageLength() + 1, 0);
        Gna2ModelErrorGetMessage(&me, mb.data(), static_cast<uint32_t>(mb.size()));
        std::printf("last model error: reason=%d src.op=%u src.item=%d value=%lld\n  msg: %s\n",
            static_cast<int>(me.Reason), me.Source.OperationIndex,
            static_cast<int>(me.Source.Type), static_cast<long long>(me.Value), mb.data());
    }
    chk(createStatus, "modelcreate");

    uint32_t cfg = 0;
    chk(Gna2RequestConfigCreate(mid, &cfg), "cfgcreate");
    chk(Gna2RequestConfigSetOperandBuffer(cfg, 0, 0, pin), "in");
    chk(Gna2RequestConfigSetOperandBuffer(cfg, 0, 1, pout), "out");
    chk(Gna2RequestConfigSetAccelerationMode(cfg,
        useSoftware ? Gna2AccelerationModeSoftware : Gna2AccelerationModeHardware), "accel");
    uint32_t rid = 0;
    chk(Gna2RequestEnqueue(cfg, &rid), "enqueue");
    chk(Gna2RequestWait(rid, 60000), "wait");

    long long bad = 0;
    long long maxd = 0;
    for (uint32_t oy = 0; oy < OH; oy++)
    for (uint32_t ox = 0; ox < OW; ox++)
    for (uint32_t f = 0; f < F; f++)
    {
        long long acc = bias[f];
        for (uint32_t ky = 0; ky < KH; ky++)
        for (uint32_t kx = 0; kx < KW; kx++)
        {
            const int iy = static_cast<int>(oy * SH + ky) - static_cast<int>(PH);
            const int ix = static_cast<int>(ox * SW + kx) - static_cast<int>(PW);
            if (iy < 0 || iy >= static_cast<int>(H) ||
                ix < 0 || ix >= static_cast<int>(W))
                continue;
            for (uint32_t c = 0; c < C; c++)
                acc += static_cast<long long>(in[(static_cast<size_t>(iy) * W + ix) * C + c]) *
                       wt[((static_cast<size_t>(f) * KH + ky) * KW + kx) * C + c];
        }
        const long long g = pout[(static_cast<size_t>(oy) * OW + ox) * F + f];
        const long long d = llabs(g - acc);
        if (d) bad++;
        if (d > maxd) maxd = d;
    }

    std::printf("conv H=%u W=%u C=%u F=%u KH=%u KW=%u PH=%u PW=%u SH=%u SW=%u: "
                "mismatches=%lld/%u maxdiff=%lld\n",
        H, W, C, F, KH, KW, PH, PW, SH, SW, bad, OH * OW * F, maxd);

    Gna2RequestConfigRelease(cfg);
    Gna2ModelRelease(mid);
    Gna2MemoryFree(mem);
    Gna2DeviceClose(dev);
    return 0;
}
