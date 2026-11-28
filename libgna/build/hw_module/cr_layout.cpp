// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * cr_layout.cpp - GNA 3.5 uArch schedule layout step.
 *
 * Builds the schedule layout from the layer descriptor and returns 0 or 1.
 * Only the configurations used by the public GNA 3.5 stack are implemented;
 * unsupported lanes return an explicit failure.
 */

#include "gnahw_internal.h"

#include <cmath>
#include <cstdint>

uint8_t cr_Layout(uint8_t* ld)
{

    uint32_t eax = 0, ecx = 0, edx = 0, esi = 0, edi = 0, ebp = 0;
    uint32_t r8d = 0, r9d = 0, r10d = 0, r11d = 0;
    uint32_t r12d = 0, r13d = 0, r14d = 0;

    uint32_t divs = 0;
    uint32_t pow32 = 0;
    double td = 0.0;
    double pd = 1.0;
    float f0 = 0.0f, f1 = 0.0f, f2 = 0.0f, f3 = 0.0f;

    ebp = g_cfg58;

    esi = cr::rd32(ld, 4);

    r12d = g_cfg04;

    r13d = g_cfg0c;

    edi = cr::rd32(ld, 0x118);

    r8d = cr::rd16(ld, 0xdc);

    ebp <<= 10;

    r11d = cr::rd16(ld, 0xde);

    if (esi == 0x30)
        goto L_1f8078;

    if (esi == 0x40) {

        return 0;
    }

    ecx = 0;

    if (esi == 0x8)
        goto L_1f8078;

L_1f7f90:

    cr::wr32(ld, 0x54, ecx);

    ecx = g_cfg44;

    if (ecx > 0x28)
        goto L_1f7fc0;

    if (ecx <= 0x1d)
        goto L_1f7fe0;

    ecx -= 0x1e;

    if (ecx > 0xa)
        goto L_1f7fe0;

    if (ecx == 5)
        goto L_1f842b;

    return 0;

L_1f7fc0:

    if (ecx != 0x63)
        goto L_1f7fe0;

    return 0;

L_1f7fe0:

    return 0;

L_1f7fe3:

    if (esi == 0x40)
        goto L_1f8310;

    if (esi > 0x40)
        goto L_1f8000;

    if (esi == 0x8)
        goto L_1f8abe;

    if (esi == 0x30)
        goto L_1f8abe;

L_1f8000:

    return 0;

L_1f8310:

    return 0;

L_1f842b:

    eax = (esi - 0x30) & 0xffffffefu;
    if (eax == 0)
        goto L_1f8860;

    if (esi != 0x8)
        goto L_1f7fe0;

    return 0;

L_1f8860:

    if (cr::rd16(ld, 0x72) == 1)
        goto L_1f8990;

    if ((uint16_t)r8d == 1)
        goto L_1f8990;

    r14d = cr::rd32(ld, 0xa4);
    if (cr::rd16(ld, 0xa2) == 1)
        goto L_1f7fe3;

    r14d = r14d * r8d;
    goto L_1f7fe3;

L_1f8990:

    r14d = 2;
    goto L_1f7fe3;

L_1f8078:

    eax = g_cfg4c;

    r9d = cr::rd8(ld, 0x4f);

    edx = 0;

    ecx = (uint16_t)edi;

    edi = (uint16_t)r8d;

    eax <<= 4;

    ecx = ecx * edi;

    edi = cr::rd16(ld, 0x48);

    if (r9d == 0)
        return 0;
    eax = eax / r9d;

    ecx = ecx * r11d;

    edx = 0;

    r10d = eax;

    eax = cr::rd16(ld, 0x138);

    ecx = ecx * eax;

    eax = ecx;

    if (r10d == 0)
        return 0;
    edx = eax % r10d;

    r10d = r10d + ecx;

    eax = edi;

    r10d = r10d - edx;

    if (edx != 0)
        ecx = r10d;

    edx = 0;

    edx = edi % r9d;

    eax = edi + r9d;

    eax = eax - edx;

    if (edx != 0)
        edi = eax;

    ecx = ecx * edi;

    goto L_1f7f90;

L_1f8abe:

    r9d = cr::rd16(ld, 0x48);

    r10d = g_cfg4c;

    esi = 2;
    goto L_1f8110;

L_1f8110:

    esi = esi * r10d;

    eax = esi >> 1;

    if (eax < r9d)
        goto L_1f835a;

    if (r9d == 0)
        goto L_1f8070;

    eax = esi / r9d;

    td = std::log2((double)(int64_t)eax);

    td = cr::cr_trunc_guarded(td);

    pd = std::pow(2.0, td);

    pow32 = (uint32_t)(int64_t)pd;
    if (pow32 == 0)
        return 0;

    ecx = cr::cr_ceil_div_u32(r14d, pow32);

    goto L_1f836d;

L_1f835a:

    if (esi == 0)
        return 0;
    ecx = cr::cr_ceil_div_u32(r9d, esi);

    ecx = ecx * r14d;

L_1f836d:

    ecx = ecx * g_cfg00;

    edi = cr::rd32(ld, 0xf4);

    cr::wr32(ld, 0x58, ecx);

    if (edi == 0)
        goto L_1f8628;

    esi = cr::rd32(ld, 4);

    goto L_1f8017;

L_1f8628:

    r8d = ecx;
    eax = ecx;
    goto L_1f81f9;

L_1f8017:

    r14d = (esi - 0x30) & 0xffffffefu;
    if (r14d == 0)
        goto L_1f8670;

    r14d = 0;

    if (esi == 0x8)
        goto L_1f8650;
    goto L_1f8031;

L_1f8670:

    eax = g_cfg44;

    if (eax > 0x24)
        goto L_1f8638;

    if (eax > 0x22)
        goto L_1f8646;

    eax -= 0x1e;

    if (eax > 1)
        goto L_1f8031;

L_1f868c:

    r14d = cr::rd16(ld, 0xfc);
    r14d = r14d * cr::rd32(ld, 0xa4);
    goto L_1f8031;

L_1f8638:

    if (eax == 0x28)
        goto L_1f8646;

    if (eax != 0x63)
        goto L_1f8031;

L_1f8646:

    if (cr::rd16(ld, 0xa2) != 1)
        goto L_1f868c;

L_1f8650:

    r14d = cr::rd16(ld, 0xfe);
    goto L_1f8031;

L_1f8031:

    r8d = cr::rd32(ld, 0xf0);

    if (edi == 2)
        goto L_1f8408;

L_1f8041:

    eax = 0x10;

    edx = 0;

    if (r8d == 0)
        return 0;
    eax = eax / r8d;

L_1f804b:

    r8d = cr::rd16(ld, 0x48);

    eax = eax * g_cfg4c;

    r9d = r8d;

    esi = eax;

    eax >>= 1;

    if (r8d > eax)
        goto L_1f8190;

    if (r8d != 0)
        goto L_1f8570;

    goto L_1f8070;

L_1f8408:

    eax = 8;

    if (r8d == 1)
        goto L_1f804b;

    eax = 4;

    if (r8d == 2)
        goto L_1f804b;

    goto L_1f8041;

L_1f8570:

    eax = esi;
    edx = 0;
    eax = eax / r8d;

    td = std::log2((double)(int64_t)eax);

    td = cr::cr_trunc_guarded(td);

    pd = std::pow(2.0, td);

    edx = 0;
    eax = r14d;
    esi = g_cfg00;
    pow32 = (uint32_t)(int64_t)pd;
    if (pow32 == 0)
        return 0;

    eax = cr::cr_ceil_div_u32(eax, pow32);
    ecx = cr::rd32(ld, 0x58);

    eax = eax * esi;

    edi = eax;

    eax = cr::rd32(ld, 0xf4);
    if (eax == 0)
        goto L_1f81f3;

    r8d = cr::rd16(ld, 0x48);
    r9d = r8d;
    goto L_1f81ad;

L_1f8190:

    edx = 0;
    eax = r8d;
    if (esi == 0)
        return 0;
    eax = cr::cr_ceil_div_u32(r8d, esi);

    esi = g_cfg00;

    r14d = r14d * esi;

    edi = r14d;

    edi = edi * eax;

L_1f81ad:

    edx = 0;
    eax = esi;
    divs = cr::rd32(ld, 0x120);
    if (divs == 0)
        return 0;
    r10d = eax / divs;

    edx = 0;
    eax = r8d;
    if (r10d == 0)
        return 0;

    edx = eax % r10d;

    r8d = edx;

    eax = cr::rd16(ld, 0xe8);

    if (g_cfg44 == 0x1e) {

        if (edx != 0)
            edi = edi + esi;
    } else {

        edx = 0;
        eax = eax / (uint16_t)r9d;

        edx = 0;
        eax = (uint16_t)eax;

        edx = eax % r10d;

        edx = edx | r8d;

        if (edx != 0)
            edi = edi + esi;
    }

L_1f81f3:

    eax = edi + ecx;
    r8d = eax;

L_1f81f9:

    esi = cr::rd32(ld, 0x54);

    cr::wr32(ld, 0x5c, edi);

    cr::wr8(ld, 0x44, 0);

    eax = eax + esi;

    cr::wr8(ld, 0x6c, 0);

    cr::wr32(ld, 0x60, eax);
    if (eax > ebp)
        return 0;
    if (ecx == 0)
        return 0;
    goto L_1f8240;

L_1f8240:

    if (esi > ecx)
        goto L_1f84a0;

    r10d = g_cfg0c;

    if (r10d < ecx)
        goto L_1f86d0;

    if (esi <= g_cfg04)
        goto L_1f8840;

    if (esi > g_cfg10)
        return 0;

    r14d = 4;

L_1f8272:

    esi = ebp;

    r9d = g_cfg00;

    edx = 0;

    cr::wr8(ld, 0x50, 0);

    esi = esi - ecx;

    r11d = 0;

    eax = esi;

    if (r9d == 0)
        return 0;

    cr::wr8(ld, 0x51, (uint8_t)(eax / r9d));

    if (r10d <= ecx)
        goto L_1f8707;

    if (edi == 0)
        goto L_1f871e;

L_1f829f:

    if (r14d == 2)
        goto L_1f8898;

    if (r14d == 3)
        goto L_1f88e0;

    if ((int32_t)g_cfg44 <= 0x1f)
        goto L_1f89b0;

    if (r10d < r8d)
        goto L_1f8a70;

    eax = g_cfg10;
    edx = 0;

    cr::wr8(ld, 0x52, (uint8_t)(eax / r9d));

    cr::wr64(ld, 0x64, 0x3f80000000000000ULL);

    return 1;

L_1f8840:

    r14d = 2;
    goto L_1f8272;

L_1f86d0:

    if (g_cfg14 < ecx)
        return 0;

    if (esi > g_cfg04)
        return 0;

    esi = ebp;

    r9d = g_cfg00;

    edx = 0;

    cr::wr8(ld, 0x50, 0);

    esi = esi - ecx;

    r14d = 3;

    eax = esi;

    if (r9d == 0)
        return 0;

    cr::wr8(ld, 0x51, (uint8_t)(eax / r9d));

L_1f8707:

    eax = ecx;
    r11d = ecx;
    if (r10d <= ecx)
        eax = r10d;
    r11d = r11d - eax;

    if (edi != 0)
        goto L_1f829f;

L_1f871e:

    cr::wr64(ld, 0x64, 0);
    return 1;

L_1f84a0:

    r9d = g_cfg04;

    if (r9d >= ecx)
        goto L_1f8730;

    r10d = g_cfg10;

    if (r10d < ecx)
        return 0;

    if (esi > g_cfg0c)
        return 0;

    r11d = g_cfg00;

    eax = ebp;

    edx = 0;

    cr::wr8(ld, 0x51, 0);

    eax = eax - esi;

    if (r11d == 0)
        return 0;

    cr::wr8(ld, 0x50, (uint8_t)(eax / r11d));

    if (edi == 0)
        goto L_1f871e;

    esi = edi;

    f2 = 0.0f;

    if (r10d >= r8d)
        goto L_1f850c;

    eax = r8d;
    f2 = 0.0f;
    eax = eax - r10d;
    r10d = r10d - r8d;
    f2 = (float)(int64_t)eax;
    esi = r10d + edi;

L_1f850c:

    eax = ecx;
    f0 = 0.0f;
    f1 = 0.0f;
    edx = 0;

    eax = eax / r11d;

    f1 = (float)(int64_t)ecx;

    f3 = 0.0f;
    f3 = (float)(int64_t)edi;

    cr::wr8(ld, 0x52, (uint8_t)eax);

    eax = ecx - r9d;
    f0 = (float)(int64_t)eax;
    f0 = f0 / f1;
    f1 = f0;
    f0 = 0.0f;
    f0 = (float)(int64_t)esi;
    goto L_1f8546;

L_1f8546:

    f0 = f0 / f3;
    eax = 1;
    f2 = f2 / f3;
    f0 = f0 * f1;
    cr::wr32(ld, 0x68, cr::f32_bits(f0));
    cr::wr32(ld, 0x64, cr::f32_bits(f2));

    return (uint8_t)eax;

L_1f8730:

    if (esi > g_cfg0c)
        goto L_1f8780;

    r10d = g_cfg00;

    eax = ebp;

    edx = 0;

    cr::wr8(ld, 0x51, 0);

    eax = eax - esi;

    if (r10d == 0)
        return 0;

    cr::wr8(ld, 0x50, (uint8_t)(eax / r10d));

    if (edi == 0)
        goto L_1f871e;

    esi = g_cfg08;

    if (esi < edi)
        goto L_1f8a40;

    eax = r12d;

    edx = 0;

    cr::wr64(ld, 0x64, 0);

    cr::wr8(ld, 0x52, (uint8_t)(eax / r10d));

    return 1;

L_1f8780:

    if (esi > g_cfg14)
        return 0;

    r10d = g_cfg00;

    eax = ebp;

    edx = 0;

    cr::wr8(ld, 0x51, 0);

    eax = eax - esi;

    if (r10d == 0)
        return 0;

    cr::wr8(ld, 0x50, (uint8_t)(eax / r10d));

    if (edi == 0)
        goto L_1f871e;

    if (r9d >= r8d)
        goto L_1f8a87;

    eax = r8d;
    f0 = 0.0f;
    eax = eax - r9d;
    r9d = r9d - r8d;
    f0 = (float)(int64_t)eax;
    esi = r9d + edi;

L_1f87ca:

    eax = ecx;
    edx = 0;
    f1 = 0.0f;
    eax = eax / r10d;

    f1 = (float)(int64_t)edi;
    f0 = f0 / f1;

    cr::wr8(ld, 0x52, (uint8_t)eax);

    eax = esi;
    cr::wr32(ld, 0x68, cr::f32_bits(f0));

    f0 = 0.0f;
    f0 = (float)(int64_t)eax;
    eax = 1;
    f0 = f0 / f1;
    cr::wr32(ld, 0x64, cr::f32_bits(f0));

    return (uint8_t)eax;

L_1f8a87:

    esi = edi;
    f0 = 0.0f;
    goto L_1f87ca;

L_1f8898:

    r11d = g_cfg08;

    if (r11d < edi)
        goto L_1f8940;

    eax = ebp;

    edx = 0;

    eax = eax - r13d;

    eax = eax - edi;

    cr::wr8(ld, 0x52, (uint8_t)(eax / r9d));

    goto L_1f871e;

L_1f8940:

    ebp = g_cfg14;

    eax = edi;

    f0 = 0.0f;
    f0 = (float)(int64_t)eax;

    if (ebp < r8d)
        goto L_1f8a00;

    eax = r12d;

    edx = 0;

    edi = edi - r11d;

    cr::wr8(ld, 0x52, (uint8_t)(eax / r9d));

L_1f8968:

    f1 = 0.0f;
    cr::wr32(ld, 0x64, 0);
    eax = 1;
    f1 = (float)(int64_t)edi;
    f1 = f1 / f0;
    cr::wr32(ld, 0x68, cr::f32_bits(f1));

    return (uint8_t)eax;

L_1f8a00:

    eax = esi;
    edx = 0;
    r10d = r10d - ecx;
    r8d = r8d - ebp;
    eax = eax - edi;
    f1 = 0.0f;
    eax = eax / r9d;
    f1 = (float)(int64_t)r10d;
    f1 = f1 / f0;
    cr::wr8(ld, 0x52, (uint8_t)eax);
    cr::wr32(ld, 0x68, cr::f32_bits(f1));

L_1f8a24:

    f1 = 0.0f;
    eax = 1;
    f1 = (float)(int64_t)r8d;
    f1 = f1 / f0;
    cr::wr32(ld, 0x64, cr::f32_bits(f1));

    return (uint8_t)eax;

L_1f88e0:

    eax = g_cfg14;
    if (eax >= r8d)
        goto L_1f89a0;

    edx = r8d;
    f2 = 0.0f;
    edx = edx - eax;
    eax = eax - r8d;
    f2 = (float)(int64_t)edx;
    r8d = eax + edi;

L_1f8904:

    eax = esi;
    f0 = 0.0f;
    f1 = 0.0f;
    edx = 0;
    eax = eax - edi;
    f1 = (float)(int64_t)ecx;
    f3 = 0.0f;
    eax = eax / r9d;
    f0 = (float)(int64_t)r11d;
    f3 = (float)(int64_t)edi;
    f0 = f0 / f1;
    cr::wr8(ld, 0x52, (uint8_t)eax);
    f1 = f0;
    f0 = 0.0f;
    f0 = (float)(int64_t)r8d;
    goto L_1f8546;

L_1f89a0:

    r8d = edi;
    f2 = 0.0f;
    goto L_1f8904;

L_1f89b0:

    r11d = edi;
    f1 = 0.0f;
    if (r10d < r8d)
        goto L_1f8a70;

L_1f89c0:

    eax = esi;
    f2 = 0.0f;
    f0 = 0.0f;
    edx = 0;
    eax = eax - edi;
    f2 = (float)(int64_t)edi;
    eax = eax / r9d;
    f0 = (float)(int64_t)r11d;
    f1 = f1 / f2;
    f0 = f0 / f2;
    cr::wr8(ld, 0x52, (uint8_t)eax);
    eax = 1;
    cr::wr32(ld, 0x64, cr::f32_bits(f1));
    cr::wr32(ld, 0x68, cr::f32_bits(f0));

    return (uint8_t)eax;

L_1f8a70:

    r11d = r10d;
    r8d = r8d - r10d;
    f1 = 0.0f;
    f1 = (float)(int64_t)r8d;
    r11d = r11d - ecx;
    goto L_1f89c0;

L_1f8a40:

    r11d = g_cfg10;
    eax = edi;
    f0 = 0.0f;
    f0 = (float)(int64_t)eax;
    if (r11d < r8d)
        goto L_1f8a92;

    eax = ebp;
    edx = 0;
    eax = eax - r13d;
    eax = eax - edi;
    edi = edi - esi;

    cr::wr8(ld, 0x52, (uint8_t)(eax / r10d));

    goto L_1f8968;

L_1f8a92:

    eax = ecx;
    edx = 0;
    r9d = r9d - ecx;
    r8d = r8d - r11d;

    eax = eax / r10d;
    f1 = 0.0f;
    f1 = (float)(int64_t)r9d;
    f1 = f1 / f0;
    cr::wr8(ld, 0x52, (uint8_t)eax);
    cr::wr32(ld, 0x68, cr::f32_bits(f1));

    goto L_1f8a24;

L_1f8070:

    return 0;
}
