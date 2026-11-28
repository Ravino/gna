// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * cr_d1.cpp - second stage of the GNA 3.5 hardware-parameter builder.
 *
 * Computes the uArch schedule fields of the block at ld + 0x140.  All
 * arithmetic is 32-bit and wraps; conversions between integer and floating
 * point truncate toward zero.  `out` points inside `ld` (out == ld + 0x140),
 * so every access goes through the cr::rd... and cr::wr... accessors at the
 * point where the value is consumed; values are never cached across a
 * potentially aliasing store.
 *
 * The build uses -ffp-contract=off so no contraction changes results.
 * Status (return value): 0 success; 3, 4, 7, 8, 0x11, 0x19 validation
 * failures.
 */

#include "gnahw_internal.h"
#include <cstdint>

namespace {

int64_t d1_cvttsd2si64(double v)
{
    if (!(v >= -9223372036854775808.0))
        return INT64_MIN;
    if (!(v < 9223372036854775808.0))
        return INT64_MIN;
    return (int64_t)v;
}

int32_t d1_cvttsd2si32(double v)
{

    if (!(v > -2147483649.0))
        return INT32_MIN;
    if (!(v < 2147483648.0))
        return INT32_MIN;
    return (int32_t)v;
}

double d1_ceil_guarded(double v)
{
    if (cr::cr_abs_bits(v) < 4503599627370496.0) {
        const int64_t t = d1_cvttsd2si64(v);
        double d = (double)t;
        const bool gt = !(v <= d);
        if (gt)
            d = d + 1.0;
        return cr::cr_or_sign_bits(d, v);
    }
    return v;
}

double d1_plain_trunc_guarded(double v)
{
    if (cr::cr_abs_bits(v) < 4503599627370496.0) {
        const int64_t t = d1_cvttsd2si64(v);
        return cr::cr_or_sign_bits((double)t, v);
    }
    return v;
}

}

