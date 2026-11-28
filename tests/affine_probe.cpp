// Affine probe: single FullyConnectedAffine layer run in software and on GNA
// hardware on the same libgna build, both checked against a naive int64
// reference.
//
// Usage: affine_probe [W H B]
//   W - input vector length (multiple of 8)
//   H - number of outputs (multiple of 8)
//   B - batch size (number of input vectors)
//
// Env: GNA_ACCEL=sw runs software only.
#include "gna2-api.h"

#include <cinttypes>
#include <cmath>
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

static uint32_t up64(uint32_t x) { return Gna2RoundUpTo64(x); }

struct Run
{
    std::vector<int32_t> out;
    Gna2Status status = Gna2StatusSuccess;
};

// Builds the model, optionally runs one request in the given acceleration mode
// and returns the raw output.
static Run runOnce(uint32_t dev, uint32_t W, uint32_t H, uint32_t B,
    const std::vector<int16_t>& in, const std::vector<int16_t>& wt,
    const std::vector<int32_t>& bias, Gna2AccelerationMode accel)
{
    Run result;
    result.out.assign(static_cast<size_t>(H) * B, 0);

    const uint32_t sIn = up64(W * B * 2u);
    const uint32_t sOut = up64(H * B * 4u);
    const uint32_t sW = up64(H * W * 2u);
    const uint32_t sB = up64(H * 4u);
    const uint32_t rw = Gna2RoundUp(sIn + sOut, 0x1000);
    const uint32_t req = rw + sW + sB + 4096;

    uint32_t got = 0;
    void* mem = nullptr;
    chk(Gna2MemoryAlloc(req, &got, &mem), "alloc");
    uint8_t* p = static_cast<uint8_t*>(mem);
    auto* pin = reinterpret_cast<int16_t*>(p);
    std::memcpy(pin, in.data(), in.size() * 2u);
    p += sIn;
    auto* pout = reinterpret_cast<int32_t*>(p);
    std::memset(pout, 0, sOut);
    p = static_cast<uint8_t*>(mem) + rw;
    auto* pw = reinterpret_cast<int16_t*>(p);
    std::memcpy(pw, wt.data(), wt.size() * 2u);
    p += sW;
    auto* pb = reinterpret_cast<int32_t*>(p);
    std::memcpy(pb, bias.data(), H * 4u);

    // Gna2OperationInit* performs shallow assignment, so all tensors must stay
    // alive until Gna2ModelCreate().
    Gna2Tensor tin = Gna2TensorInit2D(W, B, Gna2DataTypeInt16, pin);
    Gna2Tensor tout = Gna2TensorInit2D(H, B, Gna2DataTypeInt32, pout);
    Gna2Tensor tw = Gna2TensorInit2D(H, W, Gna2DataTypeInt16, pw);
    Gna2Tensor tb = Gna2TensorInit1D(H, Gna2DataTypeInt32, pb);
    Gna2Tensor tact = Gna2TensorInitDisabled();

    Gna2Operation op{};
    chk(Gna2OperationInitFullyConnectedAffine(&op, customAlloc, &tin, &tout,
        &tw, &tb, &tact), "initaffine");

    Gna2Model model{1, &op};
    uint32_t mid = 0;
    const Gna2Status cs = Gna2ModelCreate(dev, &model, &mid);
    if (cs != Gna2StatusSuccess)
    {
        Gna2ModelError me{};
        Gna2ModelGetLastError(&me);
        std::vector<char> mb(Gna2ModelErrorGetMaxMessageLength() + 1, 0);
        Gna2ModelErrorGetMessage(&me, mb.data(), static_cast<uint32_t>(mb.size()));
        std::printf("model error: reason=%d src.op=%u src.item=%d value=%lld\n  msg: %s\n",
            static_cast<int>(me.Reason), me.Source.OperationIndex,
            static_cast<int>(me.Source.Type), static_cast<long long>(me.Value), mb.data());
        chk(cs, "modelcreate");
    }

    uint32_t cfg = 0;
    chk(Gna2RequestConfigCreate(mid, &cfg), "cfgcreate");
    chk(Gna2RequestConfigSetOperandBuffer(cfg, 0, 0, pin), "in");
    chk(Gna2RequestConfigSetOperandBuffer(cfg, 0, 1, pout), "out");
    result.status = Gna2RequestConfigSetAccelerationMode(cfg, accel);
    if (result.status != Gna2StatusSuccess)
    {
        Gna2RequestConfigRelease(cfg);
        Gna2ModelRelease(mid);
        Gna2MemoryFree(mem);
        return result;
    }
    uint32_t rid = 0;
    chk(Gna2RequestEnqueue(cfg, &rid), "enqueue");
    chk(Gna2RequestWait(rid, 60000), "wait");

    std::memcpy(result.out.data(), pout, static_cast<size_t>(H) * B * 4u);

    Gna2RequestConfigRelease(cfg);
    Gna2ModelRelease(mid);
    Gna2MemoryFree(mem);
    return result;
}

