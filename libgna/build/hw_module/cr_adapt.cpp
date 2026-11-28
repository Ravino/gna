// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * cr_adapt.cpp - GNA 3.5 AdaptHW layer-descriptor populate block.
 *
 * Fills the adaptation block at ld + 0x44 of the GNA3 descriptor.  The
 * interface guarantees out == ld + 0x44, so both pointers alias inside one
 * LD image; every access uses the same base pointer and byte offset, and
 * load/store order is preserved exactly.
 *
 * 32-bit wrap-around is reproduced with uint32_t locals; 16-bit operations
 * are narrowed with explicit uint16_t casts.  The entry clear is exactly
 * memset(out, 0, 0x8c).
 *
 * HARDEN marks deviations for inputs that would otherwise divide by zero
 * (or overflow a 16-bit quotient); those paths fail with CR_HW_FAIL.
 * Success paths are bit-exact.
 */

#include "gnahw_internal.h"

namespace {

constexpr uint32_t CR_HW_FAIL = 0x12u;

bool cr_div_u32(uint32_t num, uint32_t den, uint32_t* quot, uint32_t* rem)
{
    if (den == 0)
        return false;
    *quot = num / den;
    *rem = num % den;
    return true;
}

bool cr_div_u16(uint32_t num, uint16_t den, uint16_t* quot)
{
    if (den == 0)
        return false;
    const uint32_t q = num / den;
    if (q > 0xffffu)
        return false;
    *quot = (uint16_t)q;
    return true;
}

int64_t cr_cvttss2si64(float f)
{
    if (f >= -9223372036854775808.0f && f < 9223372036854775808.0f)
        return (int64_t)f;
    return INT64_MIN;
}

}

