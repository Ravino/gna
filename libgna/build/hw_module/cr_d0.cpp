// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * cr_d0.cpp - first stage of the GNA 3.5 hardware-parameter builder.
 *
 * Fills the device-dependent block at ld + 0xd0 from the layer descriptor.
 * It is a leaf routine.
 *
 * C ABI: uint32_t cr_D0(uint8_t* ld, uint8_t* out), out == ld + 0xd0.
 * Return value: 0 on success; 9, 0xa, 0xb, 0xd and 0x10 are validation
 * failures.
 */

#include "gnahw_internal.h"

uint32_t cr_D0(uint8_t* ld, uint8_t* out)
{
    uint32_t eax = 0;
    uint32_t ecx = 0;
    uint32_t edx = 0;
    uint32_t edi = 0;
    uint32_t r8d = 0;
    uint32_t r9d = 0;
    uint32_t r10d = 0;
    uint32_t r11d = 0;

    const uint32_t op_cmp = cr::rd32(ld, 4);

    {
        const std::uintptr_t q =
            (reinterpret_cast<std::uintptr_t>(out) + 8u) & ~static_cast<std::uintptr_t>(7);
        uint32_t cnt =
            static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(out) - q) + 0x60u;
        cnt >>= 3;
        cr::wr64(out, 0, 0);
        cr::wr64(out, 0x58, 0);
        uint8_t* const dst = reinterpret_cast<uint8_t*>(q);
        for (uint32_t i = 0; i < cnt; ++i) {
            const uint64_t z = 0;
            std::memcpy(dst + i * 8u, &z, 8);
        }
    }

    if (op_cmp > 0x40u) goto L_1f76d0;

    switch (cr::rd32(ld, 4)) {
    case 0x00u: goto L_1f7af8;
    case 0x01u: goto L_1f76d0;
    case 0x02u: goto L_1f7790;
    case 0x08u: goto L_1f7a08;
    case 0x10u: goto L_1f7760;
    case 0x11u: goto L_1f7760;
    case 0x12u: goto L_1f79d0;
    case 0x13u: goto L_1f7cb0;
    case 0x30u: goto L_1f78c8;
    case 0x40u: goto L_1f7ba0;
    default:    goto L_1f76d0;
    }

L_1f76d0:
    cr::wr8(out, 0x58, 0);
    edi = 0;
    r8d = 0;

L_1f76d9:
    if (cr::rd8(out, 0x1a) == 0) goto L_1f7710;
    if ((uint8_t)edi == 0) goto L_1f76f6;

    eax = cr::rd16(out, 0x1c);
    edx = eax - 2u;
    eax = 0x0du;
    if ((uint16_t)edx > 0x7eu) goto L_1f7740;

L_1f76f6:
    if ((uint8_t)r8d == 0) goto L_1f7710;

    eax = cr::rd16(out, 0x1c);
    edx = eax - 1u;
    eax = 0x0du;
    if ((uint16_t)edx > 0x7fu) goto L_1f7740;

    goto L_1f7710;

L_1f7710:
    eax = cr::rd32(out, 0x24);
    if (eax == 0) goto L_1f7740;
    edi = cr::rd16(out, 0x2c);
    eax = 0x10u;
    if (cr::rd16(out, 0x30) > (uint16_t)edi)
        goto L_1f7740;
    eax = cr::rd16(out, 0x2e);

    eax = (cr::rd16(out, 0x32) > (uint16_t)eax) ? 1u : 0u;
    eax <<= 4;

L_1f7740:
    return eax;

L_1f7760:
    eax = cr::rd16(ld, 0x08);
    cr::wr32(out, 0x00, eax);
    eax = cr::rd16(ld, 0x08);
    cr::wr32(out, 0x04, eax);
    eax = cr::rd8(ld, 0x0a);
    cr::wr16(out, 0x08, (uint16_t)eax);
    eax = cr::rd32(ld, 0x0c);
    cr::wr32(out, 0x34, eax);
    cr::wr32(out, 0x44, eax);
    if (eax != 2u) goto L_1f79f7;

