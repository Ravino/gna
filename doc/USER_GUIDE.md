**English** | [Русский](USER_GUIDE.ru.md)

# GNA 3.5: open libgna - user guide

Date: 2026-11-28. Tested on Intel Arrow Lake (`8086:774c`, GNA 3.5),
Debian 13, kernel `7.3.4+deb13-amd64`.

A short practical guide: how to build and install the open libgna with GNA 3.5
support, how to check the stack, and how to write models for the Gna2 API.

## 1. What you get

The open library (LGPL-2.1+) with the `gnahw` hardware module runs these on GNA 3.5:

- 2D convolutions, int16 and int8, on hardware (bit-exact against a naive reference);
- GMM scoring (flat and interleaved layouts);
- FullyConnectedAffine;
- Recurrent (with feedback and delay);
- access through the modern DRM driver `gna`: GEM buffers, `dma_map_sg`,
  IOMMU + GNA MMU, the `/dev/dri/renderD*` node.

No external runtime library is needed to build or run: `gnahw` is statically linked
into libgna. The driver must report device type 0x35 (the patch for Arrow Lake /
Meteor Lake is in `driver/gna_device.c`, DKMS `gna/v5-1`; with a stock driver ARL is
reported as 0x30 and the 3.5 hardware path is not enabled).

## 2. Build and install

Dependencies: cmake, g++ (C++17), pthread.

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

Headers go to `/usr/local/include/gna3` (`/usr/local/include/gna` is kept in sync),
the library is `/usr/local/lib/libgna.so.3.0.0.0`, the cmake config is `gna3`.

## 3. Quick check of the stack

Build the tests first:

```
cd tests && make
```

```
# device type and driver parameters (-1 = auto, the driver reports 0x35 itself)
cat /sys/module/gna/parameters/device_type_override
./tools/query_params /dev/dri/renderD128

# version through the library (0x35 expected)
./tests/device_version_probe

# full post-reboot run: five convolution shapes, int8, dmesg
./tests/after_reboot_check.sh

# individual layers
./tests/conv_test 16 16 16 8 hw
./tests/conv1d_test 32 4 8 hw
./tests/affine_probe 64 16 4
./tests/gmm_probe 16 4 32
./tests/recurrent_probe 8 32 4 2
```

## 4. A model with the Gna2 API

The application does not change: it is ordinary Gna2 code. General skeleton:

```c
#include <gna2-api.h>

uint32_t count = 0;
Gna2DeviceGetCount(&count);
Gna2DeviceVersion version = Gna2DeviceVersionSoftwareEmulation;
Gna2DeviceGetVersion(0, &version);        /* 0x35 */
Gna2DeviceOpen(0);

uint32_t memSize = 0;
void* mem = NULL;
Gna2MemoryAlloc(needBytes, &memSize, &mem);   /* ALL operand memory comes from here */

/* fill the buffers in mem, build Gna2Tensor and Gna2Operation */
Gna2Model model = { operationCount, operations };
uint32_t modelId = 0;
Gna2ModelCreate(0, &model, &modelId);

uint32_t cfg = 0;
Gna2RequestConfigCreate(modelId, &cfg);
Gna2RequestConfigSetOperandBuffer(cfg, 0, 0, inputPtr);
Gna2RequestConfigSetOperandBuffer(cfg, 0, 1, outputPtr);
Gna2RequestConfigSetAccelerationMode(cfg, Gna2AccelerationModeHardware);
uint32_t requestId = 0;
Gna2RequestEnqueue(cfg, &requestId);
Gna2RequestWait(requestId, 60000);          /* see saturation below */

Gna2RequestConfigRelease(cfg);
Gna2ModelRelease(modelId);
Gna2MemoryFree(mem);
Gna2DeviceClose(0);
```

The open libgna API has no `Gna2Initialize` / `Gna2Shutdown`: initialization is
`Gna2DeviceOpen`, shutdown is `Gna2DeviceClose`.

Key rules (verified on hardware):

1. **All operand buffers must lie inside memory from `Gna2MemoryAlloc`.**
   That is the input, output, weights, bias and PWL segments. `Gna2ModelCreate` scans
   the device allocations; a foreign pointer gives `Gna2ErrorTypeArgumentInvalid` +
   `Gna2ItemTypeOperandData`. Alignment is checked separately
   (`Gna2ErrorTypeNotAligned`).
2. `Gna2OperationInit*` makes a shallow copy: every `Gna2Tensor` and parameter must
   stay alive until `Gna2ModelCreate`.
3. `Gna2RequestWait` may return `Gna2StatusWarningArithmeticSaturation`. This is a
   warning (int16 saturation), not an error; the request output is complete.
4. Align buffer memory with `Gna2RoundUpTo64`; put the read-only block
   (weights/bias/segments) after input/output, aligned to a 4 KB page, as the
   probe programs do.

Ready-made code is in `tests/*.cpp`; each probe is self-contained and carries a
naive reference.

## 5. Supported layers and layouts

### 5.1. 2D convolution

- input: `Gna2TensorInit4D(1, H, W, C, Int16)`, memory `[1][H][W][C]`;
- output: `Gna2TensorInit4D(1, OH, OW, F, Int32)`;
- filters: `Gna2TensorInit4D(F, KH, KW, C, Int16)` or `Int8`;
- bias: `Gna2TensorInit1D(F, Int32)`;
- stride: `Gna2ShapeInit2D(SH, SW)` as parameter 0;
- padding: `Gna2ShapeInit2D(PH, PW)` as parameter 5 (in the probes:
  `op.Parameters[5] = &pad`).