uint32_t cr_AdaptHW(uint8_t* ld, uint8_t* out)
{

    uint32_t eax = 0, ecx = 0, edx = 0, esi = 0, edi = 0;
    uint32_t r8d = 0, r9d = 0, r10d = 0, r12d = 0, r13d = 0, r14d = 0;
    uint32_t sp0c = 0, sp10 = 0, sp18 = 0, sp1c = 0;
    uint8_t al = 0, cl = 0, dl = 0, sil = 0, r12b = 0, r15b = 0;
    uint8_t sp17 = 0;
    int64_t t64 = 0;

    r8d = cr::rd32(ld, 0xf4);

    std::memset(out, 0, 0x8c);

    if (r8d == 0)
        goto L1f94df;

    if (cr::rd32(ld, 0xf8) == 1)
        goto L1f94dc;

    eax = cr::rd16(ld, 0xfe);
    esi = cr::rd32(ld, 0x184);
    edx = 0;
    ecx = cr::rd16(ld, 0x102);
    esi -= eax;
    eax = esi;

    if (!cr_div_u32(eax, ecx, &eax, &edx))
        return CR_HW_FAIL;
    dl = (edx != 0) ? 1 : 0;
L1f94dc:

    cr::wr8(out, 0x2b, dl);
L1f94df:

    eax = cr::rd32(ld, 4);
    if (eax != 0)
        goto L1f9570;

    esi = cr::rd8(ld, 0xc);

L1f94ee:

    eax = g_cfg58;
    ecx = g_cfg00;
    edx = 0;
    eax <<= 10;

    if (!cr_div_u32(eax, ecx, &eax, &edx))
        return CR_HW_FAIL;
    edx = 0;

    if (!cr_div_u32(eax, esi, &eax, &edx))
        return CR_HW_FAIL;
    edx = 0;
    esi = eax;
    eax = ecx;

    if (!cr_div_u32(eax, cr::rd32(ld, 0x114), &eax, &edx))
        return CR_HW_FAIL;
    ecx = eax;
    ecx *= esi;

L1f9516:

    eax = cr::rd32(ld, 0xd0);
    edi = 1;
    cr::wr8(out, 0, 1);
    cr::wr16(out, 0xa, (uint16_t)edi);
    if (eax <= ecx)
        ecx = eax;
    edx = 0;
    cr::wr16(out, 4, (uint16_t)ecx);
    ecx = (uint16_t)ecx;

    if (!cr_div_u32(eax, ecx, &eax, &edx))
        return CR_HW_FAIL;
    if (edx >= 1)
        eax += 1;
    r8d = 0;
    cr::wr16(out, 6, (uint16_t)eax);
    cr::wr16(out, 2, (uint16_t)eax);

L1f9549:

    return r8d;

L1f9570:

    ecx = eax - 0x10;
    if (ecx <= 1)
        goto L1f957d;
    if (eax != 2)
        goto L1f95a8;
L1f957d:

    if (eax == 0x10)
        goto L1f9589;
    if (eax <= 0x10)
        goto L1f9598;
    if (eax != 0x11)
        goto L1f959d;
L1f9589:

    esi = cr::rd8(ld, 0xa);
    goto L1f94ee;
L1f9598:

    if (eax == 2)
        goto L1f9589;
L1f959d:

    ecx = 0;
    goto L1f9516;
L1f95a8:

    ecx = eax - 0x12;
    if (ecx <= 1)
        goto L1f9770;

    cl = (eax == 0x30) ? 1 : 0;
    sil = (eax == 8) ? 1 : 0;
    sil |= cl;
    sp17 = sil;
    if (sil == 0)
        goto L1f9790;

    std::memcpy(out + 0x2c, ld + 0x140, 16);
    std::memcpy(out + 0x3c, ld + 0x150, 16);
    edx = cr::rd32(ld, 0x7c);
    std::memcpy(out + 0x4c, ld + 0x160, 16);
    std::memcpy(out + 0x7c, ld + 0x170, 16);
    std::memcpy(out + 0x5c, ld + 0x180, 16);
    std::memcpy(out + 0x6c, ld + 0x190, 16);
    r9d = cr::rd32(ld, 0x74);
    r8d = cr::rd16(ld, 0x72);
    edi = cr::rd16(ld, 0x78);
    esi = cr::rd16(ld, 0x70);
    edx *= r9d;
    esi *= r8d;
    r8d = 3;
    edx *= edi;
    edx *= esi;
    if (edx > 0x1000000u)
        goto L1f9549;

    edx = eax - 0x30;
    edx &= 0xffffffefu;
    if (edx == 0)
        goto L1f9d82;

    r8d = 0x18;
    if (eax != 8)
        goto L1f9549;

    eax = cr::rd16(ld, 0xde);
    eax *= cr::rd32(ld, 0x114);

L1f9674:

    edx = g_cfg5c << 10;
    if (cr::rd32(ld, 0x104) == 1)
        goto L1f9df6;
L1f968a:

    edx -= 0xa0;
L1f9690:

    r8d = 0x18;
    if (eax > edx)
        goto L1f9549;

    al = (g_cfg44 == 0x1e) ? 1 : 0;
    al &= cl;
    r12b = al;
    if (al != 0)
        goto L1f9d4d;

    cr::wr8(out, 0, 0);
    cr::wr8(out, 0xb, 1);
    al = cr_Ascent(ld);
    if (al == 0)
        goto L1f9d68;

    al = cr_Chooser(ld);
    r8d = 0x14;
    if (al == 0)
        goto L1f9549;

    if (cr::rd8(ld, 0x4f) != 1) {
        al = cr_Ascent(ld);
        if (al == 0)
            goto L1f9d68;
    }

    eax = cr::rd16(ld, 0x4a);
    ecx = cr::rd32(ld, 0xf4);
    cr::wr16(out, 2, (uint16_t)eax);
    eax = cr::rd16(ld, 0x48);
    cr::wr16(out, 0x64, (uint16_t)eax);
    cr::wr16(out, 0x74, (uint16_t)eax);
    esi = cr::rd16(ld, 0x48);
    edi = esi;

    cr::wr8(out, 0x29, (g_cfg4c >= esi) ? 1 : 0);
    if (ecx == 0)
        goto L1f9764;

    eax = g_cfg00;
    edx = 0;

    if (!cr_div_u32(eax, cr::rd32(ld, 0x120), &eax, &edx))
        return CR_HW_FAIL;
    edx = 0;
    ecx = eax;
    eax = esi;

    if (!cr_div_u32(eax, ecx, &eax, &edx))
        return CR_HW_FAIL;
    eax = cr::rd16(ld, 0xe8);
    esi = edx;
    r12b = (edx != 0) ? 1 : 0;
    if (g_cfg44 == 0x1e)
        goto L1f9764;

    edx = 0;
    {
        uint16_t q = 0;

        if (!cr_div_u16((uint16_t)eax, (uint16_t)edi, &q))
            return CR_HW_FAIL;
        eax = q;
    }
    edx = 0;

    if (!cr_div_u32(eax, ecx, &eax, &edx))
        return CR_HW_FAIL;
    edx |= esi;
    r12b = (edx != 0) ? 1 : 0;
L1f9764:

    cr::wr8(out, 0x2a, r12b);
    r8d = 0;
    goto L1f9549;

L1f9770:

    esi = 1;
    cr::wr32(out, 4, 0);
    r8d = 0;
    cr::wr16(out, 2, (uint16_t)esi);
    cr::wr8(out, 0xb, 0);
    cr::wr8(out, 0, 1);
    goto L1f9549;

L1f9790:

    r8d = 0x19;
    if (eax != 0x40)
        goto L1f9549;

    eax = g_cfg4c;
    cr::wr8(out, 0, 0);
    sp1c = 0;
    cr::wr8(out, 0xb, (uint8_t)eax);

    std::memcpy(out + 0x2c, ld + 0x140, 16);
    std::memcpy(out + 0x3c, ld + 0x150, 16);
    std::memcpy(out + 0x7c, ld + 0x170, 16);
    std::memcpy(out + 0x4c, ld + 0x160, 16);
    std::memcpy(out + 0x5c, ld + 0x180, 16);
    std::memcpy(out + 0x6c, ld + 0x190, 16);
    if (cr::rd32(ld, 0xf8) == 1) {

        eax = cr::rd16(ld, 0xfe);
        ecx = cr::rd32(out, 0x60);
        esi = cr::rd16(ld, 0x102);
        ecx -= eax;
        eax = cr::rd32(out, 0x70);
        eax -= 1;
        eax *= esi;
        ecx -= eax;
        sp1c = ecx;
    }

    r13d = cr::rd32(out, 0x80);
    eax = 0x80808081u;
    r12d = cr::rd16(out, 0x34);
    r14d = r13d;
    {

        const uint64_t prod = (uint64_t)r13d * (uint64_t)0x80808081u;
        r13d = (uint32_t)(prod >> 39);
    }
    ecx = r12d;
    edi = r14d;
    sp0c = r13d;
    esi = r13d;
    esi <<= 8;
    esi -= r13d;
    edi -= esi;
    eax = edi;

    if (dl == 0)
        goto L1f9d40;

    if (eax >= 1)
        edi += 1;
    eax = 2;
    if (edi >= 2)
        eax = edi;
    sp0c = eax;
    goto L1f987f;
L1f9d40:

    if (eax >= 1)
        sp0c += 1;
    goto L1f987f;

L1f987f:

    edx = 0;
    eax = r14d;
    esi = cr::rd32(ld, 0x13c);

    if (!cr_div_u32(eax, sp0c, &eax, &edx))
        return CR_HW_FAIL;
    if (edx >= 1)
        eax += 1;
    edx = 0xff;
    if (r14d <= 0xff)
        edx = r14d;
    if (edx <= eax)
        eax = edx;
    edx = 0;
    r15b = 0;
    sp10 = eax;

    if (esi == 0)
        return CR_HW_FAIL;
    eax = 0x10u / esi;
    edx = 0;
    r13d = eax;
    eax = 0x40u / esi;
    sp18 = eax;

    eax = cr::rd16(ld, 0xe2);
    if (cr::rd16(ld, 0xde) == (uint16_t)eax)
        goto L1f9dcb;

L1f98dd:

    esi = cr::rd32(ld, 0x10c);
    if (esi == 0)
        goto L1f9928;

    {
        const float f = cr::f32(0x44800000u) * cr::f32(g_cfg60);
        t64 = cr_cvttss2si64(f);
    }
    eax = (uint32_t)t64;
    edx = 0;

    edx = eax % esi;
    eax = eax / esi;
    if (edx >= 1)
        eax += 1;
    if (r12d <= eax)
        goto L1f9928;

    cr::wr16(out, 0x34, (uint16_t)eax);
    ecx = eax;
    cr::wr16(out, 0x44, (uint16_t)eax);
    cr::wr16(out, 0x64, (uint16_t)eax);
    cr::wr16(out, 0x74, (uint16_t)eax);
    cr::wr16(out, 0x84, (uint16_t)eax);
    cr::wr16(out, 0x4e, (uint16_t)eax);

L1f9928:

    cr::wr16(out, 4, (uint16_t)ecx);
    ecx = cr::rd16(ld, 0x48);
    edx = 0;
    eax = r12d;
    cr::wr16(out, 8, (uint16_t)r14d);

    if (!cr_div_u32(eax, ecx, &eax, &edx))
        return CR_HW_FAIL;
    cr::wr8(out, 0xa, 1);
    if (edx >= 1)
        eax += 1;
    cr::wr16(out, 6, (uint16_t)eax);

L1f9950:

    al = cr_Layout(ld);
    ecx = cr::rd32(ld, 4);
    edi = al;
    if (ecx == 0x30)
        goto L1f9ca0;

    sil = (ecx == 8) ? 1 : 0;
    al = (ecx == 0x40) ? 1 : 0;
    sil |= al;
    if (sil == 0)
        goto L1f9ad0;

    r8d = g_cfg5c << 10;
    if (ecx != 8)
        goto L1f9a90;

    eax = cr::rd16(ld, 0xde);
    eax *= cr::rd32(ld, 0x114);

L1f999e:

    if (cr::rd32(ld, 0x104) == 1)
        goto L1f9cc0;
L1f99ab:

    r8d -= 0xa0;
L1f99b2:

    sil = (eax <= r8d) ? 1 : 0;
    if (ecx != 0x30)
        goto L1f9c80;
L1f99c2:

    eax = cr::rd32(ld, 0x74);
    eax *= cr::rd32(ld, 0x7c);
    edx = cr::rd16(ld, 0x78);
    ecx = cr::rd16(ld, 0x72);
    eax *= edx;
    edx = cr::rd16(ld, 0x70);
    edx *= ecx;
    eax *= edx;
    if (eax > 0x1000000u)
        goto L1f9ad0;
L1f99e9:

    if ((uint8_t)edi == 0)
        goto L1f9ad0;
    if (sil == 0)
        goto L1f9ad0;

    eax = cr::rd8(out, 0xa);
    eax = (uint16_t)((uint16_t)eax * cr::rd16(out, 6));
    cr::wr16(out, 2, (uint16_t)eax);
    ecx = cr::rd16(ld, 0x48);

    cr::wr8(out, 0x29, (g_cfg4c >= ecx) ? 1 : 0);
    esi = ecx;
    if (cr::rd32(ld, 0xf4) == 0)
        goto L1f9e1d;

    sp17 = 1;

L1f9a30:

    eax = g_cfg00;
    edx = 0;

    if (!cr_div_u32(eax, cr::rd32(ld, 0x120), &eax, &edx))
        return CR_HW_FAIL;
    edx = 0;
    edi = eax;
    eax = ecx;

    if (!cr_div_u32(eax, edi, &eax, &edx))
        return CR_HW_FAIL;
    eax = cr::rd16(ld, 0xe8);
    ecx = edx;
    if (g_cfg44 == 0x1e)
        goto L1f9e0e;

    edx = 0;
    {
        uint16_t q = 0;

        if (!cr_div_u16((uint16_t)eax, (uint16_t)esi, &q))
            return CR_HW_FAIL;
        eax = q;
    }
    edx = 0;

    if (!cr_div_u32(eax, edi, &eax, &edx))
        return CR_HW_FAIL;
    edx |= ecx;
    al = (edx != 0) ? 1 : 0;
L1f9a6d:

    cr::wr8(out, 0x2a, al);
    if (sp17 == 0)
        goto L1f9d0f;
L1f9a7b:

    cr::wr8(out, 0, 1);
    r8d = 0;
    goto L1f9549;

L1f9a90:

    esi = 0;
    if (ecx > 7)
        goto L1f9b50;
L1f9a9b:

    if (cr::rd16(ld, 0x46) == 1)
        goto L1f9d20;

    ecx = cr::rd16(ld, 0x48);
    eax = cr::rd32(ld, 0x104);
    if ((uint16_t)ecx == cr::rd16(ld, 0xe8))
        goto L1f9d73;
    eax *= ecx;
L1f9ac0:

    if (eax <= 0x1000000u)
        goto L1f99e9;
    goto L1f9ad0;

L1f9ad0:

    eax = cr::rd16(out, 4);
    edi = eax;
    eax >>= 1;
    ecx = eax;
    eax = edi;
    eax &= 1;
    if ((uint16_t)eax >= 1)
        ecx += 1;
    edx = 0;
    eax = ecx;

    if (!cr_div_u32(eax, r13d, &eax, &edx))
        return CR_HW_FAIL;
    eax = ecx + r13d - edx;
    if (edx == 0)
        eax = ecx;
    if (sil != 0)
        goto L1f9bb0;

    if ((uint16_t)eax < (uint16_t)edi)
        goto L1f9b13;
L1f9b06:

    if ((uint16_t)edi <= 8)
        goto L1f9ce0;
    eax = edi - 8;
L1f9b13:

    ecx = (uint16_t)eax;
L1f9b16:

    edx = 0;
    cr::wr16(out, 4, (uint16_t)eax);
    cr::wr16(out, 0x34, (uint16_t)eax);
    cr::wr16(out, 0x64, (uint16_t)eax);
    cr::wr16(out, 0x44, (uint16_t)eax);
    cr::wr16(out, 0x74, (uint16_t)eax);
    cr::wr16(out, 0x84, (uint16_t)eax);
    cr::wr16(out, 0x4e, (uint16_t)eax);
    eax = r12d;

    if (!cr_div_u32(eax, ecx, &eax, &edx))
        return CR_HW_FAIL;
    if (edx >= 1)
        eax += 1;
    cr::wr16(out, 6, (uint16_t)eax);
    goto L1f9950;

L1f9b50:

    eax = ecx - 0x30;
    eax &= 0xffffffefu;
    if (eax != 0)
        goto L1f9a9b;
L1f9b60:

    eax = cr::rd8(ld, 0xe6);
    r9d = cr::rd8(ld, 0xe7);
    edx = 0;
    esi = cr::rd16(ld, 0xde);
    r10d = cr::rd16(ld, 0xe2);
    eax += r9d;
    eax += cr::rd32(ld, 0x74);
    eax -= esi;

    if (!cr_div_u32(eax, r10d, &eax, &edx))
        return CR_HW_FAIL;
    eax = esi;
    eax -= r9d;
    eax += edx;
    if (r9d < edx)
        esi = eax;
    eax = cr::rd16(ld, 0x78);
    eax *= cr::rd32(ld, 0x114);
    eax *= esi;
    goto L1f999e;

L1f9bb0:

    if (r15b == 0)
        goto L1f9cb0;
    if ((uint16_t)eax >= (uint16_t)edi)
        goto L1f9bd0;
    ecx = (uint16_t)eax;
    if (ecx >= sp18)
        goto L1f9b16;

L1f9bd0:

    eax = cr::rd8(ld, 0x4e);
    if (eax >= sp10)
        goto L1f9b06;
    eax = cr::rd16(ld, 0x4c);
    if (eax <= sp0c)
        goto L1f9b06;

    ecx = cr::rd16(out, 8);
    edx = 0;
    eax = r14d;
    ecx -= 1;

    if (!cr_div_u32(eax, ecx, &eax, &edx))
        return CR_HW_FAIL;
    if (edx >= 1)
        eax += 1;
    edx = 0;
    cr::wr8(out, 0xa, (uint8_t)eax);
    ecx = (uint8_t)eax;
    eax = r14d;

    if (!cr_div_u32(eax, ecx, &eax, &edx))
        return CR_HW_FAIL;
    {
        const bool ge1 = (edx >= 1);
        edx = cr::rd32(ld, 0xf4);
        if (ge1)
            eax += 1;
    }
    cr::wr16(out, 8, (uint16_t)eax);
    eax = (uint16_t)eax;
    cr::wr32(out, 0x80, eax);
    if (edx == 0)
        goto L1f9c47;

    edx = cr::rd16(ld, 0x102);
    esi = eax - 1;
    ecx = cr::rd16(ld, 0xfe);
    ecx += sp1c;
    esi *= edx;
    edx = eax;
    eax = esi + ecx;
L1f9c47:

    cr::wr32(out, 0x70, edx);
    edx = cr::rd16(ld, 0xe2);
    cr::wr32(out, 0x60, eax);
    eax -= 1;
    eax *= edx;
    edx = cr::rd16(ld, 0xde);
    eax += edx;
    edx = cr::rd32(ld, 0x134);
    if (eax > edx)
        eax = edx;
    cr::wr32(out, 0x30, eax);
    goto L1f9950;

L1f9c80:

    if (ecx == 8)
        goto L1f99c2;
    if (ecx != 0x40)
        goto L1f99e9;
    goto L1f9a9b;

L1f9ca0:

    r8d = g_cfg5c << 10;
    goto L1f9b60;

L1f9cb0:

    if ((uint16_t)eax >= (uint16_t)edi)
        goto L1f9bd0;
    goto L1f9b13;

L1f9cc0:

    if (cr::rd32(ld, 0x108) != 2)
        goto L1f99ab;
    r8d -= 0xc0;
    goto L1f99b2;

L1f9ce0:

    eax = cr::rd8(out, 0xa);
    eax = (uint16_t)((uint16_t)eax * cr::rd16(out, 6));
    cr::wr16(out, 2, (uint16_t)eax);
    eax = cr::rd32(ld, 0xf4);
    ecx = cr::rd16(ld, 0x48);

    cr::wr8(out, 0x29, (g_cfg4c >= ecx) ? 1 : 0);
    esi = ecx;
    if (eax != 0)
        goto L1f9a30;
    cr::wr8(out, 0x2a, 0);
L1f9d0f:

    r8d = 0x12;
    goto L1f9549;

L1f9d20:

    eax = cr::rd32(ld, 0x74);
    eax *= cr::rd32(ld, 0x7c);
    edx = cr::rd16(ld, 0x72);
    eax *= edx;
    edx = cr::rd16(ld, 0x78);
    eax *= edx;
    goto L1f9ac0;

L1f9d4d:

    cr::wr8(ld, 0x4f, 8);
    al = cr_Ascent(ld);
    r8d = 0;
    if (al != 0)
        goto L1f9549;
L1f9d68:

    r8d = 0x13;
    goto L1f9549;

L1f9d73:

    edx = cr::rd16(ld, 0x4c);
    ecx *= edx;
    eax *= ecx;
    goto L1f9ac0;

L1f9d82:

    eax = cr::rd8(ld, 0xe6);
    r8d = cr::rd8(ld, 0xe7);
    edx = 0;
    esi = cr::rd16(ld, 0xde);
    eax += r8d;
    eax += r9d;
    r9d = cr::rd16(ld, 0xe2);
    eax -= esi;

    if (!cr_div_u32(eax, r9d, &eax, &edx))
        return CR_HW_FAIL;
    eax = esi;
    eax -= r8d;
    eax += edx;
    if (r8d < edx)
        esi = eax;
    eax = cr::rd32(ld, 0x114);
    eax *= edi;
    eax *= esi;
    goto L1f9674;

L1f9dcb:

    edx = cr::rd32(ld, 0xf4);
    r15b = 1;
    if (edx == 0)
        goto L1f98dd;
    eax = cr::rd16(ld, 0x102);
    r15b = (cr::rd16(ld, 0xfe) == (uint16_t)eax) ? 1 : 0;
    goto L1f98dd;

L1f9df6:

    if (cr::rd32(ld, 0x108) != 2)
        goto L1f968a;
    edx -= 0xc0;
    goto L1f9690;

L1f9e0e:

    al = (edx != 0) ? 1 : 0;
    goto L1f9a6d;

L1f9e1d:

    cr::wr8(out, 0x2a, 0);
    goto L1f9a7b;
}
