// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * cr_popld.cpp - GNA3_PopLD body.
 *
 * GNA3_PopLD validates a GNA3_LD_t layer descriptor (0x1a8 bytes) for the
 * configured device, runs the descriptor builders (cr_D0 -> ld+0xd0,
 * cr_D1 -> ld+0x140, cr_AdaptHW -> ld+0x44) and, when all of them succeed,
 * marks the descriptor valid.
 *
 * Status convention: on success ld+0x12c is 0, ld[0] is set to 1 and the
 * function returns true; on failure a nonzero Gna2Status-style code is
 * stored at ld+0x12c and the function returns false.
 */

#include "gnahw_internal.h"

bool cr_PopLD(uint8_t* ld)
{
    uint32_t eax = 0;
    uint32_t ecx = 0;
    uint32_t edx = 0;
    uint32_t esi = 0;
    uint32_t edi = 0;
    uint32_t r8d = 0;
    uint32_t r9d = 0;
    uint32_t r10d = 0;
    uint32_t r11d = 0;

    if (ld == nullptr)
        return false;

    eax = g_cfg68;

    cr::wr8(ld, 0, 0);

    edx = (eax == 0u) ? 1u : 0u;

    cr::wr32(ld, 0x12c, edx);

    if (eax == 0u)
        goto L1f9ed0;

    edx = g_cfg44;

    if (edx > 0x28u)
        goto L1f9e90;

    if (edx <= 0x13u)
        goto L1f9eb8;

    eax = edx - 0x14u;
    if (eax > 0x14u)
        goto L1f9eb8;

    if (eax == 0x0fu)
        goto L1f9f35;

    goto L1f9eb8;

L1f9e90:

    if (edx != 0x63u)
        goto L1f9eb8;

    goto L1f9eb8;

L1f9eb8:

    cr::wr32(ld, 0x12c, 2);
    eax = 0;
    goto L1f9ed2;

L1f9ec6:

    cr::wr32(ld, 0x12c, 0x14);
L1f9ed0:

    eax = 0;
L1f9ed2:

    return eax != 0u;

L1f9f04:

    if (eax > 0x40u)
        goto L1f9f62;

    if (eax == 0x30u)
        goto L1fa25a;

    goto L1f9eb8;

L1f9f35:

    eax = cr::rd32(ld, 4);
    if (eax > 0x30u)
        goto L1f9eb8;

    if (((0x1000000070005ULL >> eax) & 1ULL) == 0ULL) {

        cr::wr32(ld, 0x12c, 2);
        eax = 0;
        goto L1f9ed2;
    }

    goto L1f9f04;

L1f9f62:

    cr::wr32(ld, 0x12c, 0x19);
    eax = 0;
    goto L1f9ed2;

L1f9fbd:

    eax = cr_D0(ld, ld + 0xd0);

    cr::wr32(ld, 0x12c, eax);
    if (eax != 0u)
        goto L1f9ed0;

    eax = cr_D1(ld, ld + 0x140);

    cr::wr32(ld, 0x12c, eax);
    if (eax != 0u)
        goto L1f9ed0;

    eax = cr_AdaptHW(ld, ld + 0x44);

    cr::wr32(ld, 0x12c, eax);
    if (eax != 0u)
        goto L1f9ed0;

    if (g_cfg44 == 0x1eu)
        goto L1fa430;

L1fa01e:

    cr::wr8(ld, 0, 1);
    eax = 1;
    goto L1f9ed2;

L1fa068:

    eax = 3;
L1fa06d:

    cr::wr32(ld, 0x12c, eax);
    eax = 0;
    goto L1f9ed2;

L1fa0da:

    eax = 0x10;
    goto L1fa06d;

L1fa19c:

    eax = 0x16;
    goto L1fa06d;

L1fa25a:

    ecx = cr::rd16(ld, 0x8);
    eax = ecx;
    if (ecx > g_cfg28)
        goto L1fa390;

    ecx = g_cfg2c;
    if (ecx == 0u)
        goto L1fa283;

    if (cr::rd32(ld, 0x13c) == 1u)
        goto L1fa418;

L1fa283:

    ecx = g_cfg30;
    if (ecx == 0u)
        goto L1fa29a;

    if (cr::rd32(ld, 0x13c) == 2u)
        goto L1fa418;

L1fa29a:

    ecx = cr::rd16(ld, 0xa);
    if (cr::rd16(ld, 0x14) > (uint16_t)ecx)
        goto L1fa3f8;

    esi = cr::rd16(ld, 0xc);
    if (cr::rd16(ld, 0x16) > (uint16_t)esi)
        goto L1fa3f8;

    r9d = cr::rd8(ld, 0x18);
    r8d = (uint16_t)ecx;
    edi = r9d;
    if ((int32_t)r9d >= (int32_t)r8d)
        goto L1fa408;

    r10d = cr::rd8(ld, 0x19);
    r9d = (uint16_t)esi;
    r8d = r10d;
    if ((int32_t)r10d >= (int32_t)r9d)
        goto L1fa408;

    r9d = cr::rd32(ld, 0x24);
    if (r9d == 0u)
        goto L1fa309;

    r11d = cr::rd16(ld, 0x28);
    if (cr::rd16(ld, 0x2c) > (uint16_t)r11d)
        goto L1fa0da;

    r11d = cr::rd16(ld, 0x2a);
    if (cr::rd16(ld, 0x2e) > (uint16_t)r11d)
        goto L1fa0da;

L1fa309:

    if (edx == 0x1eu)
        goto L1fa48c;

    if (edx == 0x1fu)
        goto L1fa5b0;

    if ((int32_t)edx > 0x27)
        goto L1f9fbd;

L1fa324:

    eax = cr::rd32(ld, 0x30);
    if (eax == 0u)
        goto L1f9fbd;

    eax = 0x11;
    goto L1fa06d;

L1fa339:

    eax = 0x16;
    if (cr::rd32(ld, 0x10) != 1u)
        goto L1fa06d;

    eax = esi - 1u;
    if ((uint16_t)eax <= 1)
        goto L1fa660;

    if ((uint16_t)esi == 3)
        goto L1fa6cf;

    if ((uint16_t)esi == 4)
        goto L1fa6bc;

    if ((uint16_t)esi == 5)
        goto L1fa6a9;

    esi = esi - 6u;
    if ((uint16_t)esi > 1)
        goto L1fa390;

    edx = edx - 8u;
    if ((uint16_t)edx <= 0x58)
        goto L1fa582;

L1fa390:

    eax = 4;
    goto L1fa06d;

L1fa3f8:

    eax = 0xa;
    goto L1fa06d;

L1fa408:

    eax = 0xb;
    goto L1fa06d;

L1fa418:

    esi = cr::rd16(ld, 0x138);
    if (ecx >= esi)
        goto L1fa29a;

    goto L1fa068;

L1fa430:

    if (cr::rd32(ld, 4) != 0x30u)
        goto L1fa01e;

    if (cr::rd8(ld, 0x4f) != 8)
        goto L1f9ec6;

    eax = cr::rd16(ld, 0x48);
    if ((uint16_t)eax > 0xff)
        goto L1fa456;

    if ((eax & 0x7u) == 0u)
        goto L1fa01e;

L1fa456:

    cr::wr32(ld, 0x12c, 0x13);
    eax = 0;
    goto L1f9ed2;

L1fa48c:

    edx = cr::rd32(ld, 0x3c);

    if (edx == 1u)
        goto L1fa5e0;

    if (edx != 2u)
        goto L1fa4ab;

    if ((uint16_t)eax == 1)
        goto L1fa4ab;

    if ((eax & 1u) != 0u)
        goto L1fa390;

L1fa4ab:

    if (cr::rd32(ld, 0x34) == 1u)
        goto L1fa5fc;

    if ((eax & 0x7u) != 0u)
        goto L1fa651;

    edi = (edi & 0xffffff00u) | (((edi & 0xffu) | (r8d & 0xffu)) & 0xffu);
    if ((edi & 0xffu) != 0u)
        goto L1fa408;

    if (edx == 0u)
        goto L1fa4d6;

    if (edx != cr::rd32(ld, 0x13c))
        goto L1fa19c;

L1fa4d6:

    eax = cr::rd16(ld, 0x132);
    eax = eax - 0x10u;
    if ((uint16_t)eax > 0x170)
        goto L1fa068;

    eax = cr::rd32(ld, 0x134);
    eax = eax - 0x10u;
    if (eax > 0xe0u)
        goto L1fa068;

    edx = cr::rd16(ld, 0x138);
    if ((edx & 0x7u) != 0u)
        goto L1fa068;

    ecx = ecx - 1u;
    if ((uint16_t)ecx > 6)
        goto L1fa390;

    eax = cr::rd32(ld, 0x13c);
    if (eax == 1u)
        goto L1fa339;
    if (eax != 2u)
        goto L1fa19c;

    if (cr::rd32(ld, 0x10) != 2u)
        goto L1fa19c;

    if ((uint16_t)esi == 1)
        goto L1fa660;

    eax = esi - 2u;
    if ((uint16_t)eax <= 1)
        goto L1fa697;

    if ((uint16_t)esi == 4)
        goto L1fa685;

    if ((uint16_t)esi == 5)
        goto L1fa673;

    esi = esi - 6u;
    if ((uint16_t)esi > 1)
        goto L1fa390;

    edx = edx - 8u;
    if ((uint16_t)edx > 0x28)
        goto L1fa390;

L1fa582:

    if (r9d == 0u)
        goto L1fa324;

    eax = cr::rd16(ld, 0x28);
    if (cr::rd16(ld, 0x2a) != (uint16_t)eax)
        goto L1fa59f;

    if ((uint16_t)eax <= 3)
        goto L1fa324;

L1fa59f:

    eax = 0xf;
    goto L1fa06d;

L1fa5b0:

    edx = cr::rd32(ld, 0x3c);

    if (edx == 1u)
        goto L1fa606;

    if (edx != 2u)
        goto L1fa324;

    if ((uint16_t)eax == 1)
        goto L1fa324;

    if ((eax & 1u) == 0u)
        goto L1fa324;

    goto L1fa390;

L1fa5e0:

    r10d = eax - 1u;
    if ((uint16_t)r10d <= 1)
        goto L1fa4ab;

    if ((eax & 0x3u) == 0u)
        goto L1fa4ab;

    goto L1fa390;

L1fa5fc:

    eax = 5;
    goto L1fa06d;

L1fa606:

    edx = eax - 1u;
    if ((uint16_t)edx <= 1)
        goto L1fa324;

    if ((eax & 0x3u) == 0u)
        goto L1fa324;

    goto L1fa390;

L1fa651:

    eax = 0x17;
    goto L1fa06d;

L1fa660:

    edx = edx - 8u;
    if ((uint16_t)edx <= 0x178)
        goto L1fa582;

    goto L1fa390;

L1fa673:

    edx = edx - 8u;
    if ((uint16_t)edx <= 0x38)
        goto L1fa582;

    goto L1fa390;

L1fa685:

    edx = edx - 8u;
    if ((uint16_t)edx <= 0x48)
        goto L1fa582;

    goto L1fa390;

L1fa697:

    edx = edx - 8u;
    if ((uint16_t)edx <= 0x70)
        goto L1fa582;

    goto L1fa390;

L1fa6a9:

    edx = edx - 8u;
    if ((uint16_t)edx <= 0x80)
        goto L1fa582;

    goto L1fa390;

L1fa6bc:

    edx = edx - 8u;
    if ((uint16_t)edx <= 0xa0)
        goto L1fa582;

    goto L1fa390;

L1fa6cf:

    edx = edx - 8u;
    if ((uint16_t)edx <= 0xe8)
        goto L1fa582;

    goto L1fa390;
}
