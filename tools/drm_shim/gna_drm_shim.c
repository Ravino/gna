// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * gna_drm_shim.c - LD_PRELOAD bridge from the legacy GNA misc UAPI to the
 *                  upstream DRM GNA UAPI.
 *
 * Some applications still use the legacy GNA ABI (/dev/intel_gnaN, ioctl
 * magic 'C', userptr + dma_map_sg).  The DRM driver 'gna' speaks a different
 * ioctl set (GEM shmem + DMA) on /dev/dri/renderD*.
 *
 * This shim intercepts open() of /dev/intel_gnaN and redirects it to the
 * live GNA DRM render node, then translates the five legacy ioctls:
 *
 *   GNA_GET_PARAMETER -> DRM_IOCTL_GNA_GET_PARAMETER  (ids remapped;
 *                        DEVICE_ID and DEVICE_TYPE are synthesized)
 *   GNA_MAP_MEMORY    -> userspace record only (legacy does not allocate)
 *   GNA_UNMAP_MEMORY  -> drop record
 *   GNA_COMPUTE       -> per-buffer GEM + copy-in + DRM COMPUTE
 *   GNA_WAIT          -> DRM WAIT + copy-back + GEM free
 *
 * Memory translation reproduces the legacy driver's GNA virtual address
 * layout exactly (legacy/score.c gna_find_buffer):
 *
 *   page_off = offset & 0xFFF
 *   slice    = page_off + size
 *   gem_size = round_up(slice, 4096)
 *
 * The DRM driver sizes a buffer in the GNA address space as
 * round_up(size, PAGE_SIZE), so passing a buffer size of `slice` in a GEM
 * of `gem_size` produces the same concatenation the legacy driver made.
 * That keeps layer_base / descriptor offsets valid without recomputation.
 *
 * The hardware path is the modern one: the DRM driver DMA-maps GEM shmem
 * pages and programs the GNA MMU with bus addresses.
 *
 * Known limits (deliberate):
 *  - data is copied into a GEM at COMPUTE and back at WAIT (not zero-copy);
 *  - one DRM file/fd for the whole process;
 *  - GMM mode is forwarded but the DRM driver's GMM descriptor copy is
 *    broken upstream (inverted drm_gem_vmap check in src/gna_score.c);
 *    xNN mode (convolutions) is unaffected;
 *  - if WAIT times out (-EBUSY) the request and GEMs are kept so the
 *    library can retry WAIT, matching the DRM driver's lifecycle.
 *
 * Debug: GNA_DRM_SHIM_DEBUG=1
 * Node override: GNA_DRM_NODE=/dev/dri/renderDXXX
 */

#define _GNU_SOURCE

#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* UAPI definitions (copied verbatim in layout from the two headers)  */
/* ------------------------------------------------------------------ */

#define GNA_PAGE_SIZE 4096ULL
#define GNA_PAGE_MASK (GNA_PAGE_SIZE - 1)

#define GNA_MODE_XNN 1

/* legacy: legacy/include/uapi/misc/intel/gna.h */
struct gna_buffer_legacy {
	uint64_t memory_id;
	uint64_t offset;
	uint64_t size;
	uint64_t patch_count;
	uint64_t patches_ptr;
};

union gna_memory_map {
	struct {
		uint64_t address;
		uint32_t size;
		uint32_t pad;
	} in;
	struct {
		uint64_t memory_id;
	} out;
};

/* DRM: src/include/drm/gna_drm.h */
struct gna_memory_patch {
	uint64_t offset;
	uint64_t size;
	uint64_t value;
};

struct gna_buffer_drm {
	uint32_t handle;
	uint32_t pad;
	uint64_t offset;
	uint64_t size;
	uint64_t patch_count;
	uint64_t patches_ptr;
};

struct gna_drv_perf {
	uint64_t pre_processing;
	uint64_t processing;
	uint64_t hw_completed;
	uint64_t completion;
};

struct gna_hw_perf {
	uint64_t total;
	uint64_t stall;
};

/* Layout is byte-identical between the two UAPIs.  Byte 27 is pad[0] in
 * legacy and `flags` in DRM; the shim always zeroes it. */
struct gna_compute_cfg {
	uint32_t layer_base;
	uint32_t layer_count;
	uint64_t buffers_ptr;
	uint64_t buffer_count;
	uint8_t active_list_on;
	uint8_t gna_mode;
	uint8_t hw_perf_encoding;
	uint8_t flags;
	uint8_t pad[4];
};

union gna_parameter {
	struct {
		uint64_t id;
	} in;
	struct {
		uint64_t value;
	} out;
};

union gna_compute {
	struct {
		struct gna_compute_cfg config;
	} in;
	struct {
		uint64_t request_id;
	} out;
};

union gna_wait {
	struct {
		uint64_t request_id;
		uint32_t timeout;
		uint32_t pad;
	} in;
	struct {
		uint32_t hw_status;
		uint32_t pad;
		struct gna_drv_perf drv_perf;
		struct gna_hw_perf hw_perf;
	} out;
};

struct gna_mem_id {
	uint32_t handle;
	uint32_t pad;
	uint64_t vma_fake_offset;
	uint64_t size_granted;
};

union gna_gem_new {
	struct {
		uint64_t size;
	} in;
	struct gna_mem_id out;
};

struct gna_gem_free {
	uint32_t handle;
};

