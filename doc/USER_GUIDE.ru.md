[English](USER_GUIDE.md) | **Русский**

# GNA 3.5: открытая libgna - руководство пользователя

Дата: 2026-11-28. Проверено на Intel Arrow Lake (`8086:774c`, GNA 3.5),
kernel `7.3.4+deb13-amd64`.

Этот документ - краткое практическое руководство: как собрать и поставить
открытую libgna с поддержкой GNA 3.5, как проверить стек и как писать модели
под Gna2 API.

## 1. Что это даёт

Открытая библиотека (`github.com/intel/gna`, LGPL-2.1+) с аппаратным модулем
`gnahw` умеет на GNA 3.5:

- 2D-свёртки int16 и int8 на железе (бит-в-бит с naive-эталоном);
- GMM-скоринг (плоская и чередованная раскладка);
- FullyConnectedAffine;
- Recurrent (с обратной связью и задержкой);
- работу через современный DRM-драйвер `gna`: GEM-буферы, `dma_map_sg`,
  IOMMU + GNA MMU, нода `/dev/dri/renderD*`.

Внешние runtime-библиотеки не нужны ни для сборки, ни для запуска: `gnahw`
статически влинкован в libgna. Драйвер должен сообщать тип устройства 0x35
(патч для Arrow Lake/Meteor Lake - `driver/gna_device.c`, DKMS `gna/v5-1`;
на стоковом драйвере ARL отдаётся как 0x30, и аппаратный 3.5-путь не
включится).

## 2. Сборка и установка

Зависимости: cmake, g++ (C++17), pthread.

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

Заголовки ставятся в `/usr/local/include/gna3` (каталог `/usr/local/include/gna`
синхронизирован), библиотека - `/usr/local/lib/libgna.so.3.0.0.0`,
cmake-конфиг - `gna3`.

## 3. Быстрая проверка стека

Сначала соберите тесты:

```
cd tests && make
```

```
# тип устройства и параметры драйвера (-1 = авто, драйвер сам отдаёт 0x35)
cat /sys/module/gna/parameters/device_type_override
./tools/query_params /dev/dri/renderD128

# версия через библиотеку (ожидается 0x35)
./tests/device_version_probe

# полный пост-ребутный прогон: пять форм свёрток, int8, dmesg
./tests/after_reboot_check.sh

# отдельные слои
./tests/conv_test 16 16 16 8 hw
./tests/conv1d_test 32 4 8 hw
./tests/affine_probe 64 16 4
./tests/gmm_probe 16 4 32
./tests/recurrent_probe 8 32 4 2
```

## 4. Модель на Gna2 API

Приложение не меняется: это обычный Gna2-код. Общий каркас:

```c
#include <gna2-api.h>

uint32_t count = 0;
Gna2DeviceGetCount(&count);
Gna2DeviceVersion version = Gna2DeviceVersionSoftwareEmulation;
Gna2DeviceGetVersion(0, &version);        /* 0x35 */
Gna2DeviceOpen(0);

uint32_t memSize = 0;
void* mem = NULL;
Gna2MemoryAlloc(needBytes, &memSize, &mem);   /* ВСЯ память операндов - отсюда */

/* заполнить буферы в mem, собрать Gna2Tensor и Gna2Operation */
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
Gna2RequestWait(requestId, 60000);          /* см. про насыщение ниже */

Gna2RequestConfigRelease(cfg);
Gna2ModelRelease(modelId);
Gna2MemoryFree(mem);
Gna2DeviceClose(0);
```

В API открытой libgna нет функций `Gna2Initialize`/`Gna2Shutdown` - инициализация
это `Gna2DeviceOpen`, завершение - `Gna2DeviceClose`.

Ключевые правила (проверены на железе):

1. **Все буферы операндов должны лежать внутри памяти из `Gna2MemoryAlloc`.**
   Это вход, выход, веса, bias и сегменты PWL. `Gna2ModelCreate` сканирует
   аллокации устройства; чужой указатель даёт
   `Gna2ErrorTypeArgumentInvalid` + `Gna2ItemTypeOperandData`. Выравнивание
   проверяется отдельно (`Gna2ErrorTypeNotAligned`).
2. `Gna2OperationInit*` делает поверхностное копирование: все `Gna2Tensor` и
   параметры должны жить до `Gna2ModelCreate`.
3. `Gna2RequestWait` может вернуть `Gna2StatusWarningArithmeticSaturation` -
   это предупреждение (насыщение int16), а не ошибка; вывод запроса полный.
4. Память под буферы удобно выравнивать через `Gna2RoundUpTo64`; блок
   read-only (веса/bias/сегменты) удобно класть после вход/выход с выравниванием
   на страницу 4 KB - как в probe-программах.

Готовые примеры кода - в `tests/*.cpp`; каждый probe самодостаточен и
содержит naive-эталон.

## 5. Поддерживаемые слои и раскладки

### 5.1. 2D-свёртка

- вход: `Gna2TensorInit4D(1, H, W, C, Int16)`, память `[1][H][W][C]`;
- выход: `Gna2TensorInit4D(1, OH, OW, F, Int32)`;
- фильтры: `Gna2TensorInit4D(F, KH, KW, C, Int16)` или `Int8`;
- bias: `Gna2TensorInit1D(F, Int32)`;
- stride: `Gna2ShapeInit2D(SH, SW)` как параметр 0;
- padding: `Gna2ShapeInit2D(PH, PW)` как параметр 5 (в probe:
  `op.Parameters[5] = &pad`).

