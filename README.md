# BBH Wifi Shark

WiFi-first headless fork of [Bruce](https://github.com/pr3y/Bruce) (BruceDevices) buat board
ESP32 telanjang (DevKitC V4 / WROOM-32U, 4MB, tanpa PSRAM): **tanpa layar, tanpa tombol** —
semuanya di-drive lewat USB serial (460800 baud) dari app
[BBH Bruce Remote](https://github.com/pratomobowo/bbh-bruce-remote).

Bruce itu lengkap tapi gede buat rig pentest Wi-Fi doang: RF/sub-GHz, RFID, IR, FM, LoRa,
nRF24, JS interpreter, dll. Wifi Shark ng-strip semua itu, nge-keep arsenal Wi-Fi/BLE/GPS,
dan baked protokol remote app → binary lebih kecil, build lebih cepat, lebih sedikit moving parts.

## Yang ada di dalam

- **Wi-Fi** — deauther, evil portal, responder, karma attack, netcut, wifite, sniffer,
  channel analyzer, jam detect, wifi recover, AP info, clients, scan hosts, SOCKS4 proxy,
  TCP tools, SDR spectrum
- **BLE** — BLE suite (flood/spam/exploit), sniffer, spam, ninebot, BLE API, BadUSB BLE (Ducky)
- **GPS** — wardriving, GPS tracker, upload Wigle, upload WDG Wars
- **Headless** — protokol serial USB: menu via `optionsJSON`/`options`/`nav`, screen mirror
  lewat draw-call `tft_logger`, phone-keyboard bridge, RAM log
- **Core** — file manager, web UI, settings, config, clock, power save, LED control

## Yang di-strip dari Bruce

`rf` (sub-GHz), `rfid` (PN532/RC522/ST25R), `ir`, `fm`, `lora`, `nrf24`, wire tools,
pwnagotchi, JS interpreter (mquickjs), reverse shell, menu Ethernet (ARPScanner **tetap**
dipakai netcut/WiFi menu), modul `others` (audio/QR/timer/ibutton/mic).

BadUSB BLE **tetap** (app pakai buat BLE HID pads). Ethernet module **tetap** (infrastructure
ARPScanner/HostInfo), cuma menu-nya yang ilang.

## Board & build

ESP32 DevKitC V4 (WROOM-32U, 4MB flash, tanpa PSRAM):

- Partisi: `custom_4Mb_full.csv`
- Serial: **460800** baud (sama dengan `LINK_BAUD` app; monitor 115200 lihat garbage)
- Pin default: I2C SDA=21 SCL=22 · SPI SCK=18 MISO=19 MOSI=23 · SD CS=13 ·
  UART/GPS RX=16 TX=17 · BOOT (GPIO0) = Select

```bash
pip install platformio
pio run -e wifi-shark          # build
pio run -e wifi-shark -t upload  # flash
```

Artefak CI: `firmware.bin` + `Bruce-wifi-shark.bin` (upload artifact & release `v*`).

## Protokol serial

**Spec lengkap: [docs/PROTOCOL.md](docs/PROTOCOL.md)** (v1.0, canonical; mirror di repo app).

Kompatibel penuh sama app BBH Bruce Remote — app kirim nav / options / `kb send` /
`kb cancel` / `display start`; firmware balas `optionsJSON`, draw-call mirror, `[RAMLOG]`,
`BLESCAN dev\t<rssi>\t<mac>\t<name>`. Ubah protokol satu sisi = ubah dua sisi (spec + kode + changelog).

## Roadmap

Lihat [docs/ROADMAP.md](docs/ROADMAP.md) — target "lebih hebat dari Bruce":
pipeline capture→crack→report, WIDS probe tracking, radio arbiter, attack profiles
deklaratif, channel-hopping monitor + PCAP-ng export, karma/probe responder.

## Lisensi

AGPL-3.0 (warisan Bruce upstream).
