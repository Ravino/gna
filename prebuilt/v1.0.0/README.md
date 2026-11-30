# v1.0.0 — стабильная сборка

Артефакты системной установки, снятые 2026-11-28 с машины, на которой
проверялась работа GNA 3.5 через открытую libgna и DRM-драйвер `gna`.
Тег `v1.0.0` в репозитории соответствует этому состоянию.

## Состав

| Файл | Назначение | SHA-256 |
|---|---|---|
| `libgna.so.3.0.0.0` | открытая libgna с модулем `gnahw`, собрана из `libgna/` | `fd0e5afa…f08931` |
| `gna.ko.xz` | подписанный модуль `gna` для ядра `7.3.4+deb13-amd64` | `cf988107…b6cc` |

Полные суммы — в `SHA256SUMS`, проверка:

```sh
cd prebuilt/v1.0.0 && sha256sum -c SHA256SUMS
```

Модуль собран под конкретное ядро `7.3.4+deb13-amd64`
(`vermagic=7.3.4+deb13-amd64 SMP preempt mod_unload`), подписан ключом
ключом модулей Secure Boot вашей машины и валиден только при Secure Boot с этим ключом.
На другом ядре модуль нужно пересобрать из `driver/`; библиотека от версии
ядра не зависит.

## Быстрый откат библиотеки

```sh
sudo install -m 0644 prebuilt/v1.0.0/libgna.so.3.0.0.0 /usr/local/lib/
sudo ln -sf libgna.so.3.0.0.0 /usr/local/lib/libgna.so.3
sudo ln -sf libgna.so.3 /usr/local/lib/libgna.so
sudo /sbin/ldconfig
```

## Быстрый откат драйвера

```sh
sudo install -m 0644 prebuilt/v1.0.0/gna.ko.xz \
    /lib/modules/$(uname -r)/updates/dkms/gna.ko.xz
sudo depmod -a
```

После этого перезагрузиться — на живой системе модуль `gna` не выгружать.
Убедиться, что загружен именно он: `lsmod | grep gna`, наличие
`/dev/dri/renderD*` и `dmesg` без ошибок.

## Проверка после отката

```sh
sha256sum -c prebuilt/v1.0.0/SHA256SUMS
tests/device_version_probe        # ожидается version=0x35
tests/conv_test 8 8 16 4 hw       # ожидается mismatches=0
```
