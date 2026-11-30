[English](README.md) | **Русский**

# GNA 3.5: открытый драйвер и библиотека для Intel GNA

Работа с Intel Gaussian Neural Accelerator (GNA) через современный
DRM-драйвер: GEM-буферы, `dma_map_sg`, IOMMU + GNA MMU. Включает поддержку
GNA 3.5 (Arrow Lake / Meteor Lake) и аппаратный модуль `gnahw`, который
считает uArch-параметры дескрипторов слоёв локально, без внешних runtime.

Проверено на Intel Arrow Lake (`8086:774c`, GNA 3.5), Linux 7.3.

## Состав

- `driver/` - DRM-драйвер `gna` (GEM, DMA, IOMMU) и DKMS-конфигурация;
- `libgna/` - открытая libgna (LGPL-2.1+) с поддержкой GNA 3.5;
- `libgna/build/hw_module/` - модуль `gnahw`: расчёт uArch-параметров слоёв;
- `tests/` - probe-программы для всех поддерживаемых слоёв и проверка стека;
- `tools/` - `query_params` и `drm_shim` для старого misc-интерфейса;
- `doc/USER_GUIDE.ru.md` (русский), `doc/USER_GUIDE.md` (английский) - руководство: сборка, Gna2 API, раскладки, диагностика.

## Что умеет

- 2D-свёртки int16 и int8 на железе;
- GMM-скоринг (плоская и чередованная раскладка);
- FullyConnectedAffine;
- Recurrent с обратной связью и задержкой;
- работу через `/dev/dri/renderD*` с GEM-буферами и DMA.

## Сборка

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

### Драйвер

Через DKMS (рекомендуется):

```
cd driver
sudo mkdir -p /usr/src/gna-v5-1
sudo cp -r . /usr/src/gna-v5-1/
sudo dkms install gna/v5-1
```

Или разовая сборка без установки:

```
cd driver
make
```

Готовый `gna.ko` подписывается ключом вашего дистрибутива и
устанавливается штатными средствами (DKMS делает это сам). При Secure Boot
неподписанный модуль не загрузится.

### Тесты

```
cd tests && make
cd ../tools && make
```

## Проверка

```
sudo ./tests/after_reboot_check.sh
```

Скрипт только читает параметры и запускает свёртки; модули не загружает и не
выгружает. Ожидаемый тип устройства - `0x35`, число несовпадений во всех
формах - 0.

## Лицензии

- `libgna/` - LGPL-2.1-or-later (`libgna/LICENSE`);
- `driver/` - GPL-2.0 (`driver/include/drm/gna_drm.h` - GPL-2.0 WITH Linux-syscall-note);
- `tests/`, `tools/`, `doc/` - LGPL-2.1-or-later.
