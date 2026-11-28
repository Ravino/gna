// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * cr_ascent.cpp - GNA 3.5 schedule-search pass.
 *
 * Iteratively searches a valid schedule for the current layer descriptor
 * (the 0x1a8-byte GNA3_LD_t image) and returns 0 or 1.
 */

#include "gnahw_internal.h"

namespace {

inline int64_t cvttss2si_i64(float x)
{
    if (x >= -9223372036854775808.0f && x < 9223372036854775808.0f)
        return (int64_t)x;
    return INT64_MIN;
}

}

uint8_t cr_Ascent(uint8_t* ld)
{

    uint8_t saved[0x8c];

    uint32_t eax = 0;
    uint32_t ecx = 0;
    uint32_t edi = 0;
    uint32_t esi = 0;
    uint32_t r8d = 0;
    uint32_t r9d = 0;
    uint32_t r13d = 0;
    uint8_t ebp = 0;
    uint8_t r12b = 0;
    uint8_t r14b = 0;
    uint8_t al = 0;
    bool val = false;
    float fprod = 0.0f;
    int64_t t64 = 0;

    std::memcpy(saved + 0x00, ld + 0x44, 16);
    std::memcpy(saved + 0x10, ld + 0x54, 16);
    std::memcpy(saved + 0x20, ld + 0x64, 16);
    std::memcpy(saved + 0x30, ld + 0x74, 16);
    std::memcpy(saved + 0x40, ld + 0x84, 16);
    std::memcpy(saved + 0x50, ld + 0x94, 16);
    std::memcpy(saved + 0x60, ld + 0xa4, 16);
    std::memcpy(saved + 0x70, ld + 0xb4, 16);

    cr::wr64(saved, 0x80, cr::rd64(ld, 0xc4));
    cr::wr32(saved, 0x88, cr::rd32(ld, 0xcc));
    ebp = cr::rd8(ld, 0x44);
    r14b = cr::rd8(ld, 0x4f);
    r12b = ebp;

    if (ebp != 0)
        goto L1f8ea8;

    cr::wr64(ld, 0x44, 0);
    r8d = 1;

    for (uint32_t i = 0; i < 17; ++i)
        cr::wr64(ld, 0x48 + 8 * i, 0);
    cr::wr8(ld, 0x4f, r14b);
    cr::wr8(ld, 0x44, 1);

    std::memcpy(ld + 0x70, saved + 0x2c, 16);
    std::memcpy(ld + 0x80, saved + 0x3c, 16);
    std::memcpy(ld + 0x90, saved + 0x4c, 16);
    std::memcpy(ld + 0xa0, saved + 0x5c, 16);
    std::memcpy(ld + 0xb0, saved + 0x6c, 16);
    std::memcpy(ld + 0xc0, saved + 0x7c, 16);
    goto L1f8c13;

L1f8ea8:

    cr::wr8(ld, 0x44, 0);
    r8d = 0;
    goto L1f8c13;

L1f8c13:

    edi = cr::rd32(ld, 0x10c);
    esi = cr::rd16(ld, 0xe8);
    if (edi != 0) {
        if (cr::rd32(ld, 0x110) != 0)
            goto L1f8eb8;
    }

    r13d = esi;

L1f8c36:

    if ((r8d & 0xffu) != 0)
        goto L1f8e88;
L1f8c3f:

    if (ebp == 0)
        goto L1f8c9c;

    cr::wr8(ld, 0x44, 0);

L1f8c48:

    eax = g_cfg20;
    if (eax > 0x24u)
        goto L1f8d80;
    if (eax > 0x22u)
        goto L1f8c6e;
    if (eax == 0x1eu)
        goto L1f8e78;
    if (eax != 0x1fu)
        goto L1f8d89;

L1f8c6e:

    val = cr_Validator(ld);
    if (val)
        goto L1f8d90;

    if (r12b == 0)
        goto L1f8e60;

    al = cr_Layout(ld);
    cr::wr8(ld, 0x44, al);

L1f8c92:

    if (al != 0)
        goto L1f8dac;
    ebp = 0;

L1f8c9c:

    saved[0x00] = ebp;
    r8d = ebp;
    saved[0x0b] = r14b;

    std::memcpy(ld + 0x74, saved + 0x30, 16);
    std::memcpy(ld + 0x44, saved + 0x00, 16);
    std::memcpy(ld + 0x84, saved + 0x40, 16);
    cr::wr64(ld, 0xc4, cr::rd64(saved, 0x80));
    std::memcpy(ld + 0x54, saved + 0x10, 16);
    cr::wr32(ld, 0xcc, cr::rd32(saved, 0x88));
    std::memcpy(ld + 0x64, saved + 0x20, 16);
    std::memcpy(ld + 0x94, saved + 0x50, 16);
    std::memcpy(ld + 0xa4, saved + 0x60, 16);
    std::memcpy(ld + 0xb4, saved + 0x70, 16);

    if (ebp == 0)
        goto L1f8d50;

    eax = cr::rd32(ld, 4);
    if (eax == 8u)
        goto L1f8d31;
    if (eax != 0x30u)
        goto L1f8d89;
L1f8d31:

    eax = cr::rd16(ld, 8);
    ecx = cr::rd16(ld, 0x48);
    if (ecx == 0) {

        goto L1f8d89;
    }
    cr::wr16(ld, 0x4a, cr::cr_ceil_div_u16((uint16_t)eax, (uint16_t)ecx));
    goto L1f8d50;

L1f8d50:

    return (uint8_t)r8d;

L1f8d80:

    if (eax == 0x28u)
        goto L1f8c6e;

L1f8d89:

    r8d = 0;
    goto L1f8d50;

L1f8d90:

    al = cr_Layout(ld);
    cr::wr8(ld, 0x44, al);
    if (r12b != 0)
        goto L1f8c92;
    if (al == 0)
        goto L1f8c9c;

L1f8dac:

    std::memcpy(saved + 0x00, ld + 0x44, 16);
    std::memcpy(saved + 0x10, ld + 0x54, 16);
    std::memcpy(saved + 0x20, ld + 0x64, 16);
    std::memcpy(saved + 0x30, ld + 0x74, 16);
    std::memcpy(saved + 0x40, ld + 0x84, 16);
    std::memcpy(saved + 0x50, ld + 0x94, 16);
    std::memcpy(saved + 0x60, ld + 0xa4, 16);
    std::memcpy(saved + 0x70, ld + 0xb4, 16);
    cr::wr64(saved, 0x80, cr::rd64(ld, 0xc4));
    cr::wr32(saved, 0x88, cr::rd32(ld, 0xcc));
    ebp = cr::rd8(ld, 0x44);
    r14b = cr::rd8(ld, 0x4f);

    if (ebp == 0)
        goto L1f8c9c;

    eax = cr::rd16(ld, 0x48);
    if (r13d <= eax)
        goto L1f8c9c;

L1f8e44:

    cr::wr8(ld, 0x44, 0);

L1f8e48:
    eax = eax + 1;
    r12b = 0;
    cr::wr16(ld, 0x48, (uint16_t)eax);
    goto L1f8c48;

L1f8e60:

    eax = cr::rd16(ld, 0x48);
    if (eax >= r13d)
        goto L1f8c9c;
    goto L1f8e44;

L1f8e88:

    eax = cr::rd16(ld, 0x48);
    if (eax >= r13d)
        goto L1f8c3f;
    cr::wr8(ld, 0x44, 0);
    if (ebp == 0)
        goto L1f8e48;
    goto L1f8c48;

L1f8e78:

    ebp = 0;
    goto L1f8c9c;

L1f8eb8:

    fprod = 1024.0f * cr::f32(g_cfg60);
    r13d = esi;
    r9d = g_cfg44;

    t64 = cvttss2si_i64(fprod);
    eax = cr::cr_ceil_div_u32((uint32_t)(uint64_t)t64, edi);
    ecx = eax;
    eax = r9d - 0x1eu;
    if (eax <= 1u)
        goto L1f8f00;
    if (r13d > ecx)
        r13d = ecx;
    goto L1f8c36;

L1f8f00:

    if (r13d <= ecx)
        goto L1f8f0f;

    eax = (uint32_t)((int32_t)0x10 / (int32_t)edi);
    ecx = ecx - eax;

L1f8f0f:

    if (r13d > ecx)
        r13d = ecx;
    if (r9d != 0x1eu)
        goto L1f8c36;
    if (r13d > 0x70u)
        r13d = 0x70;
    goto L1f8c36;
}