The application keeps weights contiguous: `[F][KH][KW][C]`, `KH*KW*C` elements per
kernel. The hardware needs an image of each kernel padded to a 16-byte boundary;
libgna does this automatically: when the kernel size is not a multiple of 16 bytes it
copies the kernels into a separate GEM allocation with zero padding and points the
descriptor's `weight_buffer` at it. So C need not be a multiple of 16 (int8) or 8
(int16): verified on hardware for C=1..12, including the earlier problem case int8
C=8. Extra model memory is up to 16 bytes per kernel; when the size is already aligned
no allocation is made.

For 1D convolution use the native API form: input `Gna2TensorInit2D(1, W, Int16)`,
output `Gna2TensorInit3D(1, OW, F, Int32)`, filters `Gna2TensorInit2D(F, KW, Int16)`,
stride `Gna2ShapeInit1D(S)`. W and KW must be multiples of 8, F a multiple of 4, and
padding is not supported. On 3.5 such an operation automatically goes through the 2D
path (H=1, KH=1).

### 5.2. GMM

- input: `Gna2TensorInit2D(1, W, Uint8)`, W a multiple of 8, 24..96;
- output: `Gna2TensorInit2D(S, 1, Uint32)`;
- flat layout: means and invCov as `Gna2TensorInit3D(S, M, W, Uint8)`, constants as
  `Gna2TensorInit2D(S, Gna2RoundUp(M,2), Uint32)`, `maximumScore` is a pointer to a
  `uint32_t` (`0x7FFFFFFF`);
- interleaved: one tensor `Gna2TensorInit3D(S, M, W, Uint8)`; per state the buffer
  holds means `[M*W]`, invCov `[M*W]`, constants `[roundUp(M,2)]` of 4 bytes each, one
  after another; call `Gna2OperationInitGmmInterleaved`.

### 5.3. FullyConnectedAffine

- input `Gna2TensorInit2D(W, B, Int16)`, memory `[W][B]`;
- output `Gna2TensorInit2D(H, B, Int32)`, memory `[H][B]`;
- weights `Gna2TensorInit2D(H, W, Int16)`, memory `[H][W]`;
- bias `Gna2TensorInit1D(H, Int32)`;
- `out[h][b] = bias[h] + sum_w in[w][b] * wt[h][w]`;
- activation is optional (`Gna2TensorInitDisabled()`).

### 5.4. Recurrent

- input `Gna2TensorInit2D(H, K, Int16)`, memory `[H][K]` (H steps of K);
- output `Gna2TensorInit2D(H, M, Int16)`, memory `[H][M]`; **output is Int16 only**:
  int32 passes validation, but the feedback steps in int16 and the result stops being
  bit-exact;
- weights `Gna2TensorInit2D(M, K + M, Int16)`, memory `[M][K+M]`: K columns of input
  weights first, then M columns of feedback weights;
- bias `Gna2TensorInit1D(M, Int32)`;
- activation is required (Disabled is rejected), PWL with at least two segments;
- delay 1..H; the feedback buffer is `output - delay*M*sizeof(int16)`, so `delay*M*2`
  zero bytes are needed before the output;
- identity PWL: `{-32768, -32768, 256}` and `{0, 0, 256}`.

PWL formula: `y = (((x - (xBase & 0xFFFFFFFC)) * Slope) >> (8 * ((xBase & 3) + 1)))
+ yBase`; the low two bits of `xBase` select a shift of 8/16/24/32, and `Slope=256`
with shift 8 means a factor of 1.0.

### 5.5. Limitations

- **1D convolution** is supported through the 2D path (H=1, KH=1); shape limits:
  W and KW multiples of 8, F a multiple of 4, no padding (see 5.1).
- **Model export** (`Gna2ModelExport`) is not implemented for 3.5; inference through
  the Gna2 API works.
- **3.5 only.** The hardware module is not used for 3.0 devices, which fall back to
  software emulation, as upstream.
- **Other GNA 3.x generations** need their own verification (tested on Arrow Lake
  `8086:774c`).

## 6. Troubleshooting

| Symptom | Cause / what to do |
|---|---|
| `Gna2DeviceGetVersion` = 0x30 | the driver is not patched; 0x35 is required (DKMS `gna/v5-1` or `device_type_override=53`) |
| `Gna2ModelCreate`: `ArgumentInvalid` + `OperandData` | the operand buffer is not from `Gna2MemoryAlloc` |
| `Gna2ModelCreate`: `NotAligned` | the buffer alignment does not match the tensor |
| `Gna2StatusWarningArithmeticSaturation` from Wait | not an error: int16 saturation, the output is complete |
| Recurrent: values diverge | the output is not Int16, the weight blocks (input/feedback) are swapped, or the `delay*M*2` zero gap before the output is missing |
| PWL gives a 32768 offset | the first segment's `yBase` is not equal to `xBase` |
| int8 convolution gives garbage | weights are not contiguous `[F][KH][KW][C]`, or the library is old (no kernel repacking) |
| a 1D model cannot be created | W/KW are not multiples of 8, F is not a multiple of 4, or padding is set |

## 7. See also

- `libgna/README.md` - build and overview of the open library.
- `libgna/src/gna-api/gna2-api.h` - the full Gna2 API description.
- `tests/` - sources of all probe programs.
- `driver/` - the DRM driver `gna` and the DKMS configuration.
