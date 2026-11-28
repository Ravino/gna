// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * GNA_ArchCPkg.cpp - GNA 3.5 hardware parameter builder ("gnahw").
 *
 * Exposes the GNA3_NewLD/CpyLD/FreeLD/SetConfig/GetConfig/PopLD entry
 * points used by HwModuleInterface.  The uArch parameters of a layer
 * descriptor are computed locally; the implementation is split into
 * cr_d0.cpp, cr_d1.cpp, cr_adapt.cpp, cr_layout.cpp, cr_ascent.cpp and
 * cr_popld.cpp, with the shared helpers in gnahw_internal.h.
 *
 * Licensed under LGPL-2.1-or-later.
 *
 * Numeric model:
 *   - 32-bit integer arithmetic wraps; doubles are binary64, floats binary32.
 *   - Conversions to and from floating point truncate toward zero.
 *   - Invalid inputs that would trap in some implementations are hardened
 *     here and marked HARDEN.
 */

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "GNA_ArchCPkg.h"
#include "gnahw_internal.h"

uint32_t g_cfg00 = 0;
uint32_t g_cfg04 = 0;
uint32_t g_cfg08 = 0;
uint32_t g_cfg0c = 0;
uint32_t g_cfg10 = 0;
uint32_t g_cfg14 = 0;
uint32_t g_cfg18 = 0;
uint32_t g_cfg20 = 0;
uint32_t g_cfg24 = 0;
uint32_t g_cfg28 = 0;
uint32_t g_cfg2c = 0;
uint32_t g_cfg30 = 0;
uint32_t g_cfg40 = 0;
uint32_t g_cfg44 = 0;
uint32_t g_cfg48 = 0;
uint32_t g_cfg4c = 0;
uint32_t g_cfg50 = 0;
uint32_t g_cfg54 = 0;
uint32_t g_cfg58 = 0;
uint32_t g_cfg5c = 0;
uint32_t g_cfg60 = 0;
uint32_t g_cfg64 = 0;
uint32_t g_cfg68 = 0;