uint32_t cr_D1(uint8_t* ld, uint8_t* out)
{

    uint32_t eax = 0;
    uint32_t ecx = 0;
    uint32_t edx = 0;
    uint32_t r8d = 0;
    uint32_t r9d = 0;
    uint32_t r10d = 0;
    uint32_t r11d = 0;
    uint64_t q0 = 0;
    uint64_t q1 = 0;
    double x = 0.0;

    r8d = cr::rd32(ld, 4);

    eax = 0;

    if (r8d > 0x40u)
        goto L_1fa9d5;

    r9d = r8d;
    switch (r8d) {
    case 0x00u: goto L_1faab0;
    case 0x01u: goto L_1fa9d5;
    case 0x02u: goto L_1faab0;
    case 0x08u: goto L_1fa9f8;
    case 0x10u: goto L_1faab0;
    case 0x11u: goto L_1fab38;
    case 0x12u: goto L_1fab00;
    case 0x13u: goto L_1fab00;
    case 0x30u: goto L_1fa9f8;
    case 0x40u: goto L_1fa9f8;
    default:    goto L_1fa9d5;
    }

L_1fa93a:
    if (r8d != 0u)
        goto L_1fa9d5;
    ecx = cr::rd32(ld, 0xd4);
    eax = cr::rd32(ld, 0x108);
    r11d = 1;
    cr::wr16(out, 0x10, (uint16_t)r11d);
    cr::wr16(out, 0x12, (uint16_t)ecx);
    edx = ecx;
    ecx = cr::rd16(ld, 0xd0);
    cr::wr32(out, 0x1c, eax);
    cr::wr32(out, 0x14, ecx);
    ecx = 1;
    cr::wr16(out, 0x18, (uint16_t)ecx);

    if (eax == 0u)
        goto L_1fab7d;

L_1fa97e:
    if ((uint16_t)edx == 0)
        goto L_1faaa5;
    ecx = cr::rd32(out, 0x14);
    if (ecx == 0u)
        goto L_1faaa5;
    if (cr::rd16(out, 0x18) == 0)
        goto L_1faaa5;
    if (r8d == 0u)
        goto L_1fab7d;

L_1fa9a6:
    ecx = r8d - 2u;
    if (ecx > 0x3eu)
        goto L_1fa9d5;
    eax = 1;
    q0 = (uint64_t)1u << (ecx & 0x3fu);
    if (((uint32_t)q0 & 0x3c001u) != 0u)
        goto L_1fab7d;
    if ((q0 & 0x4000400000000040ULL) != 0ULL)
        goto L_1fad87;
    goto L_1fa9d5;

L_1fa9f8:
    edx = cr::rd16(ld, 0x132);
    eax = cr::rd32(ld, 0x104);
    r10d = 1;
    cr::wr16(out, 0x0, (uint16_t)r10d);
    cr::wr16(out, 0x2, (uint16_t)edx);
    edx = cr::rd32(ld, 0x134);
    cr::wr32(out, 0xc, eax);
    cr::wr32(out, 0x4, edx);
    edx = cr::rd16(ld, 0x138);
    cr::wr16(out, 0x8, (uint16_t)edx);

L_1faa2a:
    eax = eax - 1u;
    if (eax > 1u)
        goto L_1faaec;

L_1faa36:
    if (r8d > 0x13u)
        goto L_1fad30;
    if (r8d > 0x0fu)
        goto L_1fab75;
    if (r8d == 2u)
        goto L_1fb348;
    if (r8d != 8u)
        goto L_1fa93a;

    edx = cr::rd16(ld, 0xe8);
    eax = cr::rd32(ld, 0x108);
    r11d = 1;
    r10d = cr::rd16(ld, 0xde);
    cr::wr16(out, 0x12, (uint16_t)r11d);
    cr::wr16(out, 0x10, (uint16_t)edx);
    edx = 1;
    cr::wr32(out, 0x1c, eax);
    cr::wr32(out, 0x14, r10d);
    cr::wr16(out, 0x18, (uint16_t)edx);

L_1faa92:
    if (eax == 0u)
        goto L_1fad8f;
    if (cr::rd16(out, 0x10) != 0)
        goto L_1fb3b6;

L_1faaa5:
    eax = 4u;
    goto L_1fa9da;

L_1faaec:
    eax = 3u;
    goto L_1fa9da;

L_1faab0:
    edx = cr::rd32(ld, 0xd0);
    eax = cr::rd32(ld, 0x104);
    r11d = 1;
    cr::wr16(out, 0x0, (uint16_t)r11d);
    cr::wr16(out, 0x2, (uint16_t)edx);
    edx = cr::rd16(ld, 0xd8);
    cr::wr32(out, 0xc, eax);
    eax = eax - 1u;
    cr::wr32(out, 0x4, edx);
    edx = 1;
    cr::wr16(out, 0x8, (uint16_t)edx);
    if (eax <= 1u)
        goto L_1faa36;
    goto L_1faaec;

L_1fab00:
    edx = cr::rd16(ld, 0xd8);
    eax = cr::rd32(ld, 0x104);
    r11d = 1;
    cr::wr16(out, 0x0, (uint16_t)r11d);
    cr::wr16(out, 0x2, (uint16_t)edx);
    edx = cr::rd32(ld, 0xd0);
    cr::wr32(out, 0xc, eax);
    cr::wr32(out, 0x4, edx);
    edx = 1;
    cr::wr16(out, 0x8, (uint16_t)edx);
    goto L_1faa2a;

L_1fab38:
    edx = cr::rd16(ld, 0xd8);
    eax = cr::rd32(ld, 0x104);
    ecx = 1;
    r10d = 1;
    cr::wr16(out, 0x0, (uint16_t)ecx);
    cr::wr16(out, 0x2, (uint16_t)edx);
    edx = cr::rd16(ld, 0xd0);
    cr::wr32(out, 0xc, eax);
    eax = eax - 1u;
    cr::wr32(out, 0x4, edx);
    cr::wr16(out, 0x8, (uint16_t)r10d);
    if (eax > 1u)
        goto L_1faaec;

L_1fab75:
    cr::wr64(out, 0x10, 0);
    cr::wr64(out, 0x18, 0);

L_1fab7d:
    cr::wr64(out, 0x40, 0);
    cr::wr64(out, 0x48, 0);

L_1fab85:
    ecx = cr::rd32(ld, 0xf4);
    if (ecx == 0u)
        goto L_1fae30;
    eax = r8d - 0x30u;
    eax = eax & 0xffffffefu;
    edx = eax;
    if (eax == 0u)
        goto L_1faeb0;
    if (r8d != 8u)
        goto L_1fa9d5;

    eax = cr::rd32(ld, 0x120);
    edx = cr::rd16(ld, 0x182);
    r10d = cr::rd16(ld, 0xfc);
    cr::wr32(out, 0x5c, eax);
    eax = 1;
    cr::wr16(out, 0x50, (uint16_t)eax);
    eax = 1;
    if ((uint16_t)edx <= (uint16_t)r10d)
        goto L_1fac4f;

    eax = cr::rd16(ld, 0x100);
    edx = edx - r10d;
    x = (double)(int32_t)edx;
    x = x / (double)(int32_t)eax;
    x = x + 1.0;
    eax = (uint32_t)d1_cvttsd2si32(d1_ceil_guarded(x));

L_1fac4f:
    edx = cr::rd32(ld, 0x184);
    r10d = cr::rd16(ld, 0xfe);
    cr::wr16(out, 0x52, (uint16_t)eax);
    eax = 1;
    if (edx > r10d)
        goto L_1fb140;

L_1fac6f:
    cr::wr32(out, 0x54, eax);
    eax = cr::rd16(ld, 0xe8);
    cr::wr16(out, 0x58, (uint16_t)eax);

L_1fac7d:
    eax = cr::rd32(ld, 0x10c);
    if (eax == 0u)
        goto L_1fae46;

L_1fac8b:
    edx = cr::rd32(ld, 0x110);
    cr::wr32(out, 0x2c, eax);
    eax = 1;
    cr::wr16(out, 0x20, (uint16_t)eax);
    if (edx == 1u)
        goto L_1fae58;
    eax = 0x19u;
    if (edx != 0u)
        goto L_1fa9da;

    eax = r8d - 8u;
    if (eax > 0x38u)
        goto L_1fa9d5;
    q0 = 0x0100010000000001ULL;
    if (((q0 >> (eax & 0x3fu)) & 1ULL) == 0ULL)
        goto L_1fa9d5;
    eax = cr::rd16(ld, 0x180);
    cr::wr16(out, 0x20, (uint16_t)eax);
    eax = cr::rd16(ld, 0x182);
    cr::wr16(out, 0x22, (uint16_t)eax);
    eax = cr::rd32(ld, 0x184);
    cr::wr32(out, 0x24, eax);
    eax = cr::rd16(ld, 0x188);
    cr::wr16(out, 0x28, (uint16_t)eax);

L_1facfe:
    r10d = 0;
    cr::wr64(out, 0x30, 0);
    cr::wr16(out, 0x38, (uint16_t)r10d);
    cr::wr32(out, 0x3c, 0);

    if (r8d > 0x40u)
        goto L_1fa9d5;
    switch (r9d) {
    case 0x00u: goto L_1fb242;
    case 0x01u: goto L_1fa9d5;
    case 0x02u: goto L_1fb275;
    case 0x08u: goto L_1fb1c0;
    case 0x10u: goto L_1fb2c9;
    case 0x11u: goto L_1fb28f;
    case 0x12u: goto L_1fb1f8;
    case 0x13u: goto L_1fb1f8;
    case 0x30u: goto L_1fb1c0;
    case 0x40u: goto L_1fb1c0;
    default:    goto L_1fa9d5;
    }

L_1fad30:
    if (r8d == 0x30u)
        goto L_1fb308;
    if (r8d != 0x40u)
        goto L_1fa9d5;

    r10d = 1;
    eax = cr::rd32(ld, 0x108);
    edx = cr::rd16(ld, 0xdc);
    cr::wr16(out, 0x10, (uint16_t)r10d);
    ecx = cr::rd16(ld, 0x138);
    r10d = cr::rd16(ld, 0xde);
    cr::wr32(out, 0x1c, eax);
    cr::wr16(out, 0x12, (uint16_t)edx);
    cr::wr32(out, 0x14, r10d);
    cr::wr16(out, 0x18, (uint16_t)ecx);

L_1fad7a:
    if (eax == 0u)
        goto L_1fa9a6;
    goto L_1fa97e;

L_1fad87:
    r10d = cr::rd16(ld, 0xde);

L_1fad8f:
    edx = cr::rd8(ld, 0xe4);
    eax = cr::rd16(ld, 0x142);
    ecx = cr::rd16(ld, 0xe0);
    eax = eax + edx;
    edx = cr::rd8(ld, 0xe5);
    eax = eax + edx;
    edx = cr::rd16(ld, 0xdc);
    eax = eax - edx;

    if (ecx == 0u) {
        eax = 0x19u;
        goto L_1fa9da;
    }
    {
        const int32_t quot = (int32_t)eax / (int32_t)ecx;
        eax = (uint32_t)quot;
    }
    edx = cr::rd8(ld, 0xe7);
    ecx = eax + 1u;
    eax = cr::rd8(ld, 0xe6);
    eax = eax + edx;
    eax = eax + cr::rd32(ld, 0x144);
    edx = 0;
    eax = eax - r10d;
    r10d = cr::rd16(ld, 0xe2);

    if (r10d == 0u) {
        eax = 0x19u;
        goto L_1fa9da;
    }
    eax = eax / r10d;
    eax = eax + 1u;
    if (ecx > 0xffffu)
        goto L_1fb390;
    if (eax > 0xffffu)
        goto L_1fb390;
    edx = cr::rd32(ld, 0x11c);
    cr::wr32(out, 0x44, eax);
    eax = cr::rd16(ld, 0xe8);
    cr::wr16(out, 0x42, (uint16_t)ecx);
    cr::wr32(out, 0x4c, edx);
    edx = 1;
    cr::wr16(out, 0x40, (uint16_t)edx);
    cr::wr16(out, 0x48, (uint16_t)eax);
    goto L_1fab85;

L_1fae30:
    eax = cr::rd32(ld, 0x10c);
    cr::wr64(out, 0x50, 0);
    cr::wr64(out, 0x58, 0);
    if (eax != 0u)
        goto L_1fac8b;

L_1fae46:
    cr::wr64(out, 0x20, 0);
    cr::wr64(out, 0x28, 0);
    goto L_1facfe;

L_1fae58:
    r11d = 1;
    cr::wr32(out, 0x24, 1);
    cr::wr16(out, 0x28, (uint16_t)r11d);
    if (r8d == 2u)
        goto L_1faea1;
    if (r8d <= 2u)
        goto L_1fae98;
    eax = r8d - 0x30u;
    eax = eax & 0xffffffefu;
    if (eax == 0u)
        goto L_1fae85;
    if (r8d != 8u)
        goto L_1fa9d5;

L_1fae85:
    eax = cr::rd16(ld, 0xe8);
    cr::wr16(out, 0x22, (uint16_t)eax);
    goto L_1facfe;

L_1fae98:
    if (r8d != 0u)
        goto L_1fa9d5;

L_1faea1:
    eax = cr::rd32(ld, 0xd4);
    cr::wr16(out, 0x22, (uint16_t)eax);
    goto L_1facfe;

L_1faeb0:
    eax = cr::rd32(ld, 0x120);
    r10d = cr::rd32(ld, 0xf8);
    cr::wr32(out, 0x5c, eax);
    eax = 1;
    cr::wr16(out, 0x50, (uint16_t)eax);
    eax = cr::rd16(ld, 0xe8);
    cr::wr16(out, 0x58, (uint16_t)eax);
    if (r10d == 0u)
        goto L_1fb008;
    eax = 0x11u;
    if (r10d != 1u)
        goto L_1fa9da;

    r10d = cr::rd16(ld, 0x182);
    r11d = cr::rd16(ld, 0xfc);
    eax = 0;
    if ((uint16_t)r10d < (uint16_t)r11d)
        goto L_1faf7c;
    eax = cr::rd16(ld, 0x100);
    r10d = r10d - r11d;
    x = (double)(int32_t)r10d;
    x = x / (double)(int32_t)eax;
    x = x + 1.0;
    eax = (uint32_t)d1_cvttsd2si32(cr::cr_trunc_guarded(x));

L_1faf7c:
    cr::wr16(out, 0x52, (uint16_t)eax);
    r10d = cr::rd16(ld, 0xfe);
    eax = cr::rd32(ld, 0x184);
    if (eax < r10d)
        goto L_1faff9;
    eax = eax - r10d;
    x = (double)(int64_t)(uint64_t)eax;
    eax = cr::rd16(ld, 0x102);
    x = x / (double)(int32_t)eax;
    x = x + 1.0;
    eax = (uint32_t)d1_cvttsd2si32(d1_plain_trunc_guarded(x));
    edx = eax & 0xffffu;

L_1faff9:
    cr::wr32(out, 0x54, edx);
    goto L_1fac7d;

L_1fb008:
    edx = cr::rd16(ld, 0x182);
    r10d = cr::rd16(ld, 0xfc);
    eax = 1;
    if ((uint16_t)edx <= (uint16_t)r10d)
        goto L_1fb099;
    eax = cr::rd16(ld, 0x100);
    edx = edx - r10d;
    x = (double)(int32_t)edx;
    x = x / (double)(int32_t)eax;
    x = x + 1.0;
    eax = (uint32_t)d1_cvttsd2si32(d1_ceil_guarded(x));

L_1fb099:
    edx = cr::rd32(ld, 0x184);
    r10d = cr::rd16(ld, 0xfe);
    cr::wr16(out, 0x52, (uint16_t)eax);
    eax = 1;
    if (edx <= r10d)
        goto L_1fb130;
    eax = cr::rd16(ld, 0x102);
    edx = edx - r10d;
    x = (double)(int64_t)(uint64_t)edx;
    x = x / (double)(int32_t)eax;
    x = x + 1.0;
    eax = (uint32_t)d1_cvttsd2si32(d1_ceil_guarded(x));
    eax = eax & 0xffffu;

L_1fb130:
    cr::wr32(out, 0x54, eax);
    goto L_1fac7d;

L_1fb140:
    eax = cr::rd16(ld, 0x102);
    edx = edx - r10d;
    x = (double)(int64_t)(uint64_t)edx;
    x = x / (double)(int32_t)eax;
    x = x + 1.0;
    eax = (uint32_t)d1_cvttsd2si32(d1_ceil_guarded(x));
    eax = eax & 0xffffu;
    goto L_1fac6f;

L_1fb1c0:
    if (ecx == 0u)
        goto L_1fb3a0;
    q0 = cr::rd64(ld, 0x190);
    q1 = cr::rd64(ld, 0x198);
    cr::wr64(out, 0x30, q0);
    cr::wr64(out, 0x38, q1);

L_1fb1d4:
    eax = cr::rd32(ld, 0xf0);
    cr::wr32(out, 0x3c, eax);

L_1fb1dd:
    if (cr::rd16(out, 0x30) != 0)
        goto L_1fb380;

L_1fb1e8:
    eax = 8u;
    goto L_1fa9da;

L_1fb1f8:
    edx = 1;
    eax = cr::rd16(ld, 0xd8);
    ecx = 1;
    cr::wr16(out, 0x30, (uint16_t)edx);
    edx = cr::rd32(ld, 0xd4);
    cr::wr16(out, 0x32, (uint16_t)eax);
    cr::wr32(out, 0x34, edx);
    edx = cr::rd32(ld, 0xf0);
    cr::wr16(out, 0x38, (uint16_t)ecx);
    cr::wr32(out, 0x3c, edx);

L_1fb227:
    if ((uint16_t)eax == 0)
        goto L_1fb1e8;
    eax = cr::rd32(out, 0x34);
    if (eax == 0u)
        goto L_1fb1e8;
    eax = 0;
    if (cr::rd16(out, 0x38) != 0)
        goto L_1fa9da;
    goto L_1fb1e8;

L_1fb242:
    edx = cr::rd32(ld, 0xd4);
    eax = 1;
    cr::wr16(out, 0x30, (uint16_t)eax);
    cr::wr16(out, 0x32, (uint16_t)edx);
    eax = edx;
    edx = cr::rd16(ld, 0xd8);
    cr::wr32(out, 0x34, edx);
    edx = 1;
    cr::wr16(out, 0x38, (uint16_t)edx);
    edx = cr::rd32(ld, 0xf0);
    cr::wr32(out, 0x3c, edx);
    goto L_1fb227;

L_1fb275:
    q0 = cr::rd64(ld, 0x140);
    q1 = cr::rd64(ld, 0x148);
    eax = cr::rd32(ld, 0xf0);
    cr::wr64(out, 0x30, q0);
    cr::wr64(out, 0x38, q1);
    cr::wr32(out, 0x3c, eax);
    goto L_1fb1dd;

L_1fb28f:
    edx = cr::rd32(ld, 0xd4);
    r8d = 1;
    r9d = 1;
    cr::wr16(out, 0x30, (uint16_t)r8d);
    cr::wr16(out, 0x32, (uint16_t)edx);
    eax = edx;
    edx = cr::rd16(ld, 0xd8);
    cr::wr16(out, 0x38, (uint16_t)r9d);
    cr::wr32(out, 0x34, edx);
    edx = cr::rd32(ld, 0x104);
    cr::wr32(out, 0x3c, edx);
    goto L_1fb227;

L_1fb2c9:
    edx = cr::rd32(ld, 0xd0);
    eax = cr::rd16(ld, 0xd8);
    r10d = 1;
    r11d = 1;
    cr::wr16(out, 0x30, (uint16_t)r10d);
    cr::wr32(out, 0x34, edx);
    edx = cr::rd32(ld, 0x104);
    cr::wr16(out, 0x32, (uint16_t)eax);
    cr::wr16(out, 0x38, (uint16_t)r11d);
    cr::wr32(out, 0x3c, edx);
    goto L_1fb227;

L_1fb308:
    edx = cr::rd16(ld, 0xe8);
    eax = cr::rd32(ld, 0x108);
    r10d = cr::rd16(ld, 0xde);
    cr::wr16(out, 0x10, (uint16_t)edx);
    edx = cr::rd16(ld, 0xdc);
    cr::wr32(out, 0x1c, eax);
    cr::wr16(out, 0x12, (uint16_t)edx);
    edx = cr::rd16(ld, 0x148);
    cr::wr32(out, 0x14, r10d);
    cr::wr16(out, 0x18, (uint16_t)edx);
    goto L_1faa92;

L_1fb348:
    ecx = 1;
    eax = cr::rd32(ld, 0x108);
    r10d = 1;
    cr::wr16(out, 0x10, (uint16_t)ecx);
    ecx = cr::rd32(ld, 0xd0);
    cr::wr32(out, 0x1c, eax);
    cr::wr16(out, 0x12, (uint16_t)ecx);
    edx = ecx;
    cr::wr32(out, 0x14, 1);
    cr::wr16(out, 0x18, (uint16_t)r10d);
    goto L_1fad7a;

L_1fb380:
    eax = cr::rd16(out, 0x32);
    goto L_1fb227;

L_1fb390:
    eax = 7u;
    goto L_1fa9da;

L_1fb3a0:
    q0 = cr::rd64(ld, 0x180);
    q1 = cr::rd64(ld, 0x188);
    cr::wr64(out, 0x30, q0);
    cr::wr64(out, 0x38, q1);
    goto L_1fb1d4;

L_1fb3b6:
    edx = cr::rd16(out, 0x12);
    goto L_1fa97e;

L_1fa9d5:
    eax = 0x19u;

L_1fa9da:
    return eax;
}