/* Legacy command numbers: _IOWR('C', 1..5, ...) */
#define GNA_LEGACY_GET_PARAMETER _IOWR('C', 0x01, union gna_parameter)
#define GNA_LEGACY_MAP_MEMORY	 _IOWR('C', 0x02, union gna_memory_map)
#define GNA_LEGACY_UNMAP_MEMORY	 _IOWR('C', 0x03, uint64_t)
#define GNA_LEGACY_COMPUTE	 _IOWR('C', 0x04, union gna_compute)
#define GNA_LEGACY_WAIT		 _IOWR('C', 0x05, union gna_wait)

/* DRM command numbers: DRM_IOWR(DRM_COMMAND_BASE + n, ...), base 'd',
 * DRM_COMMAND_BASE = 0x40. */
#define DRM_IOCTL_GNA_GET_PARAMETER _IOWR('d', 0x40, union gna_parameter)
#define DRM_IOCTL_GNA_GEM_NEW	    _IOWR('d', 0x41, union gna_gem_new)
#define DRM_IOCTL_GNA_GEM_FREE	    _IOWR('d', 0x42, struct gna_gem_free)
#define DRM_IOCTL_GNA_COMPUTE	    _IOWR('d', 0x43, union gna_compute)
#define DRM_IOCTL_GNA_WAIT	    _IOWR('d', 0x44, union gna_wait)

/* DRM parameter ids */
#define DRM_PARAM_RECOVERY_TIMEOUT 1
#define DRM_PARAM_DEVICE_TYPE	   2
#define DRM_PARAM_INPUT_BUFFER_S   3
#define DRM_PARAM_DDI_VERSION	   4

/* Device identity this shim presents to the legacy library.  The DRM
 * driver's own reported type is not used for request programming, so the
 * override only affects what the library decides to build. */
#define SHIM_DEVICE_ID	 0x774CU /* Arrow Lake-P GNA, PCI 8086:774c */
#define SHIM_DEVICE_TYPE 0x35U	 /* GNA 3.5 */

#define SHIM_MAX_BUFFERS (1U << 20)
#define SHIM_MAX_PATCHES (1U << 20)

/* Assert the wire layouts on x86-64.  These also pin down the sizes that
 * _IOWR() encodes into the ioctl numbers. */
_Static_assert(sizeof(struct gna_buffer_legacy) == 40, "legacy buffer");
_Static_assert(sizeof(struct gna_buffer_drm) == 40, "drm buffer");
_Static_assert(sizeof(struct gna_memory_patch) == 24, "patch");
_Static_assert(sizeof(struct gna_compute_cfg) == 32, "compute cfg");
_Static_assert(sizeof(union gna_parameter) == 8, "parameter");
_Static_assert(sizeof(union gna_memory_map) == 16, "memory map");
_Static_assert(sizeof(union gna_compute) == 32, "compute");
_Static_assert(sizeof(union gna_wait) == 56, "wait");
_Static_assert(sizeof(union gna_gem_new) == 24, "gem new");
_Static_assert(sizeof(struct gna_gem_free) == 4, "gem free");
_Static_assert(_IOC_SIZE(GNA_LEGACY_GET_PARAMETER) == 8, "legacy param size");
_Static_assert(_IOC_SIZE(GNA_LEGACY_MAP_MEMORY) == 16, "legacy map size");
_Static_assert(_IOC_SIZE(GNA_LEGACY_UNMAP_MEMORY) == 8, "legacy unmap size");
_Static_assert(_IOC_SIZE(GNA_LEGACY_COMPUTE) == 32, "legacy compute size");
_Static_assert(_IOC_SIZE(GNA_LEGACY_WAIT) == 56, "legacy wait size");
_Static_assert(_IOC_SIZE(DRM_IOCTL_GNA_GET_PARAMETER) == 8, "drm param size");
_Static_assert(_IOC_SIZE(DRM_IOCTL_GNA_GEM_NEW) == 24, "drm gem new size");
_Static_assert(_IOC_SIZE(DRM_IOCTL_GNA_GEM_FREE) == 4, "drm gem free size");
_Static_assert(_IOC_SIZE(DRM_IOCTL_GNA_COMPUTE) == 32, "drm compute size");
_Static_assert(_IOC_SIZE(DRM_IOCTL_GNA_WAIT) == 56, "drm wait size");

/* ------------------------------------------------------------------ */
/* Logging                                                            */
/* ------------------------------------------------------------------ */

#define SHIM_TAG "gna-drm-shim"

static int shim_debug(void)
{
	static int debug = -1;

	if (debug < 0) {
		const char *env = getenv("GNA_DRM_SHIM_DEBUG");

		debug = (env && *env && strcmp(env, "0") != 0);
	}
	return debug;
}

#define DBG(...)							\
	do {								\
		if (shim_debug()) {					\
			fprintf(stderr, SHIM_TAG ": " __VA_ARGS__);	\
			fputc('\n', stderr);				\
		}							\
	} while (0)

#define WARN(...)							\
	do {								\
		fprintf(stderr, SHIM_TAG ": " __VA_ARGS__);		\
		fputc('\n', stderr);					\
	} while (0)

/* ------------------------------------------------------------------ */
/* Real libc entry points                                             */
/* ------------------------------------------------------------------ */

static int (*real_open)(const char *, int, ...);
static int (*real_open64)(const char *, int, ...);
static int (*real_openat)(int, const char *, int, ...);
static int (*real_openat64)(int, const char *, int, ...);
static int (*real_ioctl)(int, unsigned long, ...);
static int (*real_close)(int);

