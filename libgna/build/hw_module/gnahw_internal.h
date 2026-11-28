// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * gnahw_internal.h - internal interface of the GNA 3.5 hardware parameter
 * builder (gnahw).
 *
 * All functions operate on the 0x1a8-byte GNA3_LD_t image (see
 * GNA_ArchCPkg.h for the named fields; the code uses raw byte offsets).
 *
 * Numeric model:
 *   - 32-bit arithmetic wraps; every intermediate is spelled as uint32_t.
 *   - Signed comparisons use int32_t casts; unsigned ones use plain uint32_t.
 *   - 16-bit values are loaded with rd16()/rdi16().
 *   - Doubles are IEEE-754 binary64, floats binary32, and the build uses
 *     -ffp-contract=off so no FMA contraction changes results.
 */

#ifndef GNA3_GNAHW_INTERNAL_H
#define GNA3_GNAHW_INTERNAL_H

#include <cstdint>
#include <cstring>
#include <cmath>

namespace cr {

inline uint8_t rd8(const uint8_t* p, unsigned o) { return p[o]; }

inline uint16_t rd16(const uint8_t* p, unsigned o)
{
    uint16_t v;
    std::memcpy(&v, p + o, 2);
    return v;
}

inline uint32_t rd32(const uint8_t* p, unsigned o)
{
    uint32_t v;
    std::memcpy(&v, p + o, 4);
    return v;
}

inline uint64_t rd64(const uint8_t* p, unsigned o)
{
    uint64_t v;
    std::memcpy(&v, p + o, 8);
    return v;
}

inline int16_t rdi16(const uint8_t* p, unsigned o)
{
    return (int16_t)rd16(p, o);
}

inline int32_t rdi32(const uint8_t* p, unsigned o)
{
    return (int32_t)rd32(p, o);
}

inline void wr8(uint8_t* p, unsigned o, uint8_t v) { p[o] = v; }

inline void wr16(uint8_t* p, unsigned o, uint16_t v)
{
    std::memcpy(p + o, &v, 2);
}

inline void wr32(uint8_t* p, unsigned o, uint32_t v)
{
    std::memcpy(p + o, &v, 4);
}

inline void wr64(uint8_t* p, unsigned o, uint64_t v)
{
    std::memcpy(p + o, &v, 8);
}

inline float f32(uint32_t bits)
{
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

inline uint32_t f32_bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

inline double cr_or_sign_bits(double value, double sign_src)
{
    uint64_t v, s;
    std::memcpy(&v, &value, 8);
    std::memcpy(&s, &sign_src, 8);
    v |= (s & 0x8000000000000000ULL);
    double r;
    std::memcpy(&r, &v, 8);
    return r;
}

inline double cr_abs_bits(double x)
{
    uint64_t v;
    std::memcpy(&v, &x, 8);
    v &= 0x7fffffffffffffffULL;
    double r;
    std::memcpy(&r, &v, 8);
    return r;
}

inline double cr_trunc_signfix(double x)
{
    const int64_t t = (int64_t)x;
    double d = (double)t;
    const bool gt = !(d <= x);
    if (gt)
        d -= 1.0;
    return cr_or_sign_bits(d, x);
}

inline double cr_trunc_guarded(double x)
{
    if (cr_abs_bits(x) < 4503599627370496.0)
        return cr_trunc_signfix(x);
    return x;
}

inline uint32_t cr_ceil_div_u32(uint32_t a, uint32_t b)
{
    return a / b + ((a % b) != 0);
}

inline uint16_t cr_ceil_div_u16(uint16_t a, uint16_t b)
{
    return (uint16_t)(a / b + ((a % b) != 0));
}

}

extern uint32_t g_cfg00;
extern uint32_t g_cfg04;
extern uint32_t g_cfg08;
extern uint32_t g_cfg0c;
extern uint32_t g_cfg10;
extern uint32_t g_cfg14;
extern uint32_t g_cfg18;
extern uint32_t g_cfg20;
extern uint32_t g_cfg24;
extern uint32_t g_cfg28;
extern uint32_t g_cfg2c;
extern uint32_t g_cfg30;
extern uint32_t g_cfg40;
extern uint32_t g_cfg44;
extern uint32_t g_cfg48;
extern uint32_t g_cfg4c;
extern uint32_t g_cfg50;
extern uint32_t g_cfg54;
extern uint32_t g_cfg58;
extern uint32_t g_cfg5c;
extern uint32_t g_cfg60;
extern uint32_t g_cfg64;
extern uint32_t g_cfg68;

uint32_t cr_D0(uint8_t* ld, uint8_t* out);
uint32_t cr_D1(uint8_t* ld, uint8_t* out);
uint32_t cr_AdaptHW(uint8_t* ld, uint8_t* out);

bool cr_Validator(const uint8_t* ld);

uint8_t cr_Layout(uint8_t* ld);

uint8_t cr_Ascent(uint8_t* ld);

uint8_t cr_Chooser(uint8_t* ld);

bool cr_PopLD(uint8_t* ld);

#endif