L_1f7787:
    cr::wr8(out, 0x58, 0);
    goto L_1f7710;

L_1f7790:
    eax = cr::rd16(ld, 0x08);
    r10d = 1;
    cr::wr32(out, 0x00, eax);
    eax = cr::rd16(ld, 0x08);
    cr::wr32(out, 0x04, eax);
    eax = cr::rd8(ld, 0x0a);
    cr::wr16(out, 0x18, (uint16_t)r10d);
    cr::wr16(out, 0x08, (uint16_t)eax);
    cr::wr64(out, 0x0c, 0x0001000100010001ull);
    eax = cr::rd32(ld, 0x18);
    cr::wr8(out, 0x0a, 1);
    cr::wr8(out, 0x1a, (eax != 0) ? 1 : 0);
    if (eax == 0) goto L_1f7e10;
    eax = cr::rd16(ld, 0x1c);
    cr::wr16(out, 0x1c, (uint16_t)eax);
    eax = cr::rd32(ld, 0x18);

L_1f77dc:
    cr::wr32(out, 0x20, eax);
    ecx = cr::rd32(ld, 0x0c);
    r8d = 0;
    edi = 1;
    cr::wr32(out, 0x34, ecx);
    eax = cr::rd32(ld, 0x10);
    cr::wr32(out, 0x38, eax);
    edx = cr::rd32(ld, 0x14);
    cr::wr32(out, 0x40, 1);
    cr::wr32(out, 0x54, 1);
    cr::wr32(out, 0x3c, edx);
    edx = 1;
    goto L_1f780c;

L_1f780c:
    if (ecx != 2u) goto L_1f7cd7;
    if (eax == 1u) goto L_1f7d28;

L_1f781e:
    cr::wr8(out, 0x58, 0);
    if ((uint8_t)edx == 0) goto L_1f782c;
    cr::wr32(out, 0x44, ecx);
    cr::wr32(out, 0x48, eax);
    goto L_1f782c;

L_1f7cd7:
    if (ecx != 1u) goto L_1f781e;
    if (eax != 2u) goto L_1f781e;
    cr::wr8(out, 0x58, 1);
    if ((uint8_t)edx == 0) goto L_1f782c;
    eax = edx;

L_1f7cf7:
    cr::wr64(out, 0x44, 0x0000000200000002ull);

L_1f7d05:
    if ((uint8_t)eax != 0) goto L_1f782c;
    goto L_1f76d9;

L_1f7d28:
    cr::wr8(out, 0x58, 1);
    eax = cr::rd8(out, 0x0a);
    if ((uint8_t)edx != 0) goto L_1f7cf7;
    goto L_1f7d05;

L_1f782c:
    edx = cr::rd16(out, 0x0c);
    eax = 9u;
    if ((uint16_t)edx == 0) goto L_1f7740;
    ecx = cr::rd16(out, 0x0e);
    if ((uint16_t)ecx == 0) goto L_1f7740;
    r9d = cr::rd16(out, 0x10);
    eax = 0x0au;
    if ((uint16_t)r9d == 0) goto L_1f7740;
    eax = cr::rd16(out, 0x12);
    {

        const uint8_t r10b = ((uint16_t)eax == 0) ? 1 : 0;
        const uint8_t r9b = ((uint16_t)edx < (uint16_t)r9d) ? 1 : 0;
        if ((uint8_t)(r10b | r9b) != 0) goto L_1f7d18;
    }
    if ((uint16_t)ecx < (uint16_t)eax) goto L_1f7d18;
    r9d = cr::rd8(out, 0x14);
    eax = 0x0bu;
    if ((int32_t)r9d >= (int32_t)edx) goto L_1f7740;
    r9d = cr::rd8(out, 0x15);
    if ((int32_t)edx <= (int32_t)r9d) goto L_1f7740;
    edx = cr::rd8(out, 0x16);
    if ((int32_t)edx >= (int32_t)ecx) goto L_1f7740;
    edx = cr::rd8(out, 0x17);
    if ((int32_t)ecx > (int32_t)edx) goto L_1f76d9;
    goto L_1f7740;

