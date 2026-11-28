/**
 @copyright Copyright (C) 2026
 SPDX-License-Identifier: LGPL-2.1-or-later

 GNA3 layer-descriptor ABI used by the libgna hardware module.
 The static_asserts at the end of this file pin the offsets that matter.
*/

#pragma once

#include <cstddef>
#include <cstdint>

#include "GNA_ArchCPkg.configs.h"

struct GNA3_Dim2D16
{
    uint16_t H;
    uint16_t W;
};

struct GNA3_Dim2D8
{
    uint8_t H;
    uint8_t W;
};

struct GNA3_IFV_t
{
    uint16_t N;
    uint16_t H;
    uint32_t W;
    uint16_t C;
    uint16_t Reserved;
    GNA3_Prec_t Prec;
};

struct GNA3_Op1DCNN_t
{
    uint16_t NConvFilters;
    uint16_t NConvFilterElements;
    GNA3_Prec_t KPrec;
    uint16_t InputConvStride;
    uint16_t Reserved0A;
    uint32_t PType;
    uint8_t PWin;
    uint8_t PStr;
    uint16_t Reserved12;
    GNA3_Prec_t BPrec;
    uint32_t BType;
    uint32_t ACTx;
    uint16_t NSegs;
    uint8_t Reserved22[0x1a];
};

struct GNA3_Op2DCNNc_t
{
    uint16_t KNum;
    GNA3_Dim2D16 KDim;
    uint16_t Reserved06;
    GNA3_Prec_t KPrec;
    GNA3_Dim2D16 CStr;
    GNA3_Dim2D8 CZPad;
    uint8_t Reserved12[0x0a];
    uint32_t PType;
    GNA3_Dim2D16 PWin;
    GNA3_Dim2D16 PStr;
    uint32_t PoolReserved;
    GNA3_Prec_t BPrec;
    uint32_t BType;
    uint32_t ACTx;
    uint16_t NSegs;
    uint8_t Reserved3A[2];
};

union GNA3_OpStruct_t
{
    GNA3_Op1DCNN_t GNA3_OP_1DCNN;
    GNA3_Op2DCNNc_t GNA3_OP_2DCNNc;
    uint8_t Raw[0x3c];
};

struct GNA3_AdaptHW
{
    bool Valid;
    uint8_t Reserved01;
    uint16_t Reserved02;
    uint16_t KWG;
    uint16_t KWGIter;
    uint16_t Reserved08;
    uint8_t Reserved0A;
    uint8_t uT;
    uint8_t KMemBase;
    uint8_t CMemBase;
    uint8_t PMemBase;
    uint8_t Reserved0F[0x1b];
    uint8_t Reserved2A;
    uint8_t Reserved2B;
    uint8_t Derived[0x60];
};

struct GNA3_LD_t
{
    uint8_t Valid;
    uint8_t Reserved001[3];
    uint32_t Op;
    GNA3_OpStruct_t OpStruct;
    GNA3_AdaptHW AdaptHW;
    uint8_t Derived0[0x60];
    GNA3_IFV_t IFV;
    uint8_t Derived1[0x60];
    void* OwnedBuffer;
};

using GNA3_Config_t = GNA3_Cfg_t;
using GNA3_AdaptHW_t = GNA3_AdaptHW;

extern "C" {

GNA3_LD_t* GNA3_NewLD(void);
GNA3_LD_t* GNA3_CpyLD(const GNA3_LD_t* source);
void GNA3_FreeLD(GNA3_LD_t* ld);
bool GNA3_PopLD(GNA3_LD_t* ld);
bool GNA3_SetConfig(GNA3_Cfg_t config);
bool GNA3_GetConfig(GNA3_Cfg_t* config);

bool GNA3_IsAvailable(void);

}

static_assert(sizeof(GNA3_IFV_t) == 0x10, "GNA3_IFV_t layout");
static_assert(offsetof(GNA3_IFV_t, N) == 0x00, "GNA3_IFV_t::N");
static_assert(offsetof(GNA3_IFV_t, H) == 0x02, "GNA3_IFV_t::H");
static_assert(offsetof(GNA3_IFV_t, W) == 0x04, "GNA3_IFV_t::W");
static_assert(offsetof(GNA3_IFV_t, C) == 0x08, "GNA3_IFV_t::C");
static_assert(offsetof(GNA3_IFV_t, Prec) == 0x0c, "GNA3_IFV_t::Prec");