namespace {

constexpr uint32_t kConfigCount = 20;
const uint32_t kConfigs[kConfigCount][10] = {
    {2000, 0x14, 0, 6, 0, 0, 0x18, 2, 0x3f000000u, 0},
    {3000, 0x1e, 0, 8, 1, 2, 0x20, 2, 0x3f000000u, 0},
    {3100, 0x1f, 1, 8, 1, 2, 0x20, 2, 0x3f000000u, 0},
    {3500, 0x23, 0, 8, 1, 2, 0x20, 8, 0x3f000000u, 1},
    {3501, 0x23, 0, 8, 1, 2, 0x20, 8, 0x3f000000u, 1},
    {3502, 0x23, 0, 8, 1, 2, 0x20, 8, 0x3f000000u, 1},
    {3503, 0x23, 0, 8, 1, 2, 0x20, 8, 0x3f000000u, 1},
    {3504, 0x23, 1, 8, 1, 2, 0x20, 8, 0x3f000000u, 0},
    {3505, 0x23, 1, 8, 1, 2, 0x20, 8, 0x3f000000u, 0},
    {3600, 0x24, 1, 8, 1, 8, 0x20, 8, 0x3f000000u, 0},
    {3601, 0x24, 1, 8, 1, 8, 0x20, 8, 0x3f000000u, 0},
    {3602, 0x24, 1, 8, 1, 8, 0x20, 8, 0x3f000000u, 0},
    {3603, 0x24, 1, 8, 1, 8, 0x20, 8, 0x3f000000u, 0},
    {3604, 0x24, 1, 8, 1, 8, 0x20, 8, 0x3f000000u, 0},
    {4000, 0x28, 1, 2, 1, 8, 0x08, 2, 0x3f000000u, 0},
    {4001, 0x28, 1, 8, 1, 8, 0x20, 8, 0x3f000000u, 0},
    {4002, 0x28, 1, 2, 1, 8, 0x08, 2, 0x3f000000u, 0},
    {4003, 0x28, 1, 2, 1, 8, 0x08, 2, 0x3f000000u, 0},
    {4004, 0x28, 1, 4, 1, 8, 0x10, 2, 0x3f000000u, 0},
    {9999, 0x63, 1, 8, 1, 8, 0x20, 8, 0x3f000000u, 0},
};

const uint32_t kProfiles[7][5] = {
    {0x14, 0x2000, 0x000, 0x000, 0x000},
    {0x1e, 0x2000, 0x400, 0x000, 0x000},
    {0x1f, 0x2000, 0x400, 0x000, 0x000},
    {0x23, 0x0000, 0x2000, 0x800, 0x400},
    {0x24, 0x0000, 0x2000, 0x800, 0x400},
    {0x28, 0x0000, 0x2000, 0x800, 0x400},
    {0x63, 0x0000, 0x2000, 0x800, 0x400},
};

const uint32_t kBlacklistEmpty[] = {0};
const uint32_t kBlacklistB1[] = {499, 501, 502, 503, 505, 506, 507,
                                 508, 509, 510, 511, 0};
const uint32_t kBlacklistB2[] = {251, 253, 254, 255, 0};
const uint32_t kBlacklistB4[] = {127, 0};
const uint32_t* const kBlacklists[8] = {
    kBlacklistEmpty, kBlacklistB1, kBlacklistB2, nullptr,
    kBlacklistB4,    nullptr,       nullptr,      nullptr,
};

const uint32_t kSmallDeviceList[] = {
    0x14, 0x18, 0x94, 0x98, 0x114, 0x118, 0x194, 0x198,
    0x214, 0x218, 0x294, 0x298, 0x314, 0x318, 0x394, 0x398, 0,
};

bool blacklist_contains(const uint32_t* list, uint32_t value)
{
    for (; *list != 0; ++list) {
        if (*list == value)
            return true;
        if (*list >= value)
            return false;
    }
    return false;
}

bool validator_small_device(const uint8_t* ld, uint16_t kwg, uint16_t rem)
{
    const uint32_t mode = cr::rd32(ld, 0xf0);

    if (mode == 2) {

        if (kwg > 1 && (kwg & 1u))
            return false;
        if (rem > 1 && (rem & 1u))
            return false;
    } else if (mode > 2) {

        if (mode != 4)
            return false;
    } else if (mode == 1) {

        if (kwg > 2 && (kwg & 3u))
            return false;
        if (rem > 2 && (rem & 3u))
            return false;
    }

    if (cr::rd32(ld, 4) != 0x30)
        return true;
    if (cr::rd64(ld, 0xf0) != 0x100000001ULL)
        return true;

    if (kwg != 0 && blacklist_contains(kSmallDeviceList, kwg))
        return false;
    if (rem != 0 && blacklist_contains(kSmallDeviceList, rem))
        return false;
    return true;
}

}

bool GNA3_SetConfig(GNA3_Cfg_t config)
{
    const uint32_t cfg = (uint32_t)config;

    if (g_cfg68 == cfg)
        return true;

    int32_t found = -1;
    for (uint32_t i = 0; i < kConfigCount; ++i) {
        if (kConfigs[i][0] == cfg) {
            if (found != -1)
                return false;
            found = (int32_t)i;
        }
    }
    if (found == -1)
        return false;

    g_cfg68 = cfg;
    const uint32_t* rec = kConfigs[found];
    g_cfg40 = rec[0];
    g_cfg44 = rec[1];
    g_cfg48 = rec[2];
    g_cfg4c = rec[3];
    g_cfg50 = rec[4];
    g_cfg54 = rec[5];
    g_cfg58 = rec[6];
    g_cfg5c = rec[7];
    g_cfg60 = rec[8];
    g_cfg64 = rec[9];

    uint32_t prow;
    switch (g_cfg44) {
    case 0x14:
        prow = 0;
        break;
    case 0x1e:
        prow = 1;
        break;
    case 0x1f:
        prow = 2;
        break;
    case 0x23:
        prow = 3;
        break;
    case 0x24:
        prow = 4;
        break;
    case 0x28:
        prow = 5;
        break;
    case 0x63:
        prow = 6;
        break;
    default:
        return false;
    }

    g_cfg18 = 0x200;
    g_cfg20 = kProfiles[prow][0];
    g_cfg24 = kProfiles[prow][1];
    g_cfg28 = kProfiles[prow][2];
    g_cfg2c = kProfiles[prow][3];
    g_cfg30 = kProfiles[prow][4];

    g_cfg00 = g_cfg4c << 4;
    const uint32_t lim = g_cfg58 << 10;
    const double x = (double)(uint64_t)lim;
    g_cfg04 = (uint32_t)(int64_t)(0.25 * x);
    g_cfg08 = g_cfg04;
    g_cfg0c = (uint32_t)(int64_t)(0.5 * x);
    g_cfg10 = g_cfg04 * 2u;
    g_cfg14 = g_cfg0c + g_cfg04;
    return true;
}