Веса в буфере приложения лежат непрерывно: `[F][KH][KW][C]`, по `KH*KW*C`
элементов на ядро. Аппаратуре нужен образ каждого ядра, добитый до границы
16 байт; libgna делает это автоматически - если размер ядра не кратен 16
байтам, она копирует ядра в отдельную GEM-аллокацию с нулевым добиванием и
переставляет указатель `weight_buffer` дескриптора на неё. Поэтому C не обязан
быть кратным 16 (int8) или 8 (int16): проверено на железе для C=1..12, включая
прежний проблемный случай int8 C=8. Дополнительная память модели - до 16 байт
на ядро; при выровненном размере аллокация не создаётся.

Для 1D-свёртки используется нативная форма API: вход `Gna2TensorInit2D(1, W, Int16)`,
выход `Gna2TensorInit3D(1, OW, F, Int32)`, фильтры `Gna2TensorInit2D(F, KW, Int16)`,
stride - `Gna2ShapeInit1D(S)`. W и KW кратны 8, F кратно 4, padding не
поддерживается. На 3.5 такая операция автоматически идёт через 2D-путь
(H=1, KH=1).

### 5.2. GMM

- вход: `Gna2TensorInit2D(1, W, Uint8)`, W кратно 8, 24..96;
- выход: `Gna2TensorInit2D(S, 1, Uint32)`;
- плоская раскладка: means и invCov - `Gna2TensorInit3D(S, M, W, Uint8)`,
  константы - `Gna2TensorInit2D(S, Gna2RoundUp(M,2), Uint32)`,
  `maximumScore` - указатель на `uint32_t` (`0x7FFFFFFF`);
- чередованная: один тензор `Gna2TensorInit3D(S, M, W, Uint8)`; в буфере на
  каждое состояние подряд means `[M*W]`, invCov `[M*W]`, константы
  `[roundUp(M,2)]` по 4 байта; вызов `Gna2OperationInitGmmInterleaved`.

### 5.3. FullyConnectedAffine

- вход `Gna2TensorInit2D(W, B, Int16)`, память `[W][B]`;
- выход `Gna2TensorInit2D(H, B, Int32)`, память `[H][B]`;
- веса `Gna2TensorInit2D(H, W, Int16)`, память `[H][W]`;
- bias `Gna2TensorInit1D(H, Int32)`;
- `out[h][b] = bias[h] + sum_w in[w][b] * wt[h][w]`;
- активация необязательна (`Gna2TensorInitDisabled()`).

### 5.4. Recurrent

- вход `Gna2TensorInit2D(H, K, Int16)`, память `[H][K]` (H шагов по K);
- выход `Gna2TensorInit2D(H, M, Int16)`, память `[H][M]`; **выход только Int16** -
  int32 принимается валидацией, но обратная связь шагает по int16 и результат
  перестаёт быть бит-точным;
- веса `Gna2TensorInit2D(M, K + M, Int16)`, память `[M][K+M]`: сначала K
  столбцов входных весов, затем M столбцов весов обратной связи;
- bias `Gna2TensorInit1D(M, Int32)`;
- активация обязательна (Disabled отклоняется), PWL минимум из двух сегментов;
- delay 1..H; буфер обратной связи = `output - delay*M*sizeof(int16)`, поэтому
  перед выходом нужно `delay*M*2` нулевых байт;
- тождественная PWL: `{-32768, -32768, 256}` и `{0, 0, 256}`.

Формула PWL: `y = (((x - (xBase & 0xFFFFFFFC)) * Slope) >> (8 * ((xBase & 3) + 1)))
+ yBase`; младшие два бита `xBase` задают сдвиг 8/16/24/32, `Slope=256` при
сдвиге 8 - множитель 1.0.

### 5.5. Ограничения

- **1D-свёртка** поддерживается через 2D-путь (H=1, KH=1); ограничения формы -
  W и KW кратны 8, F кратно 4, padding запрещён (см. 5.1).
- **Экспорт модели** (`Gna2ModelExport`) для 3.5 не реализован; инференс через
  Gna2 API работает.
- **Только 3.5.** Для устройств 3.0 hw-модуль не подключается - software
  emulation, как в upstream.
- **Другие поколения GNA 3.x** требуют собственной проверки (тестировалось на
  Arrow Lake `8086:774c`).

## 6. Диагностика

| Симптом | Причина / что делать |
|---|---|
| `Gna2DeviceGetVersion` = 0x30 | драйвер не патченный; нужен 0x35 (DKMS `gna/v5-1` или `device_type_override=53`) |
| `Gna2ModelCreate`: `ArgumentInvalid` + `OperandData` | буфер операнда не из `Gna2MemoryAlloc` |
| `Gna2ModelCreate`: `NotAligned` | выравнивание буфера не соответствует тензору |
| `Gna2StatusWarningArithmeticSaturation` из Wait | не ошибка: насыщение int16, вывод полный |
| Recurrent: значения расходятся | выход не Int16, перепутаны блоки весов (входные/обратной связи) или нет нулевого зазора `delay*M*2` перед выходом |
| PWL даёт сдвиг на 32768 | у первого сегмента `yBase` не равен `xBase` |
| int8-свёртка даёт мусор | веса не непрерывны `[F][KH][KW][C]` или библиотека старая (без перепаковки ядер) |
| 1D-модель не создаётся | W/KW не кратны 8, F не кратно 4 или задан padding |

## 7. Литература

- `libgna/README.md` - сборка и общее описание открытой библиотеки.
- `libgna/src/gna-api/gna2-api.h` - полное описание Gna2 API.
- `tests/` - исходники всех probe-программ.
- `driver/` - DRM-драйвер `gna` и DKMS-конфигурация.
