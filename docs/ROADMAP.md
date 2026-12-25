# BBH HCK — Roadmap

Status per terakhir disentuh: **strip selesai, build hijau, protokol serial kompatibel
bbh-bruce-remote**. Berikut rencana biar beneran "lebih hebat dari Bruce", bukan cuma "Bruce
yang lebih ringan".

## Scope produk (arah user, 2026-12-25)

Firmware **BBH HCK** main di tiga ranjang + tools custom:

1. **WiFi attack** — arsenal Bruce 1.17 penuh: handshake capture, beacon/deauth flood, enhanced
   deauth, raw frame injection, WiFite (Pixie Dust/WPS brute), evil portal, responder, karma,
   netcut, sniffer, channel/dual-band analyzer, jam detect, SDR, scan hosts, TCP/telnet/SSH/SOCKS4.
2. **Bluetooth jamming** — software: BLE_Suite connection flood, advertising spam, MITM,
   protocol fuzzer (radio ESP32 sendiri). Hardware: jammer NRF24 ("Jam & Connect") pernah
   ke-strip bersama modulnya — **restore jika rig pakai modul NRF24** (pin CS=33 CE=25).
3. **HID BadUSB** — BLE ducky (badusb_ble/ducky_typer: "Bad BLE"/"BLE Keyboard") + opsi
   CH9329 UART HID (pin badusb_bus). Batasan: DevKitC V4 tanpa native USB → HID USB murni
   butuh board S3 (jalur XIAO `~/badusb-xiao`). CLI badusb (run_from_file) masih gate
   USB_as_HID — perlu dibuka buat jalur CH9329/BLE.
4. **Tools custom (BBH Tools)** — menu `BbhToolsMenu` ("BBH Tools", item pertama main menu):
   - [x] **Jam Suite v1** — Deauth Flood, Beacon Attack, BLE Spam, BLE DoS Suite (orchestrate
         arsenal existing; combo simultan + radio arbiter = roadmap)
   - [x] **Payload Manager v1** — list `.txt/.ducky/.bhd` dari SD root + `/BadUSB`, run via
         BLE HID (`ducky_startKb(hid_ble)` + `key_input`); CLI `badusb run_from_file` di-ungate
         dengan fallback BLE
   - [ ] WIDS probe tracking, Attack Profiles (JSON), Capture→Report (next)

## Keputusan arsitektur (2026-12-25)

- **Firmware = mesin headless.** GA punya UI sendiri; screen mirror (`tft_logger` draw calls)
  turun kasta jadi jalur debug/fallback, bukan UI primer.
- **App = UI native penuh.** `bbh-bruce-remote` di-revamp jadi **BBH HCK** (Android
  Compose): semua menu/attack/control dirender native dari data terstruktur (`optionsJSON`,
  `options`, `nav`), bukan render framebuffer mirror.
- **Protokol serial 460800 = kontrak dua arah.** Ubah satu sisi = update spec dua sisi.
  Kontrak hari ini: app→fw `nav`/`options`/`kb send`/`kb cancel`/`display start`;
  fw→app `optionsJSON`, draw-call mirror, `[RAMLOG]`, `BLESCAN dev\t<rssi>\t<mac>\t<name>`.
- Konsekuensi: item "WebSocket serial bridge" di bawah **demote** ke nice-to-have
  (app native + Compose Desktop udah nutup kontrol penuh dari HP & desktop). Web UI
  (`/getscreen`, `/systeminfo`) tetap ada buat headless-debug tanpa app.

## Selesai (baseline fork)

- [x] Strip modul non-WiFi: rf, rfid, ir, fm, lora, nrf24, wire tools, pwnagotchi,
      JS interpreter (mquickjs), reverse shell, menu Ethernet, modul others
- [x] Keep: wifi (arsenal penuh), ble (+ BadUSB BLE/ducky), gps (wardriving/wigle/wdgwars),
      ethernet infra (ARPScanner/HostInfo buat netcut), core headless
- [x] Board `hck` (ESP32 DevKitC V4 headless, USE_DUMMY_TFT, serial 460800)
- [x] Protokol remote app baked: menu_visible, phone-keyboard bridge, RAM_LOG, BLESCAN feed
- [x] lib_deps di-trim (IRremote, PN532 stack, RadioLib, RF24, Si4713, mquickjs,
      ESP8266Audio/SAM, OneWire) → build lebih cepat, repo lebih ringan
- [x] CI firmware.yml (build env hck, artifact + release)

## Differentiator ("lebih hebat dari Bruce")

> **Detail spec per fitur: [`docs/BBH-FEATURES.md`](BBH-FEATURES.md)** (v0.1, 8 fitur "galak" + schema + protocol feeds + matriks board + fase bangun).

