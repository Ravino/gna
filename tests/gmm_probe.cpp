// GMM probe: minimal Gaussian Mixture Model scoring model run twice on the
// same libgna build - in software and on GNA hardware - and compared.
//
// Usage: gmm_probe [S M W [SEED]]
//   S - number of GMM states (output H)
//   M - number of mixtures per state
//   W - feature vector length (multiple of 8, 24..96)
//
// Env: GNA_ACCEL=sw runs software only.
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

static uint32_t up64(uint32_t x) { return Gna2RoundUpTo64(x); }

struct Run
{
    std::vector<uint32_t> score;
    Gna2Status status = Gna2StatusSuccess;
};

// Builds the model, optionally runs one request in the given acceleration mode
// and returns the raw output scores.
static Run runOnce(uint32_t dev, uint32_t S, uint32_t M, uint32_t W,
    const std::vector<uint8_t>& in, const std::vector<uint8_t>& means,
    const std::vector<uint8_t>& inv, const std::vector<uint32_t>& cons,
    const std::vector<uint8_t>& interleavedData,
    uint32_t maxScore, Gna2AccelerationMode accel)
{
    Run result;
    result.score.assign(S, 0);
    const bool interleaved = !interleavedData.empty();

    const uint32_t sIn = up64(static_cast<uint32_t>(in.size()));
    const uint32_t sOut = up64(S * 4u);
    const uint32_t sMean = up64(static_cast<uint32_t>(means.size()));
    const uint32_t sInv = up64(static_cast<uint32_t>(inv.size()));
    const uint32_t sCons = up64(static_cast<uint32_t>(cons.size() * 4u));
    const uint32_t sInt = up64(static_cast<uint32_t>(interleavedData.size()));
    const uint32_t rw = Gna2RoundUp(sIn + sOut, 0x1000);
    const uint32_t req = rw + (interleaved ? sInt : sMean + sInv + sCons) + 4096;

    uint32_t got = 0;
    void* mem = nullptr;
    chk(Gna2MemoryAlloc(req, &got, &mem), "alloc");
    uint8_t* p = static_cast<uint8_t*>(mem);
    auto* pin = p;
    std::memcpy(pin, in.data(), in.size());
    p += sIn;
    auto* pout = reinterpret_cast<uint32_t*>(p);
    std::memset(pout, 0, sOut);
    p = static_cast<uint8_t*>(mem) + rw;

    Gna2Tensor tin = Gna2TensorInit2D(1, W, Gna2DataTypeUint8, pin);
    Gna2Tensor tout = Gna2TensorInit2D(S, 1, Gna2DataTypeUint32, pout);
    // Gna2OperationInit* performs shallow assignment, so these tensors must
    // stay alive until Gna2ModelCreate().
    Gna2Tensor tmean{};
    Gna2Tensor tinv{};
    Gna2Tensor tcons{};
    Gna2Tensor tint{};
    Gna2Operation op{};
    if (interleaved)
    {
        auto* pint = p;
        std::memcpy(pint, interleavedData.data(), interleavedData.size());
        tint = Gna2TensorInit3D(S, M, W, Gna2DataTypeUint8, pint);
        chk(Gna2OperationInitGmmInterleaved(&op, customAlloc, &tin, &tout,
            &tint, &maxScore), "initgmmint");
    }
    else
    {
        auto* pmean = p;
        std::memcpy(pmean, means.data(), means.size());
        p += sMean;
        auto* pinv = p;
        std::memcpy(pinv, inv.data(), inv.size());
        p += sInv;
        auto* pcons = reinterpret_cast<uint32_t*>(p);
        std::memcpy(pcons, cons.data(), cons.size() * 4u);

        tmean = Gna2TensorInit3D(S, M, W, Gna2DataTypeUint8, pmean);
        tinv = Gna2TensorInit3D(S, M, W, Gna2DataTypeUint8, pinv);
        tcons = Gna2TensorInit2D(S, Gna2RoundUp(M, 2u), Gna2DataTypeUint32, pcons);
        chk(Gna2OperationInitGmm(&op, customAlloc, &tin, &tout, &tmean, &tinv,
            &tcons, &maxScore), "initgmm");
    }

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

    std::memcpy(result.score.data(), pout, S * 4u);

    Gna2RequestConfigRelease(cfg);
    Gna2ModelRelease(mid);
    Gna2MemoryFree(mem);
    return result;
}

