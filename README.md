# m5stopwatch-app-wifitest — M5Stack StopWatch app

**Website:** [m5stopwatch-apps.web.app/apps/wifitest](https://m5stopwatch-apps.web.app/apps/wifitest) · **GitHub Pages mirror:** [stefpappas.github.io/…/apps/wifitest.html](https://stefpappas.github.io/m5stopwatch-apps-site/apps/wifitest.html)

See all seven apps, screenshots and articles: [m5stopwatch-apps.web.app](https://m5stopwatch-apps.web.app) — source of the site: [m5stopwatch-apps-site](https://github.com/stefpappas/m5stopwatch-apps-site)


Wi-Fi / LAN diagnostics app for the M5Stack StopWatch (C152): scans visible networks with signal strength, vendor lookup from the IEEE OUI table, and LAN info to test your own network.

**Device:** M5Stack StopWatch C152 (ESP32-S3R8, 16 MB flash, 8 MB PSRAM, 466x466 AMOLED, BMI270 IMU, CST820 touch, ES8311 codec + mic, Wi-Fi/BLE).
**Framework:** [M5Stack M5StopWatch-UserDemo](https://github.com/m5stack/M5StopWatch-UserDemo) V1.0 (MCUI / mooncake-ui), ESP-IDF v5.5.x.

## Hardware

Uses the watch's built-in Wi-Fi (2.4 GHz).

## Screenshots

<img src="screenshots/wifitest.png" width="230" alt="Wi-Fi Link: SSID, signal, IP, gateway, DNS">

## What is in this repo

```
├── app/app_wifitest/             → copy to `main/apps/app_wifitest/` of StopWatch-UserDemo
├── assets/images/         → copy the icon to `main/assets/images/`
├── LICENSE
└── README.md
```

## Install into StopWatch-UserDemo

1. Copy `app/app_wifitest` into `main/apps/app_wifitest`.
2. Copy any `common/` items into `main/apps/common/`.
3. Copy any `assets/images/*.pam` into `main/assets/images/`.
4. Add the icon name to the `images` list in `tools/asset_baker/assets.cmake` (e.g. `icon_wifitest`).
5. In `main/apps/apps.h` add: `#include "app_wifitest/app_wifitest.h"`.
6. In `main/main.cpp` add: `GetMooncake().installApp(std::make_unique<AppWifiTest>());`
7. Build and flash (ESP-IDF v5.5.x):

```bash
idf.py -DIDF_TARGET=esp32s3 build
esptool.py --chip esp32s3 -p <PORT> -b 921600 write-flash 0x20000 build/StopWatch-UserDemo.bin
```

## Ready-to-flash firmware

The full firmware image (one flash, all custom apps) lives in its own repo:
**[m5stopwatch-firmware](https://github.com/stefpappas/m5stopwatch-firmware)**.

```bash
git clone https://github.com/stefpappas/m5stopwatch-firmware
esptool.py --chip esp32s3 -p <PORT> -b 921600 write-flash 0x20000 m5stopwatch-firmware/firmware/StopWatch-UserDemo-full-20261227.bin
```

Flash the app partition at `0x20000` — bootloader, partition table and NVS of the watch stay untouched.
After flashing open the launcher and pick the app. Bundled third-party libraries and their licences:
see `THIRD_PARTY_NOTICES.md` (the image is built without the AGPL-licensed `app_kkavatar`).

## Notes

- Only one Grove unit can be powered at a time (Grove power is switched per app).
- Touch gestures: swipe left/right or A/B for pages, swipe up/down to scroll; hold A+B to exit (as in the other apps of the firmware).

## License

MIT — see [LICENSE](LICENSE) (Copyright (c) 2026 stefpappas and M5Stack Technology CO LTD).

## Support the project

- ♥ **GitHub Sponsors:** https://github.com/sponsors/stefpappas
- ☕ **Ko-fi:** https://ko-fi.com/watchapps
- **Parts used / affiliate links:** https://m5stopwatch-apps.web.app/apps/wifitest (buying through them supports development at no extra cost)
