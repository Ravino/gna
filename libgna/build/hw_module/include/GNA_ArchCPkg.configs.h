/**
 @copyright Copyright (C) 2026
 SPDX-License-Identifier: LGPL-2.1-or-later

 GNA 3.x hardware-module configuration ABI.

 GNA3_SetConfig takes a 32-bit configuration id (a table index), not a
 Gna2DeviceVersion and not a pointer to a structure.
*/

#pragma once

#include <cstdint>

typedef int32_t GNA3_Cfg_t;

constexpr GNA3_Cfg_t GNA3_CFG_2_0 = 2000;
constexpr GNA3_Cfg_t GNA3_CFG_3_0 = 3000;
constexpr GNA3_Cfg_t GNA3_CFG_EMBEDDED3_1 = 3100;
constexpr GNA3_Cfg_t GNA3_CFG_3_5 = 3500;

enum GNA3_Op_t : uint32_t
{
    GNA3_OP_1DCNN = 8,
    GNA3_OP_2DCNNc = 0x30,
};

enum GNA3_Prec_t : uint32_t
{
    GNA3_DIS = 0,
    GNA3_INT8 = 1,
    GNA3_INT16 = 2,
    GNA3_INT32 = 4,
};

enum GNA3_PoolType_t : uint32_t
{
    GNA3_POOL_DIS = 0,
    GNA3_POOL_MAX = 1,
    GNA3_POOL_SUM = 2,
};

enum GNA3_BiasType_t : uint32_t
{
    GNA3_BIASperKERNEL = 1,
};