static void resolve_symbols(void)
{
	if (!real_open)
		real_open = (int (*)(const char *, int, ...))
			dlsym(RTLD_NEXT, "open");
	if (!real_open64)
		real_open64 = (int (*)(const char *, int, ...))
			dlsym(RTLD_NEXT, "open64");
	if (!real_openat)
		real_openat = (int (*)(int, const char *, int, ...))
			dlsym(RTLD_NEXT, "openat");
	if (!real_openat64)
		real_openat64 = (int (*)(int, const char *, int, ...))
			dlsym(RTLD_NEXT, "openat64");
	if (!real_ioctl)
		real_ioctl = (int (*)(int, unsigned long, ...))
			dlsym(RTLD_NEXT, "ioctl");
	if (!real_close)
		real_close = (int (*)(int))dlsym(RTLD_NEXT, "close");
}

static int call_openat(int dirfd, const char *path, int flags, mode_t mode)
{
	if (!real_openat)
		real_openat = (int (*)(int, const char *, int, ...))
			dlsym(RTLD_NEXT, "openat");
	if (real_openat)
		return real_openat(dirfd, path, flags, mode);
	return (int)syscall(SYS_openat, dirfd, path, flags, mode);
}

static int call_open(const char *path, int flags, mode_t mode)
{
	if (!real_open)
		real_open = (int (*)(const char *, int, ...))
			dlsym(RTLD_NEXT, "open");
	if (real_open)
		return real_open(path, flags, mode);
	return call_openat(AT_FDCWD, path, flags, mode);
}

static int call_ioctl(int fd, unsigned long request, void *arg)
{
	if (!real_ioctl)
		real_ioctl = (int (*)(int, unsigned long, ...))
			dlsym(RTLD_NEXT, "ioctl");
	if (real_ioctl)
		return real_ioctl(fd, request, arg);
	return (int)syscall(SYS_ioctl, fd, request, arg);
}

static int call_close(int fd)
{
	if (!real_close)
		real_close = (int (*)(int))dlsym(RTLD_NEXT, "close");
	if (real_close)
		return real_close(fd);
	return (int)syscall(SYS_close, fd);
}

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */

/* Recursive: discovery may traverse paths that call our own open/close
 * interposers (opendir/closedir). */
static pthread_mutex_t g_lock = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;

static int g_drm_fd = -1;

static int *g_legacy_fds;
static size_t g_legacy_fd_count;
static size_t g_legacy_fd_cap;

static uint64_t g_next_mem_id = 1;

struct mem_entry {
	uint64_t id;
	uint8_t *base;
	uint64_t size;
	struct mem_entry *next;
};

static struct mem_entry *g_mem_list;

struct req_buffer {
	uint64_t mem_id;
	uint8_t *dst;
	size_t copy_len;
	void *map;
	size_t map_len;
	uint32_t handle;
	bool handle_valid;
	struct gna_memory_patch *patches;
};

struct req_entry {
	uint64_t id;
	size_t count;
	struct req_buffer *bufs;
	struct req_entry *next;
};

static struct req_entry *g_req_list;

/* Caller holds g_lock. */
static bool fd_is_legacy(int fd)
{
	size_t i;

	for (i = 0; i < g_legacy_fd_count; i++) {
		if (g_legacy_fds[i] == fd)
			return true;
	}
	return false;
}

static int fd_track(int fd)
{
	if (g_legacy_fd_count == g_legacy_fd_cap) {
		size_t cap = g_legacy_fd_cap ? g_legacy_fd_cap * 2 : 8;
		int *fds = realloc(g_legacy_fds, cap * sizeof(*fds));

		if (!fds)
			return -1;
		g_legacy_fds = fds;
		g_legacy_fd_cap = cap;
	}
	g_legacy_fds[g_legacy_fd_count++] = fd;
	return 0;
}

static void fd_untrack(int fd)
{
	size_t i;

	for (i = 0; i < g_legacy_fd_count; i++) {
		if (g_legacy_fds[i] == fd) {
			g_legacy_fds[i] = g_legacy_fds[--g_legacy_fd_count];
			return;
		}
	}
}

/* Caller holds g_lock. */
static struct mem_entry *mem_find(uint64_t id)
{
	struct mem_entry *m;

	for (m = g_mem_list; m; m = m->next) {
		if (m->id == id)
			return m;
	}
	return NULL;
}

/* Caller holds g_lock. */
static bool mem_exists(uint64_t id)
{
	return mem_find(id) != NULL;
}

/* Caller holds g_lock. */
static void req_push(struct req_entry *r)
{
	r->next = g_req_list;
	g_req_list = r;
}

/* Caller holds g_lock. */
static struct req_entry *req_remove(uint64_t id)
{
	struct req_entry **pp, *r;

	for (pp = &g_req_list; (r = *pp); pp = &r->next) {
		if (r->id == id) {
			*pp = r->next;
			r->next = NULL;
			return r;
		}
	}
	return NULL;
}

/* ------------------------------------------------------------------ */
/* DRM node discovery                                                 */
/* ------------------------------------------------------------------ */

static int drm_ioctl(unsigned long request, void *arg)
{
	if (g_drm_fd < 0) {
		errno = ENODEV;
		return -1;
	}
	return call_ioctl(g_drm_fd, request, arg);
}

