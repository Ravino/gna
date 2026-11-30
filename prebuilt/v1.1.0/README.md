# v1.1.0 — ядра любой длины и fused-активация

Артефакты системной установки, снятые 2026-11-28 с машины, на которой
проверялась работа GNA 3.5 через открытую libgna и DRM-драйвер `gna`.
Тег `v1.1.0` в репозитории соответствует этому состоянию.

## Отличия от v1.0.0

Драйвер `gna`:

- `gna_mmu_add()` обходит только валидные DMA-сегменты `sgt->nents` и не
  читает хвост цепочки `sg_next()`, где после `dma_map_sgtable()` остаются
  `DMA_MAPPING_ERROR` и нулевая длина; корректно заполняет таблицу ровно на
  4 МБ и предупреждает об исчерпании VA. Это чинит раскладки, где
  многостраничный GEM не последний.
- `gna_gem_object_put_pages_sgt()` снимает ссылку на pages, взятую
  `drm_gem_shmem_get_pages_sgt()`; убран `drm_WARN_ON` при выходе процесса.
- `gna_copy_gmm_config()`: исправлена перевёрнутая проверка результата
  `drm_gem_vmap()`.

libgna:

- число сегментов PWL передаётся в uArch-параметры CNN2D, поэтому
  fused conv + bias + leaky-ReLU (int16) исполняется на железе;
- если размер ядра не кратен 16 байтам, библиотека перепаковывает ядра в
  отдельную GEM-аллокацию с нулевым добиванием; ручная раскладка весов больше
  не нужна. Работают int8 C=8 (прежний проблемный случай), int8 C=1..12,
  int16 C=1..7 и т. д.

## Состав

| Файл | Назначение | SHA-256 |
|---|---|---|
| `libgna.so.3.0.0.0` | открытая libgna с модулем `gnahw` и перепаковкой ядер | `3116cf78…fcd02b` |
| `gna.ko.xz` | подписанный модуль `gna` для ядра `7.3.4+deb13-amd64` | `8dc27ec7…7f5ac` |

Полные суммы — в `SHA256SUMS`, проверка:

```sh
cd prebuilt/v1.1.0 && sha256sum -c SHA256SUMS
```

Модуль собран под конкретное ядро `7.3.4+deb13-amd64`
(`vermagic=7.3.4+deb13-amd64 SMP preempt mod_unload`), подписан ключом
ключом модулей Secure Boot вашей машины и валиден только при Secure Boot с этим ключом.
На другом ядре модуль нужно пересобрать из `driver/`; библиотека от версии
ядра не зависит.

## Что проверено на этой сборке

- `tests/layout_check.sh` — 11 раскладок, включая многостраничные GEM не
  последними: 0 mismatches, без DMAR-ошибок.
- `tests/after_reboot_check.sh` — параметры 0x35/32/3, формы до
  64×64×64×64 (246016 выходов), int8 C=16, int8 C=8, int16 C=2, отдельная
  раскладка `padcheck_sep`.
- 1D-свёртка (нативный путь): W/F/KW до 256/64/32, страйды 1/2/4 — 0.
- GMM, FullyConnectedAffine, Recurrent — hw vs sw vs эталон, 0.
- Fused conv+bias+leaky-ReLU, 8 слоёв реальной модели: SNR 39.8–73.1 dB,
  совпадает с эталонной сборкой.

## Быстрый откат на v1.0.0

```sh
sudo install -m 0644 prebuilt/v1.0.0/libgna.so.3.0.0.0 /usr/local/lib/
sudo ln -sf libgna.so.3.0.0.0 /usr/local/lib/libgna.so.3
sudo ln -sf libgna.so.3 /usr/local/lib/libgna.so
sudo /sbin/ldconfig

sudo install -m 0644 prebuilt/v1.0.0/gna.ko.xz \
    /lib/modules/$(uname -r)/updates/dkms/gna.ko.xz
sudo depmod -a
```

После замены модуля перезагрузиться — на живой системе модуль `gna` не
выгружать.

## Проверка после установки

```sh
sha256sum -c prebuilt/v1.1.0/SHA256SUMS
tests/device_version_probe          # ожидается version=0x35
W8=1 tests/desc_probe 16 16 8 8     # ожидается mismatches=0
tests/conv_test 8 8 16 4 hw         # ожидается mismatches=0
```