L_1f7d18:
    eax = 0x0au;
    goto L_1f7740;

L_1f78c8:
    eax = cr::rd32(ld, 0x0a);
    cr::wr8(out, 0x0a, 1);
    cr::wr32(out, 0x0c, eax);
    eax = cr::rd32(ld, 0x14);
    cr::wr32(out, 0x10, eax);
    r11d = cr::rd32(ld, 0x20);
    if (r11d != 0) goto L_1f7dd0;
    eax = cr::rd8(ld, 0x18);
    cr::wr8(out, 0x14, (uint8_t)eax);
    cr::wr8(out, 0x15, (uint8_t)eax);
    eax = cr::rd8(ld, 0x19);
    cr::wr8(out, 0x16, (uint8_t)eax);
    cr::wr8(out, 0x17, (uint8_t)eax);

L_1f78f9:
    eax = cr::rd16(ld, 0x08);
    cr::wr16(out, 0x18, (uint16_t)eax);
    eax = cr::rd32(ld, 0x3c);
    cr::wr8(out, 0x1a, (eax != 0) ? 1 : 0);
    if (eax == 0) goto L_1f7db8;
    eax = cr::rd16(ld, 0x40);
    cr::wr16(out, 0x1c, (uint16_t)eax);
    eax = cr::rd32(ld, 0x3c);

L_1f791b:
    cr::wr32(out, 0x20, eax);
    eax = cr::rd32(ld, 0x24);
    cr::wr32(out, 0x24, eax);
    ecx = cr::rd32(ld, 0x30);
    cr::wr32(out, 0x28, ecx);
    if (eax == 0) goto L_1f7da8;
    eax = cr::rd32(ld, 0x28);
    cr::wr32(out, 0x2c, eax);
    eax = cr::rd32(ld, 0x2c);
    cr::wr32(out, 0x30, eax);

L_1f793e:
    ecx = cr::rd32(ld, 0x13c);
    r8d = cr::rd32(ld, 0xf4);
    cr::wr32(out, 0x34, ecx);
    eax = cr::rd32(ld, 0x10);
    cr::wr32(out, 0x38, eax);
    edi = cr::rd32(ld, 0x34);
    cr::wr32(out, 0x3c, edi);
    edi = cr::rd32(ld, 0x38);
    cr::wr32(out, 0x4c, 8);
    cr::wr32(out, 0x40, edi);
    edi = 0;
    if (r8d == 0) goto L_1f797e;
    edi = cr::rd32(ld, 0xf0);
    if (r8d == 2) goto L_1f7e90;

L_1f797e:
    cr::wr32(out, 0x50, edi);
    edi = cr::rd32(ld, 0x104);
    if (edi == 1u) goto L_1f7ee0;
    edi = 1;

L_1f7995:
    edx = cr::rd32(ld, 0x04);
    if (edx == 8u) goto L_1f7ae5;
    if (edx > 8u) goto L_1f7d40;
    if (edx == 0u) goto L_1f7ae5;
    edi = 0;
    if (edx == 2u) edi = 1;

L_1f79b8:
    cr::wr32(out, 0x54, edi);
    edx = 1;
    r8d = 1;
    edi = 0;
    goto L_1f780c;

L_1f7ae5:
    edi = edi * g_cfg4c;
    edi <<= 3;
    goto L_1f79b8;

L_1f7d40:
    if (edx == 0x30u) goto L_1f7ae5;
    edi = 0;
    if (edx == 0x40u) edi = g_cfg4c;
    goto L_1f79b8;