/*
 * Two independent gates, both required:
 *  - sysfs: the render node's PCI device must currently be bound to the
 *    'gna' driver.  A leftover node whose PCI device was rebound to
 *    intel_gna would otherwise still answer DRM ioctls from the stale
 *    drm_device and we would drive hardware the other driver owns.
 *  - ioctl: the node must accept DRM_IOCTL_GNA_GET_PARAMETER.  This is the
 *    reverse case: after rebinding to 'gna', old render nodes can remain
 *    and their device/driver symlink now also says 'gna', while the node
 *    itself is unregistered and must not be used.
 */
static bool node_driver_is_gna(const char *path)
{
	char link[256];
	char target[512];
	const char *name = strrchr(path, '/');
	const char *base;
	ssize_t len;

	name = name ? name + 1 : path;
	snprintf(link, sizeof(link), "/sys/class/drm/%s/device/driver", name);

	len = readlink(link, target, sizeof(target) - 1);
	if (len < 0)
		return false;
	target[len] = '\0';

	base = strrchr(target, '/');
	base = base ? base + 1 : target;
	return strcmp(base, "gna") == 0;
}

static int try_render_node(const char *path)
{
	union gna_parameter param;
	int fd;

	if (!node_driver_is_gna(path)) {
		DBG("node %s rejected: PCI device is not bound to 'gna'", path);
		errno = ENODEV;
		return -1;
	}

	fd = call_open(path, O_RDWR | O_CLOEXEC, 0);
	if (fd < 0)
		return -1;

	memset(&param, 0, sizeof(param));
	param.in.id = DRM_PARAM_INPUT_BUFFER_S;
	if (call_ioctl(fd, DRM_IOCTL_GNA_GET_PARAMETER, &param) != 0) {
		DBG("node %s rejected: GET_PARAMETER failed: %s",
		    path, strerror(errno));
		call_close(fd);
		return -1;
	}

	if (param.out.value == 0 || param.out.value > 4096) {
		DBG("node %s rejected: implausible input buffer size %" PRIu64,
		    path, param.out.value);
		call_close(fd);
		return -1;
	}

	DBG("using DRM node %s (input buffer size %" PRIu64 " KB)",
	    path, param.out.value);
	return fd;
}

static int discover_drm_node(void)
{
	const char *override = getenv("GNA_DRM_NODE");
	DIR *dir;
	struct dirent *de;
	int numbers[64];
	size_t count = 0;
	size_t i, j;
	int fd;

	if (override && *override) {
		fd = try_render_node(override);
		if (fd < 0) {
			WARN("GNA_DRM_NODE=%s is not a usable GNA DRM node: %s",
			     override, strerror(errno));
			errno = ENODEV;
		}
		return fd;
	}

	dir = opendir("/dev/dri");
	if (!dir) {
		WARN("cannot open /dev/dri: %s", strerror(errno));
		return -1;
	}

	while ((de = readdir(dir)) != NULL && count < 64) {
		char *end;
		long value;

		if (strncmp(de->d_name, "renderD", 7) != 0)
			continue;
		value = strtol(de->d_name + 7, &end, 10);
		if (*end != '\0' || value < 0 || value > 999)
			continue;
		numbers[count++] = (int)value;
	}
	closedir(dir);

	/*
	 * Numeric sort, descending: prefer the most recently registered DRM
	 * instance.  The gna driver (DKMS v5-1) has no pci_driver.remove, so
	 * unbinding it leaves a registered-but-dead drm_device behind: its
	 * GET_PARAMETER still answers from cached memory, but its MMIO mapping
	 * and IRQ were released.  A re-bind creates a new instance with a
	 * higher minor while the orphan keeps the lower one.  Choosing the
	 * stale node would turn the first COMPUTE into an MMIO fault.
	 */
	for (i = 1; i < count; i++) {
		int value = numbers[i];

		for (j = i; j > 0 && numbers[j - 1] < value; j--)
			numbers[j] = numbers[j - 1];
		numbers[j] = value;
	}

	for (i = 0; i < count; i++) {
		char path[64];

		snprintf(path, sizeof(path), "/dev/dri/renderD%d", numbers[i]);
		fd = try_render_node(path);
		if (fd >= 0)
			return fd;
	}

	WARN("no usable GNA DRM render node found; is the 'gna' driver bound?");
	errno = ENODEV;
	return -1;
}

/* ------------------------------------------------------------------ */
/* Legacy -> DRM ioctl translation                                    */
/* ------------------------------------------------------------------ */

static int handle_get_parameter(void *arg)
{
	union gna_parameter *param = arg;
	union gna_parameter drm_param;
	uint64_t id;
	int ret;

	if (!param) {
		errno = EFAULT;
		return -1;
	}

	id = param->in.id;
	switch (id) {
	case 1: /* GNA_PARAM_DEVICE_ID: not present in the DRM UAPI */
		param->out.value = SHIM_DEVICE_ID;
		DBG("GET_PARAMETER device id -> 0x%" PRIx64, param->out.value);
		return 0;
	case 2: /* GNA_PARAM_RECOVERY_TIMEOUT */
		id = DRM_PARAM_RECOVERY_TIMEOUT;
		break;
	case 3: /* GNA_PARAM_DEVICE_TYPE: driver reports 0x30 for ARL */
		param->out.value = SHIM_DEVICE_TYPE;
		DBG("GET_PARAMETER device type -> 0x%" PRIx64, param->out.value);
		return 0;
	case 4: /* GNA_PARAM_INPUT_BUFFER_S */
		id = DRM_PARAM_INPUT_BUFFER_S;
		break;
	case 5: /* GNA_PARAM_DDI_VERSION (legacy port's extra parameter) */
		id = DRM_PARAM_DDI_VERSION;
		break;
	default:
		errno = EINVAL;
		return -1;
	}

	pthread_mutex_lock(&g_lock);
	memset(&drm_param, 0, sizeof(drm_param));
	drm_param.in.id = id;
	ret = drm_ioctl(DRM_IOCTL_GNA_GET_PARAMETER, &drm_param);
	pthread_mutex_unlock(&g_lock);
	if (ret == 0) {
		param->out.value = drm_param.out.value;
		DBG("GET_PARAMETER legacy id %" PRIu64 " -> DRM id %" PRIu64
		    " = %" PRIu64, param->in.id, id, param->out.value);
	}
	return ret;
}