### 1. Pipeline capture → crack → report
Handshake/PMKID capture terstruktur → simpan (naming konsisten + metadata SSID/BSSID/channel)
→ upload server → hashcat → webhook/notif ke app. Bruce cuma capture, terus lu urus sendiri.

### 2. WIDS probe tracking
Tabel MAC + OUI vendor + RSSI + count + first/last seen → laporan "siapa yang lewat".
Fitur: rogue AP detect, deauth-flood detect, evil-twin detect (SSID sama, BSSID beda),
channel utilization. Sumber data: sniffer + probe request responder.

### 3. Radio arbiter
Satu radio ESP32 = time-slicing monitor + injection + STA uplink + BLE scan. Bruce switch
ad-hoc (attack bisa mutusin uplink). Arbiter beneran = attack jalan tanpa putus uplink
schedULER terpusat di core.

### 4. Attack profiles deklaratif (JSON sequence)
`scan → deauth top-N BSSID → karma ON → portal capture → simpan handshake → report` —
satu profile jalan end-to-end. Bruce = menu manual semua.

### 5. Channel-hopping monitor + ring buffer
Monitor mode nyapu semua channel pake ring buffer, export PCAP-ng via serial/WiFi.
Batas 4MB tanpa PSRAM = ukuran ring buffer; upgrade path ESP32-S3 N16R8/WROVER.

### 6. Karma / probe responder lebih dalam
Respond ke probe request apa pun pake daftar SSID known (gaya certkiller) → HP target
auto-connect. Known-SSID list persisten (NVS) + editing via app.

## Aksesibilitas & Jalur Konek

Target: device bisa di-capai lewat sebanyak mungkin jalur — kabel, browser, BLE HP, LAN.

**Udah ada di firmware (terverifikasi):**

- **USB serial 460800** — app BBH Bruce Remote (menu + screen mirror + keyboard bridge).
- **Web UI** (ESPAsyncWebServer) — login/session, `/systeminfo`, `/getscreen` (screen
  mirror via HTTP), file manager. Laptop/HP browser satu WiFi = kontrol tanpa app.
- **BLE API (NUS)** — `BLESerialService` (Nordic UART Service) + BatteryService: jembatan
  serial lewat BLE, toggle dari Config. HP connect tanpa kabel.
- **TCP client/server** (`tcp_utils`) + **SSH client** (LibSSH) — integrasi lab.

**Next (roadmap):**

- ~~WebSocket serial bridge di Web UI~~ — **demote** (app native BBH HCK +
  Compose Desktop udah nutup kontrol penuh dari HP & desktop). Keep cuma kalau butuh
  kontrol browser tanpa install apa pun.
- **Telnet/SSH server shell** — perintah CLI serial lewat TCP, Bruce bisa di-drive dari
  terminal mana pun di LAN.
- **MQTT publish/subscribe** — event attack + feed WIDS ke Node-RED/Home Assistant.
- **Ethernet W5500 sebagai transport** — infra + pin field sudah ada di configPins
  (entry menu dihapus saat strip; tinggal re-add kalau butuh rig kabel).
- **OTA update** — firmware update via WiFi tanpa kabel esptool.

## Batasan hardware & jalur upgrade

- **Baseline `hck` (ESP32 DevKitC V4, 4MB flash, tanpa PSRAM)** → ring buffer & konkurensi
  BLE terbatas. RAM 25%, flash 64% — masih lega, tapi ini plafonnya.
- **`hck-xiao` (Seeed XIAO ESP32-S3, LIVE 2026-12-25)** — upgrade path yang udah jadi env:
  ESP32-S3R8 **8MB flash + 8MB octal PSRAM**, **native USB HID** (`USB_as_HID=1` → ducky
  `hid_usb`, pilar BadUSB jadi native tanpa CH9329/BLE fallback), **USB-C CDC** (link serial
  app lewat 303A:1001, tanpa CH340), startupApp WebUI. PSRAM 8MB → WIDS ring buffer,
  PCAP-ng export & BLE konkuren jadi realistis.
- Catatan XIAO: payload manager v1 butuh storage — pakai ekspansi SD (SPI D8/D9/D10+CS) atau
  `badusb run_from_buffer` (serial → PSRamFS, tanpa SD). Backup via app/PSRAM = kandidat next.

## Konvensi kerja

- Fork punya baseline sendiri → patch protokol baked in (gak perlu anchor assertion ala
  bbh-bruce-remote); upstream drift di-handle via merge manual `bruce-upstream` remote.
- Menu baru = `src/core/menu_items/<X>Menu.cpp` + registrasi di `main_menu.h/.cpp`
  (`_menuItems`) + `disabledMenus` kalau mau bisa di-hide.
- Protokol sentuh: `display.cpp` (loopOptions), `utils.cpp` (optionsJSON builder),
  `serialcmds.cpp` (CLI parser), `globals.h` + `main.cpp` (volatile globals).
