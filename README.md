**English** | [Русский](README.ru.md)

# GNA: open libgna and DRM driver for the Gaussian & Neural Accelerator

Run the Gaussian & Neural Accelerator (GNA) on Linux through a modern DRM driver:
GEM buffers, `dma_map_sg`, IOMMU plus the GNA MMU. The project adds support for
GNA 3.5 (Arrow Lake / Meteor Lake) and a hardware module, `gnahw`, that computes the
microarchitecture parameters of layer descriptors locally, with no external runtime.

Tested on Debian 13, Linux `7.3.4+deb13-amd64`, Intel Arrow Lake (PCI `8086:774c`, GNA 3.5).
It is a tested configuration, not a hard requirement.

## Contents

- `driver/` - the DRM driver `gna` (GEM, DMA, IOMMU) and DKMS configuration;
- `libgna/` - open libgna (LGPL-2.1-or-later) with GNA 3.5 support;
- `libgna/build/hw_module/` - the `gnahw` module: layer microarchitecture parameters;
- `tests/` - probe programs for every supported layer and a post-reboot check of the stack;
- `tools/` - `query_params` and `drm_shim` for the old misc interface;
- `doc/USER_GUIDE.md` (English), `doc/USER_GUIDE.ru.md` (Russian) - user guide: build, Gna2 API, data layouts, diagnostics.

## Supported on hardware

- 2D convolutions, int16 and int8;
- 1D convolutions;
- GMM scoring (flat and interleaved layouts);
- FullyConnectedAffine;
- Recurrent with feedback and delay;
- access through `/dev/dri/renderD*` with GEM buffers and DMA.

## Build

### libgna

```
cd libgna
cmake -S . -B build \
      -DCMAKE_BUILD_TYPE=LNX_RELEASE \
      -DGNA_BUILD_WITH_HW_MODULE_ENABLED=ON \
      -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build build -j"$(nproc)"
sudo cmake --install build
sudo /sbin/ldconfig
```

### Driver

With DKMS (recommended):

```
cd driver
sudo mkdir -p /usr/src/gna-v5-1
sudo cp -r . /usr/src/gna-v5-1/
sudo dkms install gna/v5-1
```

Or a one-off build without installing:

```
cd driver
make
```

Sign `gna.ko` with your distribution's module key and install it with the usual tools
(DKMS does this itself). With Secure Boot enabled an unsigned module will not load.

### Tests

```
cd tests && make
cd ../tools && make
```

## Check

```
sudo ./tests/after_reboot_check.sh
```

The script only reads parameters and runs convolutions; it neither loads nor unloads
modules. The expected device type is `0x35` and the number of mismatches must be 0 for
every shape.

## Example use

[gna-poconetlike](https://github.com/Ravino/gna-poconetlike) - real-time microphone noise
suppression for PipeWire on this stack.

## Licenses

- `libgna/` - LGPL-2.1-or-later (`libgna/LICENSE`);
- `driver/` - GPL-2.0 (`driver/include/drm/gna_drm.h` - GPL-2.0 WITH Linux-syscall-note);
- `tests/`, `tools/`, `doc/` - LGPL-2.1-or-later.