L_1f7a08:
    eax = cr::rd16(ld, 0x0a);
    r8d = 1;
    r9d = 1;
    cr::wr8(out, 0x0a, 1);
    cr::wr16(out, 0x0c, (uint16_t)r8d);
    cr::wr16(out, 0x0e, (uint16_t)eax);
    eax = cr::rd16(ld, 0x10);
    cr::wr16(out, 0x10, (uint16_t)r9d);
    cr::wr16(out, 0x12, (uint16_t)eax);
    eax = cr::rd16(ld, 0x08);
    cr::wr32(out, 0x14, 0);
    cr::wr16(out, 0x18, (uint16_t)eax);
    eax = cr::rd32(ld, 0x24);
    cr::wr8(out, 0x1a, (eax != 0) ? 1 : 0);
    if (eax == 0) goto L_1f7e38;
    eax = cr::rd16(ld, 0x28);
    cr::wr16(out, 0x1c, (uint16_t)eax);
    eax = cr::rd32(ld, 0x24);

L_1f7a5b:
    cr::wr32(out, 0x20, eax);
    eax = cr::rd32(ld, 0x14);
    cr::wr32(out, 0x24, eax);
    if (eax == 0) goto L_1f7e28;
    eax = cr::rd8(ld, 0x18);
    ecx = 1;
    edi = 1;
    cr::wr16(out, 0x2c, (uint16_t)ecx);
    cr::wr16(out, 0x2e, (uint16_t)eax);
    eax = cr::rd8(ld, 0x19);
    cr::wr16(out, 0x30, (uint16_t)edi);
    cr::wr16(out, 0x32, (uint16_t)eax);

L_1f7a8e:
    ecx = cr::rd32(ld, 0x13c);
    r8d = cr::rd32(ld, 0xf4);
    cr::wr32(out, 0x34, ecx);
    eax = cr::rd32(ld, 0x0c);
    cr::wr32(out, 0x38, eax);
    edi = cr::rd32(ld, 0x1c);
    cr::wr32(out, 0x3c, edi);
    edi = cr::rd32(ld, 0x20);
    cr::wr32(out, 0x4c, 8);
    cr::wr32(out, 0x40, edi);
    edi = 0;
    if (r8d == 0) goto L_1f7ace;
    edi = cr::rd32(ld, 0xf0);
    if (r8d == 2) goto L_1f7e70;

L_1f7ace:
    cr::wr32(out, 0x50, edi);
    edi = cr::rd32(ld, 0x104);
    if (edi == 1u) goto L_1f7ec8;
    edi = 1;
    goto L_1f7ae5;

L_1f7af8:
    eax = cr::rd16(ld, 0x08);
    r11d = 1;
    cr::wr32(out, 0x00, eax);
    edi = cr::rd16(ld, 0x0a);
    ecx = eax;
    cr::wr32(out, 0x04, edi);
    eax = edi;
    edi = cr::rd8(ld, 0x0c);
    cr::wr16(out, 0x0c, (uint16_t)ecx);
    cr::wr16(out, 0x08, (uint16_t)edi);
    cr::wr16(out, 0x0e, (uint16_t)r11d);
    cr::wr32(out, 0x10, 0x00010001u);
    cr::wr16(out, 0x18, (uint16_t)eax);
    eax = cr::rd32(ld, 0x1c);
    cr::wr8(out, 0x0a, 1);
    cr::wr8(out, 0x1a, (eax != 0) ? 1 : 0);
    if (eax == 0) goto L_1f7df8;
    eax = cr::rd16(ld, 0x20);
    cr::wr16(out, 0x1c, (uint16_t)eax);
    eax = cr::rd32(ld, 0x1c);

L_1f7b49:
    cr::wr32(out, 0x20, eax);
    ecx = cr::rd32(ld, 0x10);
    cr::wr32(out, 0x34, ecx);
    eax = cr::rd32(ld, 0x14);
    cr::wr32(out, 0x38, eax);
    edi = cr::rd32(ld, 0x18);
    cr::wr32(out, 0x40, 1);
    cr::wr32(out, 0x3c, edi);
    edi = cr::rd32(ld, 0x104);
    if (edi == 1u) goto L_1f7eb0;
    edi = 1;