int main(int argc, char** argv)
{
    const uint32_t S = arg(argc, argv, 1, 4);
    const uint32_t M = arg(argc, argv, 2, 2);
    const uint32_t W = arg(argc, argv, 3, 32);
    const uint32_t seed = arg(argc, argv, 4, 1);
    if (W < 24 || W > 96 || W % 8 != 0 || S < 1 || M < 1)
    {
        std::printf("invalid shape (W multiple of 8, 24..96)\n");
        return 2;
    }

    std::srand(static_cast<unsigned>(seed));
    std::vector<uint8_t> in(W);
    std::vector<uint8_t> means(S * M * W);
    std::vector<uint8_t> inv(S * M * W);
    std::vector<uint32_t> cons(S * Gna2RoundUp(M, 2u));
    for (auto& x : in) x = static_cast<uint8_t>(std::rand() % 256);
    for (auto& x : means) x = static_cast<uint8_t>(std::rand() % 256);
    for (auto& x : inv) x = static_cast<uint8_t>(std::rand() % 64);
    for (auto& x : cons) x = static_cast<uint32_t>(std::rand() % 65536);
    const uint32_t maxScore = 0x7FFFFFFF;

    uint32_t n = 0;
    chk(Gna2DeviceGetCount(&n), "count");
    const uint32_t dev = n - 1;
    Gna2DeviceVersion v = Gna2DeviceVersionSoftwareEmulation;
    Gna2DeviceGetVersion(dev, &v);
    std::printf("device version 0x%x\n", static_cast<unsigned>(v));
    chk(Gna2DeviceOpen(dev), "open");

    // Optional interleaved layout: per state means[M*W], inv[M*W],
    // constants[roundUp(M,2)] packed into one 8B-aligned block.
    std::vector<uint8_t> interleavedData;
    const char* layout = std::getenv("GMM_LAYOUT");
    if (layout && std::strcmp(layout, "interleaved") == 0)
    {
        const uint32_t consPerState = Gna2RoundUp(M, 2u);
        interleavedData.reserve(S * (M * W + M * W + consPerState * 4u));
        for (uint32_t s = 0; s < S; s++)
        {
            interleavedData.insert(interleavedData.end(),
                means.begin() + s * M * W, means.begin() + (s + 1) * M * W);
            interleavedData.insert(interleavedData.end(),
                inv.begin() + s * M * W, inv.begin() + (s + 1) * M * W);
            const uint8_t* cp = reinterpret_cast<const uint8_t*>(&cons[s * consPerState]);
            interleavedData.insert(interleavedData.end(), cp, cp + consPerState * 4u);
        }
    }

    Run sw = runOnce(dev, S, M, W, in, means, inv, cons, interleavedData, maxScore,
        Gna2AccelerationModeSoftware);
    if (sw.status != Gna2StatusSuccess)
    {
        std::printf("software run not supported: 0x%x\n", sw.status);
        Gna2DeviceClose(dev);
        return 3;
    }
    std::printf("sw:");
    for (uint32_t i = 0; i < S; i++) std::printf(" %" PRIu32, sw.score[i]);
    std::printf("\n");

    if (std::getenv("GNA_ACCEL") && std::strcmp(std::getenv("GNA_ACCEL"), "sw") == 0)
    {
        Gna2DeviceClose(dev);
        return 0;
    }

    Run hw = runOnce(dev, S, M, W, in, means, inv, cons, interleavedData, maxScore,
        Gna2AccelerationModeHardware);
    if (hw.status != Gna2StatusSuccess)
    {
        std::printf("hardware run not supported: 0x%x\n", hw.status);
        Gna2DeviceClose(dev);
        return 3;
    }
    std::printf("hw:");
    for (uint32_t i = 0; i < S; i++) std::printf(" %" PRIu32, hw.score[i]);
    std::printf("\n");

    uint32_t bad = 0;
    long long maxd = 0;
    for (uint32_t i = 0; i < S; i++)
    {
        long long d = std::llabs(static_cast<long long>(hw.score[i]) - sw.score[i]);
        if (d) bad++;
        if (d > maxd) maxd = d;
    }
    std::printf("gmm S=%u M=%u W=%u layout=%s: mismatches=%u/%u maxdiff=%lld\n",
        S, M, W, interleavedData.empty() ? "flat" : "interleaved", bad, S, maxd);
    Gna2DeviceClose(dev);
    return bad ? 1 : 0;
}
