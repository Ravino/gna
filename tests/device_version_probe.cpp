// Read-only probe: enumerates GNA devices and prints the version reported by
// each driver node.  Unlike libgna_probe it never calls Gna2DeviceOpen, so it
// is safe to run while an orphaned DRM node exists (GET_PARAMETER only).
//
// Build (against the open library under test):
//   g++ -std=c++17 -O2 -I<libgna>/src/gna-api device_version_probe.cpp \
//       -L<libgna>/bin/gna-lib/LNX-RELEASE/x64 -lgna -o device_version_probe

#include "gna2-api.h"

#include <cstdio>

int main()
{
    uint32_t count = 0;
    Gna2Status status = Gna2DeviceGetCount(&count);
    std::printf("DeviceGetCount: status=%d count=%u\n", static_cast<int>(status), count);
    if (Gna2StatusSuccess != status)
    {
        return 1;
    }

    for (uint32_t i = 0; i < count; i++)
    {
        Gna2DeviceVersion version = Gna2DeviceVersionSoftwareEmulation;
        status = Gna2DeviceGetVersion(i, &version);
        std::printf("DeviceGetVersion(%u): status=%d version=0x%x\n",
            i, static_cast<int>(status), static_cast<unsigned>(version));
    }
    return 0;
}