static int handle_map_memory(void *arg)
{
	union gna_memory_map *map = arg;
	struct mem_entry *entry;
	uint64_t address, size;

	if (!map) {
		errno = EFAULT;
		return -1;
	}

	address = map->in.address;
	size = map->in.size;

	/* Mirror the legacy driver's map-time validation. */
	if (!address || !size || (address & GNA_PAGE_MASK) ||
	    address > UINTPTR_MAX || address + size < address) {
		errno = EINVAL;
		return -1;
	}

	entry = malloc(sizeof(*entry));
	if (!entry) {
		errno = ENOMEM;
		return -1;
	}
	entry->base = (uint8_t *)(uintptr_t)address;
	entry->size = size;

	pthread_mutex_lock(&g_lock);
	entry->id = g_next_mem_id++;
	entry->next = g_mem_list;
	g_mem_list = entry;
	pthread_mutex_unlock(&g_lock);

	map->out.memory_id = entry->id;
	DBG("MAP_MEMORY addr=%p size=%" PRIu64 " -> id=%" PRIu64,
	    (void *)entry->base, size, entry->id);
	return 0;
}

static int handle_unmap_memory(uint64_t id)
{
	struct mem_entry **pp, *entry;

	pthread_mutex_lock(&g_lock);
	for (pp = &g_mem_list; (entry = *pp); pp = &entry->next) {
		if (entry->id == id) {
			*pp = entry->next;
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);

	if (!entry) {
		errno = EINVAL;
		return -1;
	}
	DBG("UNMAP_MEMORY id=%" PRIu64, id);
	free(entry);
	return 0;
}

/* Free everything a request still owns.  Called with no lock held. */
static void release_request(struct req_entry *req)
{
	size_t i;

	pthread_mutex_lock(&g_lock);
	for (i = 0; i < req->count; i++) {
		struct req_buffer *buf = &req->bufs[i];

		/* If the library unmapped the range while the request was in
		 * flight, its user memory is gone; skip the copy-back. */
		if (buf->map && buf->dst && mem_exists(buf->mem_id))
			memcpy(buf->dst, buf->map, buf->copy_len);
	}
	pthread_mutex_unlock(&g_lock);

	for (i = 0; i < req->count; i++) {
		struct req_buffer *buf = &req->bufs[i];

		free(buf->patches);
		buf->patches = NULL;
		if (buf->map && buf->map != MAP_FAILED) {
			munmap(buf->map, buf->map_len);
			buf->map = NULL;
		}
		if (buf->handle_valid) {
			struct gna_gem_free free_args = { buf->handle };

			call_ioctl(g_drm_fd, DRM_IOCTL_GNA_GEM_FREE,
				   &free_args);
			buf->handle_valid = false;
		}
	}

	free(req->bufs);
	free(req);
}

/* Release the GEMs of a COMPUTE that never reached the kernel. */
static void abort_compute(struct req_buffer *bufs, size_t count)
{
	size_t i;

	for (i = 0; i < count; i++) {
		struct req_buffer *buf = &bufs[i];

		free(buf->patches);
		buf->patches = NULL;
		if (buf->map && buf->map != MAP_FAILED) {
			munmap(buf->map, buf->map_len);
			buf->map = NULL;
		}
		if (buf->handle_valid) {
			struct gna_gem_free free_args = { buf->handle };

			call_ioctl(g_drm_fd, DRM_IOCTL_GNA_GEM_FREE,
				   &free_args);
			buf->handle_valid = false;
		}
	}
}

static int handle_compute(void *arg)
{
	union gna_compute *compute = arg;
	struct gna_compute_cfg cfg;
	struct gna_buffer_drm *drm_bufs = NULL;
	const struct gna_buffer_legacy *legacy_bufs;
	struct req_buffer *bufs = NULL;
	struct req_entry *req = NULL;
	union gna_compute drm_compute;
	uint64_t buffer_count;
	size_t array_size;
	size_t i;
	int saved_errno = EINVAL;
	int ret = -1;

	if (!compute) {
		errno = EFAULT;
		return -1;
	}

	cfg = compute->in.config;
	buffer_count = cfg.buffer_count;

	if (!buffer_count || buffer_count > SHIM_MAX_BUFFERS ||
	    !cfg.buffers_ptr) {
		errno = EINVAL;
		return -1;
	}

	if (buffer_count > (SIZE_MAX - 8) / sizeof(*drm_bufs)) {
		errno = EINVAL;
		return -1;
	}

	/*
	 * The DRM kernel copies sizeof(struct gna_buffer_with_object) = 48
	 * bytes from each 40-byte array element (gna_request.c), i.e. it
	 * reads 8 bytes past the last element.  Keep that readable and zero.
	 */
	array_size = (size_t)buffer_count * sizeof(*drm_bufs) + 8;
	drm_bufs = malloc(array_size);
	bufs = calloc((size_t)buffer_count, sizeof(*bufs));
	req = calloc(1, sizeof(*req));
	if (!drm_bufs || !bufs || !req) {
		saved_errno = ENOMEM;
		goto out;
	}
	memset(drm_bufs, 0, array_size);

	legacy_bufs = (const struct gna_buffer_legacy *)(uintptr_t)
		cfg.buffers_ptr;

	pthread_mutex_lock(&g_lock);
	for (i = 0; i < buffer_count; i++) {
		const struct gna_buffer_legacy *lb = &legacy_bufs[i];
		struct req_buffer *buf = &bufs[i];
		struct mem_entry *mem;
		union gna_gem_new gem_new;
		uint64_t offset = lb->offset;
		uint64_t size = lb->size;
		uint64_t page_off = offset & GNA_PAGE_MASK;
		uint64_t slice, gem_size, base, avail, want;
		void *map;

		mem = mem_find(lb->memory_id);
		if (!mem) {
			DBG("COMPUTE: unknown memory id %" PRIu64,
			    lb->memory_id);
			saved_errno = EINVAL;
			goto fail_locked;
		}

		/* Same range check the legacy driver applies. */
		if (!size || offset > mem->size || size > mem->size - offset) {
			DBG("COMPUTE: buffer %zu out of range "
			    "(off=%" PRIu64 " size=%" PRIu64
			    " mem=%" PRIu64 ")",
			    i, offset, size, mem->size);
			saved_errno = EINVAL;
			goto fail_locked;
		}

		if (page_off && !shim_debug())
			WARN("legacy buffer offset 0x%" PRIx64
			     " is not page aligned; legacy driver is "
			     "known to be inconsistent here", offset);

		slice = page_off + size;
		if (slice < page_off ||
		    slice > UINT64_MAX - GNA_PAGE_MASK ||
		    slice > SIZE_MAX) {
			saved_errno = EINVAL;
			goto fail_locked;
		}
		gem_size = (slice + GNA_PAGE_MASK) & ~GNA_PAGE_MASK;

		memset(&gem_new, 0, sizeof(gem_new));
		gem_new.in.size = gem_size;
		if (drm_ioctl(DRM_IOCTL_GNA_GEM_NEW, &gem_new) != 0) {
			saved_errno = errno;
			DBG("COMPUTE: GEM_NEW(%" PRIu64 ") failed: %s",
			    gem_size, strerror(saved_errno));
			goto fail_locked;
		}
		buf->handle = gem_new.out.handle;
		buf->handle_valid = true;

		if (gem_new.out.size_granted < gem_size) {
			saved_errno = EINVAL;
			goto fail_locked;
		}

		map = mmap(NULL, (size_t)gem_new.out.size_granted,
			   PROT_READ | PROT_WRITE, MAP_SHARED, g_drm_fd,
			   (off_t)gem_new.out.vma_fake_offset);
		if (map == MAP_FAILED) {
			saved_errno = errno;
			DBG("COMPUTE: mmap of GEM failed: %s",
			    strerror(saved_errno));
			goto fail_locked;
		}
		buf->map = map;
		buf->map_len = (size_t)gem_new.out.size_granted;

		/*
		 * Legacy driver pins from user_address + round_down(offset)
		 * and exposes round_up(page_off + size) bytes; the data at
		 * GNA VA 0 is therefore mem->base + round_down(offset).
		 */
		base = offset & ~GNA_PAGE_MASK;
		avail = mem->size - base;
		want = slice <= avail ? slice : avail;
		memcpy(map, mem->base + base, (size_t)want);
		if ((size_t)want < buf->map_len)
			memset((uint8_t *)map + want, 0,
			       buf->map_len - (size_t)want);

		buf->mem_id = lb->memory_id;
		buf->dst = mem->base + base;
		buf->copy_len = (size_t)want;

		if (lb->patch_count) {
			struct gna_memory_patch *patches;
			size_t patch_bytes;
			size_t j;

			if (!lb->patches_ptr ||
			    lb->patch_count > SHIM_MAX_PATCHES ||
			    lb->patch_count >
				    SIZE_MAX / sizeof(*patches)) {
				saved_errno = EINVAL;
				goto fail_locked;
			}
			patch_bytes = (size_t)lb->patch_count *
				      sizeof(*patches);
			patches = malloc(patch_bytes);
			if (!patches) {
				saved_errno = ENOMEM;
				goto fail_locked;
			}
			memcpy(patches,
			       (const void *)(uintptr_t)lb->patches_ptr,
			       patch_bytes);
			/*
			 * Legacy writes at vaddr + buffer.offset + patch.offset,
			 * where vaddr starts at round_down(offset).  In DRM
			 * coordinates that is page_off + patch.offset.
			 */
			for (j = 0; j < lb->patch_count; j++) {
				if (patches[j].offset >
				    UINT64_MAX - page_off) {
					free(patches);
					saved_errno = EINVAL;
					goto fail_locked;
				}
				patches[j].offset += page_off;
			}
			buf->patches = patches;
			drm_bufs[i].patch_count = lb->patch_count;
			drm_bufs[i].patches_ptr =
				(uint64_t)(uintptr_t)patches;
		}

		drm_bufs[i].handle = gem_new.out.handle;
		drm_bufs[i].offset = 0; /* the DRM driver requires zero */
		drm_bufs[i].size = slice;
	}

	memset(&drm_compute, 0, sizeof(drm_compute));
	drm_compute.in.config.layer_base = cfg.layer_base;
	drm_compute.in.config.layer_count = cfg.layer_count;
	drm_compute.in.config.buffers_ptr = (uint64_t)(uintptr_t)drm_bufs;
	drm_compute.in.config.buffer_count = buffer_count;
	drm_compute.in.config.active_list_on = cfg.active_list_on;
	drm_compute.in.config.gna_mode = cfg.gna_mode;
	drm_compute.in.config.hw_perf_encoding = cfg.hw_perf_encoding;
	drm_compute.in.config.flags = 0; /* legacy byte 27 is padding */

	if (cfg.gna_mode != GNA_MODE_XNN) {
		static bool warned_gmm;

		if (!warned_gmm) {
			warned_gmm = true;
			WARN("GNA mode %u (GMM) requested: the DRM driver's "
			     "GMM descriptor path is broken upstream; "
			     "xNN/convolutions are not affected",
			     cfg.gna_mode);
		}
	}

	DBG("COMPUTE: %" PRIu64 " buffers, layer_base=%u layer_count=%u "
	    "mode=%u active_list=%u", buffer_count, cfg.layer_base,
	    cfg.layer_count, cfg.gna_mode, cfg.active_list_on);

	if (drm_ioctl(DRM_IOCTL_GNA_COMPUTE, &drm_compute) != 0) {
		saved_errno = errno;
		DBG("COMPUTE ioctl failed: %s", strerror(saved_errno));
		goto fail_locked;
	}

	pthread_mutex_unlock(&g_lock);

	req->id = drm_compute.out.request_id;
	req->bufs = bufs;
	req->count = (size_t)buffer_count;

	/* Patches were copied into kernel memory by the COMPUTE ioctl. */
	for (i = 0; i < req->count; i++) {
		free(bufs[i].patches);
		bufs[i].patches = NULL;
	}
	free(drm_bufs);
	drm_bufs = NULL;

	pthread_mutex_lock(&g_lock);
	req_push(req);
	pthread_mutex_unlock(&g_lock);
	req = NULL;

	compute->out.request_id = drm_compute.out.request_id;
	DBG("COMPUTE submitted: request_id=%" PRIu64,
	    compute->out.request_id);
	return 0;

fail_locked:
	pthread_mutex_unlock(&g_lock);
out:
	if (bufs)
		abort_compute(bufs, (size_t)buffer_count);
	free(drm_bufs);
	free(bufs);
	free(req);
	errno = saved_errno;
	return ret;
}

static int handle_wait(void *arg)
{
	union gna_wait *wait = arg;
	union gna_wait drm_wait;
	struct req_entry *req;
	uint64_t request_id;
	int ret;
	int saved_errno;

	if (!wait) {
		errno = EFAULT;
		return -1;
	}

	request_id = wait->in.request_id;

	pthread_mutex_lock(&g_lock);
	req = req_remove(request_id);
	pthread_mutex_unlock(&g_lock);
	if (!req) {
		DBG("WAIT: unknown request id %" PRIu64, request_id);
		errno = EINVAL;
		return -1;
	}

	memset(&drm_wait, 0, sizeof(drm_wait));
	drm_wait.in.request_id = request_id;
	drm_wait.in.timeout = wait->in.timeout;

	ret = drm_ioctl(DRM_IOCTL_GNA_WAIT, &drm_wait);
	saved_errno = errno;

	if (ret != 0 && saved_errno == EBUSY) {
		/*
		 * Timeout / interrupted wait.  The DRM driver keeps the
		 * request alive; keep the GEMs so the library can retry.
		 */
		pthread_mutex_lock(&g_lock);
		req_push(req);
		pthread_mutex_unlock(&g_lock);
		DBG("WAIT: request %" PRIu64 " still running (-EBUSY)",
		    request_id);
		errno = saved_errno;
		return -1;
	}

	/*
	 * The legacy driver copies the wait union out whenever the wait
	 * itself completed, even if the request status is an error.  For
	 * EINVAL (request not found) it leaves the user buffer untouched.
	 */
	if (ret == 0 || saved_errno != EINVAL)
		memcpy(&wait->out, &drm_wait.out, sizeof(drm_wait.out));

	DBG("WAIT: request %" PRIu64 " ret=%d errno=%d hw_status=0x%x",
	    request_id, ret, ret ? saved_errno : 0, drm_wait.out.hw_status);

	release_request(req);
	errno = saved_errno;
	return ret;
}

static int handle_legacy_ioctl(unsigned long request, void *arg)
{
	unsigned int number = _IOC_NR(request);

	switch (number) {
	case 1:
		if (_IOC_SIZE(request) !=
		    _IOC_SIZE(GNA_LEGACY_GET_PARAMETER))
			break;
		return handle_get_parameter(arg);
	case 2:
		if (_IOC_SIZE(request) != _IOC_SIZE(GNA_LEGACY_MAP_MEMORY))
			break;
		return handle_map_memory(arg);
	case 3:
		if (_IOC_SIZE(request) != _IOC_SIZE(GNA_LEGACY_UNMAP_MEMORY))
			break;
		/* Legacy passes the memory id by value, not by pointer. */
		return handle_unmap_memory((uint64_t)(uintptr_t)arg);
	case 4:
		if (_IOC_SIZE(request) != _IOC_SIZE(GNA_LEGACY_COMPUTE))
			break;
		return handle_compute(arg);
	case 5:
		if (_IOC_SIZE(request) != _IOC_SIZE(GNA_LEGACY_WAIT))
			break;
		return handle_wait(arg);
	default:
		break;
	}

	errno = ENOTTY;
	return -1;
}

/* ------------------------------------------------------------------ */
/* fd handling                                                        */
/* ------------------------------------------------------------------ */

static int is_legacy_gna_path(const char *path)
{
	static const char prefix[] = "/dev/intel_gna";
	const char *p;

	if (!path)
		return 0;
	if (strncmp(path, prefix, sizeof(prefix) - 1) != 0)
		return 0;
	p = path + sizeof(prefix) - 1;
	if (*p == '\0')
		return 0;
	for (; *p; p++) {
		if (*p < '0' || *p > '9')
			return 0;
	}
	return 1;
}

static int open_legacy_gna(void)
{
	int fd;

	pthread_mutex_lock(&g_lock);
	if (g_drm_fd < 0)
		g_drm_fd = discover_drm_node();
	if (g_drm_fd < 0) {
		pthread_mutex_unlock(&g_lock);
		return -1;
	}

	/* A dup keeps each legacy open independent (the library closes the
	 * devices it does not select) while sharing the DRM file, so GEM
	 * handles and request ownership stay on one drm_file. */
	fd = dup(g_drm_fd);
	if (fd < 0) {
		pthread_mutex_unlock(&g_lock);
		return -1;
	}
	(void)fcntl(fd, F_SETFD, FD_CLOEXEC);

	if (fd_track(fd) != 0) {
		int saved = errno;

		call_close(fd);
		pthread_mutex_unlock(&g_lock);
		errno = saved;
		return -1;
	}
	pthread_mutex_unlock(&g_lock);

	DBG("open /dev/intel_gna* -> DRM fd %d (dup of %d)", fd, g_drm_fd);
	return fd;
}

/* ------------------------------------------------------------------ */
/* Interposers                                                        */
/* ------------------------------------------------------------------ */

int open(const char *path, int flags, ...)
{
	mode_t mode = 0;
	va_list ap;

	va_start(ap, flags);
	if (flags & O_CREAT)
		mode = va_arg(ap, mode_t);
#ifdef O_TMPFILE
	else if ((flags & O_TMPFILE) == O_TMPFILE)
		mode = va_arg(ap, mode_t);
#endif
	va_end(ap);

	resolve_symbols();
	if (is_legacy_gna_path(path))
		return open_legacy_gna();
	return call_open(path, flags, mode);
}

int open64(const char *path, int flags, ...)
{
	mode_t mode = 0;
	va_list ap;

	va_start(ap, flags);
	if (flags & O_CREAT)
		mode = va_arg(ap, mode_t);
#ifdef O_TMPFILE
	else if ((flags & O_TMPFILE) == O_TMPFILE)
		mode = va_arg(ap, mode_t);
#endif
	va_end(ap);

	resolve_symbols();
	if (is_legacy_gna_path(path))
		return open_legacy_gna();
	if (real_open64)
		return real_open64(path, flags, mode);
	return call_open(path, flags, mode);
}

int openat(int dirfd, const char *path, int flags, ...)
{
	mode_t mode = 0;
	va_list ap;

	va_start(ap, flags);
	if (flags & O_CREAT)
		mode = va_arg(ap, mode_t);
#ifdef O_TMPFILE
	else if ((flags & O_TMPFILE) == O_TMPFILE)
		mode = va_arg(ap, mode_t);
#endif
	va_end(ap);

	resolve_symbols();
	if (is_legacy_gna_path(path))
		return open_legacy_gna();
	return call_openat(dirfd, path, flags, mode);
}

int openat64(int dirfd, const char *path, int flags, ...)
{
	mode_t mode = 0;
	va_list ap;

	va_start(ap, flags);
	if (flags & O_CREAT)
		mode = va_arg(ap, mode_t);
#ifdef O_TMPFILE
	else if ((flags & O_TMPFILE) == O_TMPFILE)
		mode = va_arg(ap, mode_t);
#endif
	va_end(ap);

	resolve_symbols();
	if (is_legacy_gna_path(path))
		return open_legacy_gna();
	if (real_openat64)
		return real_openat64(dirfd, path, flags, mode);
	return call_openat(dirfd, path, flags, mode);
}

int close(int fd)
{
	int legacy;

	resolve_symbols();

	pthread_mutex_lock(&g_lock);
	legacy = fd_is_legacy(fd);
	if (legacy)
		fd_untrack(fd);
	pthread_mutex_unlock(&g_lock);

	(void)legacy;
	return call_close(fd);
}

int ioctl(int fd, unsigned long request, ...)
{
	va_list ap;
	void *arg;
	int legacy;

	va_start(ap, request);
	arg = va_arg(ap, void *);
	va_end(ap);

	resolve_symbols();

	pthread_mutex_lock(&g_lock);
	legacy = fd_is_legacy(fd);
	pthread_mutex_unlock(&g_lock);

	if (legacy && _IOC_TYPE(request) == 'C')
		return handle_legacy_ioctl(request, arg);

	return call_ioctl(fd, request, arg);
}