// out[h][b] = bias[h] + sum_w in[w][b] * wt[h][w]
static std::vector<int32_t> reference(uint32_t W, uint32_t H, uint32_t B,
    const std::vector<int16_t>& in, const std::vector<int16_t>& wt,
    const std::vector<int32_t>& bias)
{
    std::vector<int32_t> ref(static_cast<size_t>(H) * B, 0);
    for (uint32_t h = 0; h < H; h++)
    for (uint32_t b = 0; b < B; b++)
    {
        long long acc = bias[h];
        for (uint32_t w = 0; w < W; w++)
            acc += static_cast<long long>(in[static_cast<size_t>(w) * B + b]) *
                   wt[static_cast<size_t>(h) * W + w];
        ref[static_cast<size_t>(h) * B + b] = static_cast<int32_t>(acc);
    }
    return ref;
}

static void compare(const char* name, const std::vector<int32_t>& got,
    const std::vector<int32_t>& ref)
{
    size_t bad = 0;
    long long maxd = 0;
    for (size_t i = 0; i < ref.size(); i++)
    {
        const long long d = std::llabs(static_cast<long long>(got[i]) - ref[i]);
        if (d) bad++;
        if (d > maxd) maxd = d;
    }
    std::printf("  %s: mismatches=%zu/%zu maxdiff=%lld\n",
        name, bad, ref.size(), maxd);
}

int main(int argc, char** argv)
{
    const uint32_t W = arg(argc, argv, 1, 32);
    const uint32_t H = arg(argc, argv, 2, 8);
    const uint32_t B = arg(argc, argv, 3, 1);
    if (W < 8 || W % 8 != 0 || H < 8 || H % 8 != 0 || B < 1)
    {
        std::printf("invalid shape (W and H multiples of 8)\n");
        return 2;
    }

    std::srand(1);
    std::vector<int16_t> in(static_cast<size_t>(W) * B);
    std::vector<int16_t> wt(static_cast<size_t>(H) * W);
    std::vector<int32_t> bias(H);
    for (auto& x : in) x = static_cast<int16_t>((std::rand() % 101) - 50);
    for (auto& x : wt) x = static_cast<int16_t>((std::rand() % 21) - 10);
    for (auto& x : bias) x = (std::rand() % 2001) - 1000;

    uint32_t n = 0;
    chk(Gna2DeviceGetCount(&n), "count");
    const uint32_t dev = n - 1;
    Gna2DeviceVersion v = Gna2DeviceVersionSoftwareEmulation;
    Gna2DeviceGetVersion(dev, &v);
    std::printf("device version 0x%x\n", static_cast<unsigned>(v));
    chk(Gna2DeviceOpen(dev), "open");

    const std::vector<int32_t> ref = reference(W, H, B, in, wt, bias);
    int bad = 0;

    Run sw = runOnce(dev, W, H, B, in, wt, bias, Gna2AccelerationModeSoftware);
    if (sw.status != Gna2StatusSuccess)
    {
        std::printf("software run not supported: 0x%x\n", sw.status);
        bad = 1;
    }
    else
    {
        compare("sw vs ref", sw.out, ref);
    }

    if (std::getenv("GNA_ACCEL") && std::strcmp(std::getenv("GNA_ACCEL"), "sw") == 0)
    {
        Gna2DeviceClose(dev);
        return 0;
    }

    Run hw = runOnce(dev, W, H, B, in, wt, bias, Gna2AccelerationModeHardware);
    if (hw.status != Gna2StatusSuccess)
    {
        std::printf("hardware run not supported: 0x%x\n", hw.status);
        Gna2DeviceClose(dev);
        return 3;
    }
    compare("hw vs ref", hw.out, ref);
    if (sw.status == Gna2StatusSuccess)
    {
        compare("hw vs sw", hw.out, sw.out);
    }

    std::printf("affine W=%u H=%u B=%u\n", W, H, B);
    Gna2DeviceClose(dev);
    return bad;
}