L_1f7b79:
    edi = edi * g_cfg4c;
    edx = 1;
    r8d = 0;
    edi <<= 3;
    cr::wr32(out, 0x54, edi);
    edi = 1;
    goto L_1f780c;

L_1f7ba0:
    eax = cr::rd32(ld, 0x08);
    cr::wr8(out, 0x0a, 1);
    cr::wr32(out, 0x0c, eax);
    eax = cr::rd32(ld, 0x10);
    cr::wr32(out, 0x10, eax);
    r10d = cr::rd32(ld, 0x1c);
    if (r10d != 0) goto L_1f7d80;
    eax = cr::rd8(ld, 0x14);
    cr::wr8(out, 0x14, (uint8_t)eax);
    cr::wr8(out, 0x15, (uint8_t)eax);
    eax = cr::rd8(ld, 0x15);
    cr::wr8(out, 0x16, (uint8_t)eax);
    cr::wr8(out, 0x17, (uint8_t)eax);

L_1f7bd1:
    eax = cr::rd16(ld, 0x138);
    cr::wr16(out, 0x18, (uint16_t)eax);
    eax = cr::rd32(ld, 0x38);
    cr::wr8(out, 0x1a, (eax != 0) ? 1 : 0);
    if (eax == 0) goto L_1f7d70;
    eax = cr::rd16(ld, 0x3c);
    cr::wr16(out, 0x1c, (uint16_t)eax);
    eax = cr::rd32(ld, 0x38);

L_1f7bf6:
    cr::wr32(out, 0x20, eax);
    eax = cr::rd32(ld, 0x20);
    cr::wr32(out, 0x24, eax);
    ecx = cr::rd32(ld, 0x24);
    cr::wr32(out, 0x28, ecx);
    if (eax == 0) goto L_1f7d60;
    eax = cr::rd32(ld, 0x28);
    cr::wr32(out, 0x2c, eax);
    eax = cr::rd32(ld, 0x2c);
    cr::wr32(out, 0x30, eax);

L_1f7c19:
    ecx = cr::rd32(ld, 0x13c);
    r8d = 8;
    cr::wr32(out, 0x34, ecx);
    eax = cr::rd32(ld, 0x0c);
    cr::wr32(out, 0x38, eax);
    edi = cr::rd32(ld, 0x30);
    cr::wr32(out, 0x3c, edi);
    edi = cr::rd32(ld, 0x34);
    cr::wr32(out, 0x40, edi);
    cr::wr64(out, 0x44, 0x0000000200000002ull);
    edi = g_cfg40;
    if (edi == 0x0e10u) goto L_1f7c6c;
    if (edi == 0x0e11u) goto L_1f7c66;
    if (edi == 0x270fu) goto L_1f7c66;
    goto L_1f7c6c;

L_1f7c66:
    r8d = 4;

L_1f7c6c:
    cr::wr32(out, 0x4c, r8d);
    r8d = cr::rd32(ld, 0xf4);
    edi = 0;
    if (r8d == 0) goto L_1f7c8e;
    edi = cr::rd32(ld, 0xf0);
    if (r8d == 2) goto L_1f7e50;

L_1f7c8e:
    edx = g_cfg4c;
    cr::wr32(out, 0x50, edi);
    r8d = 1;
    edi = 0;
    cr::wr32(out, 0x54, edx);
    edx = 0;
    goto L_1f780c;

L_1f79d0:
    eax = cr::rd32(ld, 0x10);
    cr::wr32(out, 0x34, eax);
    ecx = cr::rd16(ld, 0x08);
    cr::wr32(out, 0x00, ecx);
    ecx = cr::rd16(ld, 0x0c);
    cr::wr32(out, 0x04, ecx);
    edx = cr::rd8(ld, 0x0e);
    cr::wr32(out, 0x20, eax);
    cr::wr16(out, 0x08, (uint16_t)edx);
    if (eax == 2u) goto L_1f7787;