bool GNA3_GetConfig(GNA3_Cfg_t* config)
{
    if (!config)
        return false;
    *config = (GNA3_Cfg_t)g_cfg68;
    return g_cfg68 != 0;
}

GNA3_LD_t* GNA3_NewLD(void)
{

    GNA3_LD_t* ld = (GNA3_LD_t*)std::malloc(sizeof(GNA3_LD_t));
    if (!ld)
        return nullptr;
    std::memset(ld, 0, sizeof(GNA3_LD_t));
    return ld;
}

void GNA3_FreeLD(GNA3_LD_t* ld)
{

    if (!ld)
        return;
    if (ld->OwnedBuffer)
        std::free(ld->OwnedBuffer);
    std::free(ld);
}

GNA3_LD_t* GNA3_CpyLD(const GNA3_LD_t* source)
{
    if (!source)
        return nullptr;

    GNA3_LD_t* dst = GNA3_NewLD();
    if (!dst)
        return nullptr;
    std::memcpy(dst, source, sizeof(GNA3_LD_t));

    const void* srcOwned = source->OwnedBuffer;
    if (!srcOwned)
        return dst;

    uint32_t size;
    std::memcpy(&size, srcOwned, sizeof(size));
    void* owned = std::malloc(size);
    dst->OwnedBuffer = owned;
    if (!owned) {

        GNA3_FreeLD(dst);
        return nullptr;
    }
    if (size != 0)
        std::memcpy(owned, srcOwned, size);
    return dst;
}

bool GNA3_PopLD(GNA3_LD_t* ld)
{
    if (!ld)
        return false;
    return cr_PopLD(reinterpret_cast<uint8_t*>(ld));
}

bool GNA3_IsAvailable(void)
{
    return true;
}

bool cr_Validator(const uint8_t* ld)
{

    const uint16_t kwg = cr::rd16(ld, 0x48);
    if (kwg == 0)
        return false;

    const uint16_t kNum = cr::rd16(ld, 0xe8);
    const uint32_t rem = (uint32_t)(uint16_t)(kNum % kwg);
    (void)(kNum / kwg);

    const int32_t bPrec = cr::rdi32(ld, 0x10c);
    if (bPrec < 0 || bPrec > 7)
        return false;
    const uint32_t* const list = kBlacklists[bPrec];
    if (!list)
        return false;

    if (list[0] != 0) {
        if (blacklist_contains(list, kwg))
            return false;
        if (rem != 0 && blacklist_contains(list, rem))
            return false;
    }

    const uint32_t dev = g_cfg44;
    if ((uint32_t)(dev - 0x1e) <= 1u)
        return validator_small_device(ld, kwg, (uint16_t)rem);
    uint32_t ok = (dev == 0x28) | (dev == 0x63);
    ok |= ((uint32_t)(dev - 0x23) <= 1u);
    return ok != 0;
}

static double chooser_ceil(double x)
{
    const double ax = cr::cr_abs_bits(x);
    if (!(ax < 4503599627370496.0))
        return x;
    const int64_t t = (int64_t)x;
    double d = (double)t;
    const bool gt = !(x <= d);
    if (gt)
        d += 1.0;
    return cr::cr_or_sign_bits(d, x);
}

