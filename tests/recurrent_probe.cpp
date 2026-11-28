// Recurrent probe: single Recurrent layer run in software and on GNA hardware
// on the same libgna build, both checked against a naive int64 reference.
//
// Usage: recurrent_probe [K M H DELAY [SEED]]
//   K     - input feature vector length (multiple of 8)
//   M     - output feature vector length (multiple of 32)
//   H     - number of input vectors / recurrence steps (1..8)
//   DELAY - feedback delay in steps (1..H)
//
// Env: GNA_ACCEL=sw    software only
//      REC_ORDER=fb   feedback weights first in each row (default: input first)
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

// Saturation is reported as a warning status; the output is still complete.
static void chkWarn(Gna2Status s, const char* w)
{
    if (s == Gna2StatusWarningArithmeticSaturation) return;
    chk(s, w);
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

// Builds the model, runs one request in the given acceleration mode and
// returns the raw output.  The output buffer has DELAY*M*4 zero bytes in
// front of it: the library derives the feedback buffer as
// output - DELAY*M*sizeof(int16).
static Run runOnce(uint32_t dev, uint32_t K, uint32_t M, uint32_t H,
    uint32_t delay, const std::vector<int16_t>& in, const std::vector<int16_t>& wt,
    const std::vector<int32_t>& bias, Gna2AccelerationMode accel)
{
    Run result;
    result.out.assign(static_cast<size_t>(H) * M, 0);

    const uint32_t gap = delay * M * 2u;
    const uint32_t sIn = up64(H * K * 2u);
    const uint32_t sGap = up64(gap);
    const uint32_t sOut = up64(H * M * 2u);
    const uint32_t sW = up64(M * (M + K) * 2u);
    const uint32_t sB = up64(M * 4u);
    const uint32_t sSeg = up64(2u * sizeof(Gna2PwlSegment));
    const uint32_t rw = Gna2RoundUp(sIn + sGap + sOut, 0x1000);
    const uint32_t req = rw + sW + sB + sSeg + 4096;

    uint32_t got = 0;
    void* mem = nullptr;
    chk(Gna2MemoryAlloc(req, &got, &mem), "alloc");
    uint8_t* p = static_cast<uint8_t*>(mem);
    auto* pin = reinterpret_cast<int16_t*>(p);
    std::memcpy(pin, in.data(), in.size() * 2u);
    p += sIn;
    std::memset(p, 0, sGap);
    p += sGap;
    auto* pout = reinterpret_cast<int16_t*>(p);
    std::memset(pout, 0, sOut);
    p = static_cast<uint8_t*>(mem) + rw;
    auto* pw = reinterpret_cast<int16_t*>(p);
    std::memcpy(pw, wt.data(), wt.size() * 2u);
    p += sW;
    auto* pb = reinterpret_cast<int32_t*>(p);
    std::memcpy(pb, bias.data(), M * 4u);
    p += sB;
    // Recurrent requires a real activation operand; this PWL is an exact
    // identity over the test range: y = ((x - xBase) * 256) >> 8 + 0.
    // Every operand buffer must live inside memory from Gna2MemoryAlloc:
    // CompiledModel validates each tensor buffer against device allocations.
    // Segment formula: y = ((x - xBase) * slope) >> (xBase & 3) + yBase,
    // so the first segment carries yBase = xBase to make it an identity.
    auto* pseg = reinterpret_cast<Gna2PwlSegment*>(p);
    pseg[0] = { -32768, -32768, 256 };
    pseg[1] = { 0, 0, 256 };

    // Gna2OperationInit* performs shallow assignment, so all tensors and the
    // delay parameter must stay alive until Gna2ModelCreate().
    Gna2Tensor tin = Gna2TensorInit2D(H, K, Gna2DataTypeInt16, pin);
    Gna2Tensor tout = Gna2TensorInit2D(H, M, Gna2DataTypeInt16, pout);
    Gna2Tensor tw = Gna2TensorInit2D(M, M + K, Gna2DataTypeInt16, pw);
    Gna2Tensor tb = Gna2TensorInit1D(M, Gna2DataTypeInt32, pb);
    Gna2Tensor tact = Gna2TensorInitActivation(2, pseg);
    uint32_t delayArg = delay;

    Gna2Operation op{};
    chk(Gna2OperationInitRecurrent(&op, customAlloc, &tin, &tout, &tw, &tb,
        &tact, &delayArg), "initrecurrent");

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
    chkWarn(Gna2RequestWait(rid, 60000), "wait");

    for (size_t i = 0; i < static_cast<size_t>(H) * M; i++)
        result.out[i] = pout[i];

    Gna2RequestConfigRelease(cfg);
    Gna2ModelRelease(mid);
    Gna2MemoryFree(mem);
    return result;
}

// Recurrence along H steps: row h sees the delayed copy of its own outputs
// (rows before the output buffer are zero).  The output tensor is Int16, so
// every step result saturates to int16 before it becomes a feedback value.
static std::vector<int32_t> reference(uint32_t K, uint32_t M, uint32_t H,
    uint32_t delay, bool fbFirst, const std::vector<int16_t>& in,
    const std::vector<int16_t>& wt, const std::vector<int32_t>& bias)
{
    std::vector<int32_t> ref(static_cast<size_t>(H) * M, 0);
    for (uint32_t h = 0; h < H; h++)
    {
        for (uint32_t m = 0; m < M; m++)
        {
            long long acc = bias[m];
            const int16_t* row = &wt[static_cast<size_t>(m) * (M + K)];
            const int16_t* wIn = fbFirst ? row + M : row;
            const int16_t* wFb = fbFirst ? row : row + K;
            for (uint32_t i = 0; i < K; i++)
                acc += static_cast<long long>(in[static_cast<size_t>(h) * K + i]) * wIn[i];
            if (h >= delay)
            {
                const int32_t* prev = &ref[static_cast<size_t>(h - delay) * M];
                for (uint32_t r = 0; r < M; r++)
                    acc += static_cast<long long>(prev[r]) * wFb[r];
            }
            if (acc > 32767) acc = 32767;
            if (acc < -32768) acc = -32768;
            ref[static_cast<size_t>(h) * M + m] = static_cast<int32_t>(acc);
        }
    }
    return ref;
}

static void compare(const char* name, const std::vector<int32_t>& got,
    const std::vector<int32_t>& ref)
{
    size_t bad = 0;
    long long maxd = 0;
    size_t firstBad = 0;
    for (size_t i = 0; i < ref.size(); i++)
    {
        const long long d = std::llabs(static_cast<long long>(got[i]) - ref[i]);
        if (d)
        {
            if (!bad) firstBad = i;
            bad++;
        }
        if (d > maxd) maxd = d;
    }
    std::printf("  %s: mismatches=%zu/%zu maxdiff=%lld",
        name, bad, ref.size(), maxd);
    if (bad)
        std::printf(" first[%zu] got=%d ref=%" PRId32, firstBad, got[firstBad], ref[firstBad]);
    std::printf("\n");
}

int main(int argc, char** argv)
{
    const uint32_t K = arg(argc, argv, 1, 8);
    const uint32_t M = arg(argc, argv, 2, 32);
    const uint32_t H = arg(argc, argv, 3, 4);
    const uint32_t delay = arg(argc, argv, 4, 1);
    const uint32_t seed = arg(argc, argv, 5, 1);
    if (K < 8 || K % 8 != 0 || M < 32 || M % 32 != 0 || H < 1 || H > 8 ||
        delay < 1 || delay > H)
    {
        std::printf("invalid shape (K mult of 8, M mult of 32, 1<=H<=8, 1<=delay<=H)\n");
        return 2;
    }

    const char* order = std::getenv("REC_ORDER");
    const bool fbFirst = order && std::strcmp(order, "fb") == 0;

    std::srand(seed);
    std::vector<int16_t> in(static_cast<size_t>(H) * K);
    std::vector<int16_t> wt(static_cast<size_t>(M) * (M + K));
    std::vector<int32_t> bias(M);
    for (auto& x : in) x = static_cast<int16_t>((std::rand() % 33) - 16);
    // Keep feedback weights small so the int16 recurrence does not saturate.
    for (uint32_t m = 0; m < M; m++)
        for (uint32_t c = 0; c < M + K; c++)
        {
            const bool isFb = fbFirst ? (c < M) : (c >= K);
            wt[static_cast<size_t>(m) * (M + K) + c] = static_cast<int16_t>(
                isFb ? (std::rand() % 3) - 1 : (std::rand() % 9) - 4);
        }
    for (auto& x : bias) x = (std::rand() % 401) - 200;

    uint32_t n = 0;
    chk(Gna2DeviceGetCount(&n), "count");
    const uint32_t dev = n - 1;
    Gna2DeviceVersion v = Gna2DeviceVersionSoftwareEmulation;
    Gna2DeviceGetVersion(dev, &v);
    std::printf("device version 0x%x\n", static_cast<unsigned>(v));
    chk(Gna2DeviceOpen(dev), "open");

    const std::vector<int32_t> ref = reference(K, M, H, delay, fbFirst, in, wt, bias);
    // Reference with feedback weights zeroed - used by REC_DEBUG to see whether
    // the executed kernel applies the feedback term at all.
    std::vector<int16_t> wtNoFb = wt;
    for (uint32_t m = 0; m < M; m++)
    {
        int16_t* row = &wtNoFb[static_cast<size_t>(m) * (M + K)];
        int16_t* wFb = fbFirst ? row : row + K;
        for (uint32_t r = 0; r < M; r++) wFb[r] = 0;
    }
    const std::vector<int32_t> refNoFb = reference(K, M, H, delay, fbFirst, in, wtNoFb, bias);
    const bool debug = std::getenv("REC_DEBUG") != nullptr;
    int bad = 0;

    Run sw = runOnce(dev, K, M, H, delay, in, wt, bias,
        Gna2AccelerationModeSoftware);
    if (sw.status != Gna2StatusSuccess)
    {
        std::printf("software run not supported: 0x%x\n", sw.status);
        bad = 1;
    }
    else
    {
        compare("sw vs ref", sw.out, ref);
        if (debug)
        {
            compare("sw vs refNoFb", sw.out, refNoFb);
            for (uint32_t h = 0; h < H; h++)
            {
                std::printf("  h=%u got:", h);
                for (uint32_t m = 0; m < M; m++)
                    std::printf(" %d", sw.out[static_cast<size_t>(h) * M + m]);
                std::printf(" | ref:");
                for (uint32_t m = 0; m < M; m++)
                    std::printf(" %d", ref[static_cast<size_t>(h) * M + m]);
                std::printf(" | nofb:");
                for (uint32_t m = 0; m < M; m++)
                    std::printf(" %d", refNoFb[static_cast<size_t>(h) * M + m]);
                std::printf("\n");
            }
        }
    }

    if (std::getenv("GNA_ACCEL") && std::strcmp(std::getenv("GNA_ACCEL"), "sw") == 0)
    {
        Gna2DeviceClose(dev);
        return 0;
    }

    Run hw = runOnce(dev, K, M, H, delay, in, wt, bias,
        Gna2AccelerationModeHardware);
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

    std::printf("recurrent K=%u M=%u H=%u delay=%u order=%s\n",
        K, M, H, delay, fbFirst ? "fb_first" : "in_first");
    Gna2DeviceClose(dev);
    return bad;
}
