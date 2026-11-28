/**
 @copyright Copyright (C) 2019-2022 Intel Corporation
 SPDX-License-Identifier: LGPL-2.1-or-later
*/

#ifndef __GNA2_CAPABILITY_IMPL_H
#define __GNA2_CAPABILITY_IMPL_H

#include "gna2-capability-api.h"

namespace GNA
{

/**
 Generation of device that is used by default by GNA Library in software mode,
 when no hardware device is available.

 @see
 Gna2DeviceVersion.

 @note
 Usually it will be the latest existing GNA generation (excluding embedded)
 on the time of publishing the library, value may change with new release.

 GNA 3.5 hardware reuses generation 3.1 limits.  Using 3.1 here too keeps the
 software fallback validator consistent with the hardware one: generation 3.0
 rejects e.g. int16 input with int8 filter weights, which GNA 3.5 hardware
 (and the software scorer) supports.
 */
#define GNA2_DEFAULT_DEVICE_GENERATION Gna2DeviceGeneration3_1

Gna2DeviceGeneration const DefaultDeviceGeneration = GNA2_DEFAULT_DEVICE_GENERATION;

}

#endif // __GNA2_CAPABILITY_IMPL_H