uint8_t cr_Chooser(uint8_t* ld)
{
    uint32_t u = cr::rd8(ld, 0x4f);
    if (u == 0)
        return 1;

    const uint32_t bound = g_cfg4c;
    const int32_t dev = (int32_t)g_cfg44;
    const uint32_t kwg = cr::rd16(ld, 0x48);
    const uint32_t knum = cr::rd16(ld, 0xe8);

    const double kprod =
        (double)(uint32_t)((uint32_t)cr::rd16(ld, 0x158) * (uint32_t)cr::rd16(ld, 0xde));

    uint8_t snap[0x8c];
    std::memcpy(snap, ld + 0x44, sizeof(snap));

    double prev = 0.0;

    if (u > bound || kwg < u) {
        std::memcpy(ld + 0x44, snap, sizeof(snap));
        return 1;
    }

    for (;;) {

        const uint32_t c = (uint32_t)(uint8_t)u;

        if (c == 0) {
            std::memcpy(ld + 0x44, snap, sizeof(snap));
            return 1;
        }
        cr::wr8(ld, 0x4f, (uint8_t)c);

        const uint32_t q1 = cr::rd32(ld, 0x124) / c;
        uint32_t kc = kwg / c;
        if (kwg % c != 0)
            ++kc;

        double xmm10;
        if ((uint8_t)g_cfg64 != 0 && (uint8_t)c == 8 && kwg <= 8)
            xmm10 = 1.5;
        else
            xmm10 = (double)(uint64_t)bound / (double)(int32_t)c;

        const double a = kprod / (double)(uint64_t)q1;
        const double ratio1 = a / chooser_ceil(a);

        const double kwgOverUt = (double)(int32_t)kwg / (double)(int32_t)c;
        const double ratio2 = kwgOverUt / chooser_ceil(kwgOverUt);

        double score = ratio2 * ratio1;
        const double v = (double)(int32_t)kc / xmm10;

        score *= (1.0 < v) ? 1.0 : v;

        if (dev > 0x22) {
            uint32_t r10 = (uint32_t)cr::rd16(ld, 0x88) * cr::rd32(ld, 0x84);
            const uint32_t eax = (uint32_t)cr::rd16(ld, 0x82) * r10;

            if (q1 == 0) {
                std::memcpy(ld + 0x44, snap, sizeof(snap));
                return 1;
            }
            const uint32_t edi = eax / q1 + (eax % q1 != 0);
            r10 *= cr::rd32(ld, 0x118);
            const uint32_t width = (bound / c) << 4;
            const uint32_t r15 = cr::rd16(ld, 0xdc);
            float ratio;
            if (r15 == 0) {

                const float zero = 0.0f;
                ratio = (float)(uint32_t)edi / zero;
            } else {
                uint32_t r9 = 0, carry = 0;
                for (uint32_t i = 0; i != r15; ++i) {
                    const uint32_t ecx = r10 + carry;
                    r9 += (ecx - 1) / width + 1;
                    carry = ecx % width;
                }
                ratio = (float)(uint32_t)edi / (float)(uint64_t)r9;
            }
            score *= (double)ratio;
        }

        bool accept;
        if (kwg < knum)
            accept = score >= prev;
        else if (kwg > knum)
            accept = false;
        else
            accept = score > prev;

        if (accept) {

            if (!cr_Layout(ld)) {
                std::memcpy(ld + 0x44, snap, sizeof(snap));
                return 1;
            }
            cr::wr8(ld, 0x44, 1);
            u *= 2;
            std::memcpy(snap, ld + 0x44, sizeof(snap));
            prev = score;
            const uint8_t nc = (uint8_t)u;
            const uint32_t nbound = g_cfg4c;
            if (nc > nbound || (uint32_t)nc > kwg) {
                std::memcpy(ld + 0x44, snap, sizeof(snap));
                return 1;
            }
        } else {

            u *= 2;
            const uint8_t nc = (uint8_t)u;
            if (nc > bound || (uint32_t)nc > kwg) {
                std::memcpy(ld + 0x44, snap, sizeof(snap));
                return 1;
            }
        }
    }
}