static_assert(sizeof(GNA3_Op1DCNN_t) == 0x3c, "GNA3_Op1DCNN_t layout");
static_assert(offsetof(GNA3_Op1DCNN_t, KPrec) == 0x04, "GNA3_Op1DCNN_t::KPrec");
static_assert(offsetof(GNA3_Op1DCNN_t, InputConvStride) == 0x08, "GNA3_Op1DCNN_t::InputConvStride");
static_assert(offsetof(GNA3_Op1DCNN_t, PType) == 0x0c, "GNA3_Op1DCNN_t::PType");
static_assert(offsetof(GNA3_Op1DCNN_t, BPrec) == 0x14, "GNA3_Op1DCNN_t::BPrec");
static_assert(offsetof(GNA3_Op1DCNN_t, NSegs) == 0x20, "GNA3_Op1DCNN_t::NSegs");

static_assert(sizeof(GNA3_Op2DCNNc_t) == 0x3c, "GNA3_Op2DCNNc_t layout");
static_assert(offsetof(GNA3_Op2DCNNc_t, KDim) == 0x02, "GNA3_Op2DCNNc_t::KDim");
static_assert(offsetof(GNA3_Op2DCNNc_t, KPrec) == 0x08, "GNA3_Op2DCNNc_t::KPrec");
static_assert(offsetof(GNA3_Op2DCNNc_t, CStr) == 0x0c, "GNA3_Op2DCNNc_t::CStr");
static_assert(offsetof(GNA3_Op2DCNNc_t, CZPad) == 0x10, "GNA3_Op2DCNNc_t::CZPad");
static_assert(offsetof(GNA3_Op2DCNNc_t, PType) == 0x1c, "GNA3_Op2DCNNc_t::PType");
static_assert(offsetof(GNA3_Op2DCNNc_t, PWin) == 0x20, "GNA3_Op2DCNNc_t::PWin");
static_assert(offsetof(GNA3_Op2DCNNc_t, PStr) == 0x24, "GNA3_Op2DCNNc_t::PStr");
static_assert(offsetof(GNA3_Op2DCNNc_t, PoolReserved) == 0x28, "GNA3_Op2DCNNc_t::PoolReserved");
static_assert(offsetof(GNA3_Op2DCNNc_t, BPrec) == 0x2c, "GNA3_Op2DCNNc_t::BPrec");
static_assert(offsetof(GNA3_Op2DCNNc_t, ACTx) == 0x34, "GNA3_Op2DCNNc_t::ACTx");
static_assert(offsetof(GNA3_Op2DCNNc_t, NSegs) == 0x38, "GNA3_Op2DCNNc_t::NSegs");

static_assert(sizeof(GNA3_AdaptHW) == 0x8c, "GNA3_AdaptHW layout");
static_assert(offsetof(GNA3_AdaptHW, KWG) == 0x04, "GNA3_AdaptHW_t::KWG");
static_assert(offsetof(GNA3_AdaptHW, KWGIter) == 0x06, "GNA3_AdaptHW_t::KWGIter");
static_assert(offsetof(GNA3_AdaptHW, uT) == 0x0b, "GNA3_AdaptHW_t::uT");
static_assert(offsetof(GNA3_AdaptHW, KMemBase) == 0x0c, "GNA3_AdaptHW_t::KMemBase");
static_assert(offsetof(GNA3_AdaptHW, CMemBase) == 0x0d, "GNA3_AdaptHW_t::CMemBase");
static_assert(offsetof(GNA3_AdaptHW, PMemBase) == 0x0e, "GNA3_AdaptHW_t::PMemBase");

static_assert(sizeof(GNA3_LD_t) == 0x1a8, "GNA3_LD_t layout");
static_assert(offsetof(GNA3_LD_t, Op) == 0x004, "GNA3_LD_t::Op");
static_assert(offsetof(GNA3_LD_t, OpStruct) == 0x008, "GNA3_LD_t::OpStruct");
static_assert(offsetof(GNA3_LD_t, AdaptHW) == 0x044, "GNA3_LD_t::AdaptHW");
static_assert(offsetof(GNA3_LD_t, IFV) == 0x130, "GNA3_LD_t::IFV");
static_assert(offsetof(GNA3_LD_t, OwnedBuffer) == 0x1a0, "GNA3_LD_t::OwnedBuffer");