L_1f79f7:
    cr::wr8(out, 0x58, 0);
    r8d = 0;
    edi = 0;
    goto L_1f76d9;

L_1f7cb0:
    cr::wr32(out, 0x34, 1);
    eax = cr::rd32(ld, 0x10);
    cr::wr32(out, 0x00, eax);
    cr::wr32(out, 0x04, eax);
    eax = cr::rd16(ld, 0x0c);
    cr::wr32(out, 0x20, 1);
    cr::wr16(out, 0x08, (uint16_t)eax);
    cr::wr8(out, 0x58, 0);
    goto L_1f7710;

L_1f7da8:
    cr::wr64(out, 0x2c, 0);
    goto L_1f793e;

L_1f7db8:
    ecx = 0;
    eax = 4;
    cr::wr16(out, 0x1c, (uint16_t)ecx);
    goto L_1f791b;

L_1f7dd0:
    eax = cr::rd8(ld, 0x1a);
    cr::wr8(out, 0x14, (uint8_t)eax);
    eax = cr::rd8(ld, 0x1b);
    cr::wr8(out, 0x15, (uint8_t)eax);
    eax = cr::rd8(ld, 0x1c);
    cr::wr8(out, 0x16, (uint8_t)eax);
    eax = cr::rd8(ld, 0x1d);
    cr::wr8(out, 0x17, (uint8_t)eax);
    goto L_1f78f9;

L_1f7df8:
    r9d = 0;
    eax = 4;
    cr::wr16(out, 0x1c, (uint16_t)r9d);
    goto L_1f7b49;

L_1f7e10:
    r8d = 0;
    eax = 4;
    cr::wr16(out, 0x1c, (uint16_t)r8d);
    goto L_1f77dc;

L_1f7e28:
    cr::wr64(out, 0x2c, 0);
    goto L_1f7a8e;

L_1f7e38:
    edi = 0;
    eax = 4;
    cr::wr16(out, 0x1c, (uint16_t)edi);
    goto L_1f7a5b;

L_1f7e50:
    if (edi == 1u) goto L_1f7ef6;
    edx = 4;
    if (edi == 2u) edi = edx;
    goto L_1f7c8e;

L_1f7ef6:
    edi = 2;
    goto L_1f7c8e;

L_1f7e70:
    if (edi == 1u) goto L_1f7f00;
    r8d = 4;
    if (edi == 2u) edi = r8d;
    goto L_1f7ace;

L_1f7f00:
    edi = 2;
    goto L_1f7ace;

L_1f7e90:
    if (edi == 1u) goto L_1f7f0a;
    r8d = 4;
    if (edi == 2u) edi = r8d;
    goto L_1f797e;

L_1f7f0a:
    edi = 2;
    goto L_1f797e;

L_1f7eb0:
    edx = 2;
    if (cr::rd32(ld, 0x108) == 1u) edi = edx;
    goto L_1f7b79;

L_1f7ec8:
    edx = 2;
    if (cr::rd32(ld, 0x108) == 1u) edi = edx;
    goto L_1f7ae5;

L_1f7ee0:
    r8d = 2;
    if (cr::rd32(ld, 0x108) == 1u) edi = r8d;
    goto L_1f7995;

L_1f7d60:
    cr::wr64(out, 0x2c, 0);
    goto L_1f7c19;

L_1f7d70:
    eax = 0;
    cr::wr16(out, 0x1c, (uint16_t)eax);
    eax = 4;
    goto L_1f7bf6;

L_1f7d80:
    eax = cr::rd8(ld, 0x16);
    cr::wr8(out, 0x14, (uint8_t)eax);
    eax = cr::rd8(ld, 0x17);
    cr::wr8(out, 0x15, (uint8_t)eax);
    eax = cr::rd8(ld, 0x18);
    cr::wr8(out, 0x16, (uint8_t)eax);
    eax = cr::rd8(ld, 0x19);
    cr::wr8(out, 0x17, (uint8_t)eax);
    goto L_1f7bd1;
}
