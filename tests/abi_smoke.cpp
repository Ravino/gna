/*
 * abi_smoke.cpp - ABI/behaviour smoke test for the GNA3 layer-descriptor API.
 * Loads a libgna built with the gnahw hardware module and checks the
 * configuration state machine, descriptor allocation and copy semantics.
 *
 * usage: abi_smoke <lib.so> [--full]
 */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>

typedef int32_t GNA3_Cfg_t;
typedef void* LD;

struct Api {
    void* handle;
    LD (*NewLD)();
    LD (*CpyLD)(const LD);
    void (*FreeLD)(LD);
    bool (*SetConfig)(GNA3_Cfg_t);
    bool (*GetConfig)(GNA3_Cfg_t*);
};

static void* mustResolve(void* h, const char* name)
{
    void* p = dlsym(h, name);
    if (!p) {
        std::fprintf(stderr, "dlsym(%s): %s\n", name, dlerror());
        std::exit(2);
    }
    return p;
}

static void reportGet(const char* tag, const Api& api)
{
    GNA3_Cfg_t cfg = (GNA3_Cfg_t)0x7eadbeef;
    const bool ok = api.GetConfig(&cfg);
    std::printf("%s ret=%d cfg=%d\n", tag, (int)ok, (int)cfg);
}

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <lib.so> [--full]\n", argv[0]);
        return 2;
    }
    const bool fullCheck = argc >= 3 && std::strcmp(argv[2], "--full") == 0;

    Api api{};
    api.handle = dlmopen(LM_ID_NEWLM, argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!api.handle) {
        std::fprintf(stderr, "dlmopen(%s): %s\n", argv[1], dlerror());
        return 2;
    }
    api.NewLD = (LD(*)())mustResolve(api.handle, "GNA3_NewLD");
    api.CpyLD = (LD(*)(const LD))mustResolve(api.handle, "GNA3_CpyLD");
    api.FreeLD = (void(*)(LD))mustResolve(api.handle, "GNA3_FreeLD");
    api.SetConfig = (bool(*)(GNA3_Cfg_t))mustResolve(api.handle, "GNA3_SetConfig");
    api.GetConfig = (bool(*)(GNA3_Cfg_t*))mustResolve(api.handle, "GNA3_GetConfig");

    /* Configuration state machine. */
    reportGet("get_initial", api);
    std::printf("set0 %d\n", (int)api.SetConfig(0));
    reportGet("get_after_set0", api);
    std::printf("set3500 %d\n", (int)api.SetConfig(3500));
    reportGet("get_after_set3500", api);
    std::printf("set3500_again %d\n", (int)api.SetConfig(3500));
    std::printf("set3501 %d\n", (int)api.SetConfig(3501));
    reportGet("get_after_set3501", api);
    std::printf("set_unknown %d\n", (int)api.SetConfig(1234));
    reportGet("get_after_unknown", api);
    std::printf("set9999 %d\n", (int)api.SetConfig(9999));
    reportGet("get_after_set9999", api);

    if (fullCheck) {
        std::printf("get_null %d\n", (int)api.GetConfig(nullptr));
    }

    /* Descriptor allocation/copy. */
    LD ld = api.NewLD();
    std::printf("newld_nonnull %d\n", (int)(ld != nullptr));
    uint8_t* p = (uint8_t*)ld;
    bool zeroed = true;
    for (unsigned i = 0; i < 0x1a8; ++i)
        zeroed = zeroed && p[i] == 0;
    std::printf("newld_zeroed %d\n", (int)zeroed);

    /* A distinguishable pattern; OwnedBuffer (0x1a0) stays NULL. */
    for (unsigned i = 0x100; i < 0x108; ++i)
        p[i] = (uint8_t)(0xa0 + i);
    LD cp = api.CpyLD(ld);
    std::printf("cpld_nonnull %d\n", (int)(cp != nullptr));
    std::printf("cpld_match %d\n", (int)(cp && std::memcmp(cp, ld, 0x1a8) == 0));
    std::printf("cpld_owned_null %d\n",
        (int)(cp && *((uint64_t*)((uint8_t*)cp + 0x1a0)) == 0));

    api.FreeLD(cp);
    api.FreeLD(ld);
    api.FreeLD(nullptr);
    std::printf("freed_all 1\n");

    /* Leave the library in its default configuration. */
    std::printf("set3500_final %d\n", (int)api.SetConfig(3500));
    return 0;
}
