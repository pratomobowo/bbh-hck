# BBH HCK — Serial Protocol Specification

**Version:** 1.6 · **Date:** 2026-12-25 · **Status:** canonical
**Audited from:** firmware `bbh-hck@38d73b85` (Bruce 1.17 baseline) ↔ app `bbh-bruce-remote@4752d7a`
**Mirror:** `bbh-bruce-remote/docs/PROTOCOL.md` (copy — update both in the same PR; this file is the source of truth)

> TL;DR: satu kabel USB serial 460800 bawa **baris teks UTF-8** + **paket biner layar (framing 0xAA)**
> dalam satu stream. Firmware = mesin headless; app = UI native. Menu = JSON (`optionsJSON`),
> layar = draw-call packets (debug/fallback), input keyboard = `kb send`/`kb cancel`.

---

## 1. Arsitektur & transport

| Lapisan | Detail |
|---|---|
| Peran | Firmware (`bbh-hck`) = headless engine. App (`bbh-bruce-remote` → revamp **BBH HCK**) = UI native penuh (Compose Android + Compose Desktop). |
| Transport | USB serial. Android: `usb-serial-for-android` (`UsbSerialLink`, probe table + Espressif `303A:1001` USB-Serial/JTAG, CH9102/CH343). Desktop: jSerialComm. |
| Baud | **460800** 8N1 dua arah (`Serial.begin(460800)` di `serialcmds.cpp` + `main.cpp`; app `LINK_BAUD` sama). ROM bootloader flashing tetap sink di 115200. Monitor serial 115200 lihat garbage — normal. |
| Framing teks | Baris di-terminate `\n`; `\r` dibuang. Firmware baca `readStringUntil('\n')`. Jalur queue (BLE app) truncate di 511 char (`CmdPacket char[512]`). |
| Framing biner | Paket layar `[0xAA][size][fn][payload...]` sharing wire yang sama; parser validasi `size` (3..128) + konsistensi `fn`↔`size` sebelum accept sebagai packet — `0xAA` nyasar di log tetap jadi teks. |
| Prompt | Firmware print `"# "` setelah tiap command. App strip prompt (`BruceLines.clean()`). |
| Echo | Tiap parse CLI: `COMMAND: <cmd>` lalu `[CLI] Result: TRUE|FALSE`. |
| Boot banner | ASCII art "BRUCE" + `PREDATORY FIRMWARE` + tips (`wifi add ssid password`) + `At your command:` (cetak `main.cpp` loop headless). |
| Version | `-DBRUCE_VERSION` (local `"dev"`; CI stamp `<git-sha>-hck`). |

---

## 2. Command reference (app → firmware)

### 2.1 Menu/remote API (dipakai app)

| Command | Argumen | Efek | Balasan |
|---|---|---|---|
| `nav` `navigate` `navigation` | `<next\|prev\|esc\|up\|down\|select\|sel\|nextpage\|prevpage> [duration_ms=1]` | Emulasi tombol fisik (set flag press, tahan `duration` ms, clamp ≥0). **Tidak** memicu backToMenu. | `Next Pressed`… dst + `and Released after <N>ms`, lalu redraw menu (`optionsList()`) → app harus re-request `optionsJSON`. |
| `options` `option` | `[run=-1]` | `run ≥ 0` → pilih item N (`forceMenuOption`), redraw. `run` kosong/`-1` → hanya redraw. | `Selected option <N>: <label>` (saat run) / `No options Available`. |
| `optionsJSON` | — | Cetak state menu sebagai JSON (§3). | satu baris JSON (mungkin diprefix `# `). |
| `kb send` `kb send <text>` / `kb cancel` | text opsional | Keyboard bridge (§8). **Di-intercept sebelum CLI parse** → tanpa echo `COMMAND:`, tanpa backToMenu. | hanya `# `. |
| `display` | `start\|stop\|status\|dump\|info` | Mirror layar (§7). `start` = `startAsyncSerial()` + `getTftInfo()`; `dump` = hex log biner (16 byte/baris, `[End of Dump]`); `info` = `<W>x<H>x<rotation>`. | `Display: Started async serial` dst. |
| `loader` | `list\|open <app>` | Startup apps (Sniffer, GPS Tracker, Clock, Wardriving*, WebUI…). | daftar / `app not found: <x>`. |

### 2.2 Utility quick (dipakai app: `QUICK = help, info, free, uptime, date, optionsJSON`)

`help` `?` `halp` · `info` `!` `device_info` · `free` · `uptime` · `date` · `i2c`

### 2.3 Inventaris CLI penuh (juga untuk serial monitor manusia)

| Grup | File | Commands |
|---|---|---|
| Util/menu | `util_commands.cpp` | `uptime date i2c free info,! device_info help,? halp optionsJSON display nav options loader` |
| Wi-Fi | `wifi_commands.cpp` | `webui wifi arp listen sniffer responder` |
| Storage | `storage_commands.cpp` | `ls,dir cat,type md5,md crc32 rm,del mkdir rmdir list read remove write ymodem rename copy stat free` |
| Crypto | `crypto_commands.cpp` | `decrypt decrypt_from_file encrypt encrypt_to_file type_from_file` |
| LED/screen | `led_commands.cpp`, `screen_commands.cpp` | `r,ed g,reen b,lue rgb hex br,ight,ness effect off clock` |
| Power | `power_commands.cpp` | `poweroff reboot sleep off` |
| Settings | `settings_commands.cpp` | `factory_reset set,tings` |
| BadUSB | `badusb_commands.cpp` | `badusb run_from_file <path>` · `badusb run_from_buffer` — **ungated di BBH HCK**: fallback BLE HID (`hid_ble`) saat tanpa `USB_as_HID` |
| Keyboard | intercept di `serialcmds.cpp` | `kb send [text]` · `kb cancel` |
| BBH Tools | `bbh_commands.cpp` | `wids scan\|show\|clear\|dump [path]` · `profile list\|run <name>` · `total_denial <sec>` · `jam_auto [watch] [thr] [esc]` · `capture list\|watch <n>\|clear` · `sentry <sec>` (juga export `/sentry.pcapng`) · `karma add\|del\|list\|clear\|respond [sec]` · `journal report [path]\|tail [n]` — fase 1+2+3 + P2 wave 1 |

> Aturan **backToMenu**: command yang *bukan* `nav*`/`option*` → firmware kembali ke main menu
> setelah eksekusi (`serialcmds.cpp`).Command `nav` aman dikirim saat feature jalan (tidak memicu backToMenu).

---

## 3. Menu API — `optionsJSON` (kontrak utama UI native)

Dibangun `getOptionsJSON()` di `src/core/utils.cpp`; dikirim via `optionsJsonCallback`.

```json
{
  "width": 240, "height": 320,
  "menu": "main_menu | sub_menu | regular_menu",
  "menu_title": "<label>",
  "options": [ {"n": 0, "label": "WiFi"}, {"n": 1, "label": "BLE"} ],
  "active": 0,
  "menu_visible": true,
  "keyboard": { "active": true, "mask": false, "max": 64, "title": "Network Password:" }
}
```

| Field | Sumber | Semantik |
|---|---|---|
| `width`/`height` | `tftWidth/tftHeight` | Layout mirror (240×320 di hck). |
| `menu` | `menuOptionType`: 0→`main_menu`, 1→`sub_menu`, else→`regular_menu` | Level menu. |
| `menu_title` | `menuOptionLabel` | Judul menu saat ini. |
| `options[].n/.label` | `options` vector | Item menu — **index `n` = argumen `options <n>`**. |
| `active` | option `.hovered` | Index yang sedang di-highlight. |
| `menu_visible` | `menuActive` (globals.h) | `false` = feature sedang own layar (bukan menu) → app: `inFeature`. |
| `keyboard` | `keyboardActive` dll. | **Hanya ada** saat keyboard on-screen firmware terbuka → app tawarkan phone keyboard (§8). |

**Parsing (app `BruceMenu.kt`):**
1. `extract(line)` — cari `{"width"` … `}` terakhir (baris bisa diprefix `# `).
2. Strict `JSONObject` parse; **fallback loose regex** karena firmware membangun JSON dengan
   string concatenation **tanpa escaping** — label berisi `"` merusak strict parse.
   *(Improvement item FW: escape label di `getOptionsJSON()`.)*
3. `menu_visible`/`keyboard` nullable → firmware lama tanpa field = tolerated.
4. `inFeature = menuVisible ?: options.isEmpty()`.

**Alur app:** connect → `optionsJSON`; setelah `nav`/`options`/`kb *` → re-request
(`refreshMenu()`); render list native dari `options[].label`, highlight `active`.

---

## 4. Klasifikasi baris (fw → app, `BruceLines.kt`)

| Prefix baris | LineKind |
|---|---|
| `ERR` | ERROR |
| `WARN` | WARN |
| `SUCCESS` | SUCCESS |
| `INFO` / `MESSAGE` / `[RAMLOG]` | INFO |
| `COMMAND:` | COMMAND |
| else | NORMAL |

**NOISE** (disembunyikan dari log view): baris `optionsJSON`; echo `COMMAND:` untuk
`nav|navigate|navigation|options`; `[CLI] Result:`; `Actual Menu:`; `Options available:`;
`> N - label` / `N - label`; `Selected option N:`; `*Released after Nms`; `# ` kosong;
`(Next|Prev|Esc|Up|Down|Select|Next Page|Prev Page) Pressed`.

---

## 5. RAM trace — `[RAMLOG]`

Format (`ram_profile.cpp`, aktif `-DENABLE_RAM_LOGGING=1`):

```
[RAMLOG] t=< %6lum s > stage=< %-20s > | heap free=< %7u > minEver=< %7u > | internal free=< %7u > largest=< %7u > dma=< %7u > | psram free=< %8u >
```
(app regex tolerate spacing; `%` = printf format, lebar field dipadded.)

App regex (`RamLog.kt`): `\[RAMLOG\]\s+t=\s*\d+ms\s+stage=(.*?)\s*\|\s*heap free=\s*(\d+).*?internal free=\s*(\d+).*?dma=\s*(\d+)`

Stage yang ada: boot stages, `first-mainMenu`, `feature-start` (patch remote-state: tiap feature
that opens screen). Penting di board tanpa PSRAM: `internal free/largest` = metrik DRAM buat
Wi-Fi/BLE init.

---

## 6. BLE scan feed

`ble_scan()` di `src/modules/ble/ble_common.cpp`:

```
BLESCAN start
BLESCAN dev\t<rssi>\t<mac>\t<name>     (N×; name disanitized: \t\r\n → space; bisa kosong)
BLESCAN end <count>
```

App (`BleScan.kt`) parse per-line. Sisi menu: device masuk `options` (cap
`MAX_DISPLAY_DEVICES`, sisanya `... and more devices`).

---

## 6b. PROFILE + WIDS feed (fase 1 — F1/F2)

Feed fw → app (baris teks, pola sama kayak BLESCAN §6):

| Feed | Format | Arti |
|---|---|---|
| `PROFILE` | `PROFILE start <name>` | profile mulai jalan |
| `PROFILE` | `PROFILE step=<i>/<n> do=<step> state=<running\|done\|failed>` | progres per step |
| `PROFILE` | `PROFILE end <name> <done\|failed>` | profile selesai |
| `WIDS` | `WIDS count=<n>` | jumlah record |
| `WIDS` | `WIDS dev\t<mac>\t<oui>\t<rssi>\t<count>\t<type>` | record per device (spec line) |
| `WIDS` | `WIDS det\t<mac>\t<ssid>\tch<channel>\t<flag>` | detail (evil-twin? bila terdeteksi) |
| `JAM` | `JAM state=<idle\|wifi\|ble\|combo> remaining=<ms>` | progres Total Denial (per detik) |
| `JAM` | `JAM state=idle remaining=0 cycles=<n>` | jam selesai (jumlah siklus) |
| `CAPTURE` | `CAPTURE saved <path> handshake <ssid>` | handshake tertangkap + terekam |
| `CAPTURE` | `CAPTURE rec\t<path>\t<ssid>\t<bssid>\tch<n>\t<status>\t<ts>` | daftar record (`capture list`) |
| `SENTRY` | `SENTRY ch=<n> frames=<n> ssids=<n> best=<rssi>` | census per channel (hop monitor) |
| `SENTRY` | `SENTRY done channels=<n>` | hop monitor selesai |
| `KARMA` | `KARMA known add/del <ssid> (<n> total)` | known-list berubah |
| `KARMA` | `KARMA resp start ch=<n> known=<n> durationMs=<n>` | auto-responder mulai (P2) |
| `KARMA` | `KARMA resp\t<ssid>\t<mac>\t<rssi>\t<total>` | probe di-respond; total = kumulatif, throttle 500ms |
| `KARMA` | `KARMA resp done total=<n> elapsedMs=<n>` | responder selesai |
| `SENTRY` | `SENTRY pcap <path> <frames> <dropped>` | ring pcap-ng ter-export (P2) |
| `JAM` | `JAM auto start watchMs=<n> thr=<n> escMs=<n>` | auto-jam mulai (P2) |
| `JAM` | `JAM auto watch ch=<n> rate=<n>/s thr=<n>` | watch per detik (throttle 1s) |
| `JAM` | `JAM auto trip ch=<n> rate=<n>/s` | rate >= thr -> burst Total Denial |
| `JAM` | `JAM auto done escalations=<n>` | auto-jam selesai |
| `JOURNAL` | `JOURNAL start` … markdown … `JOURNAL end` | laporan engagement (baris markdown apa pun di antara marker dikumpulkan app) |
| `PROFILE` | `PROFILE list (<n>)` + `PROFILE item <name> \| <n> steps \| <desc> \| <path>` | daftar profile (`profile list`) |

Step registry v1: `scan` · `deauth_burst` (alias `deauth`) · `capture` · `delay` · `report` (stub F8).
Profile = `/profiles/*.json` di SD (schema lengkap: `docs/BBH-FEATURES.md` F1).

---

## 7. Screen mirror — paket biner (jalur debug/fallback)

Dikontrol `display start|stop`. Source: `src/core/tftLogger/` (`tft_logger` = subclass
`BRUCE_TFT_DRIVER` yang merekam tiap draw call ke ring buffer lalu streaming via async serial task).

**Packet:** `[0xAA][size:uint8 3..128][fn:uint8][payload...]` — semua integer **big-endian
uint16**; signed = int16; warna = **RGB565** (app konversi ke ARGB8888).

**`tftFuncs` enum — order FROZEN** (`include/tftLogger.h`: "DO NOT CHANGE THE ORDER, ADD NEW
FUNCTIONS TO THE END"):

| fn | Nama | Payload (u=i-th uint16, s=signed) | Size |
|---|---|---|---|
| 0 | FILLSCREEN | c0=color | 5 |
| 1/2 | DRAWRECT / FILLRECT | s0..s3=x,y,w,h · c4=color | 13 |
| 3/4 | DRAWROUNDRECT / FILL | s0..s3=x,y,w,h · s4=r · c5=color | 15 |
| 5/6 | DRAWCIRCLE / FILL | s0..s2=x,y,r · c3=color | 11 |
| 7/8 | DRAWTRIAGLE / FILL | s0..s5=3 titik · c6=color | 17 |
| 9/10 | DRAWELIPSE / FILL | s0..s3=x,y,rx,ry · c4=color | 13 |
| 11 | DRAWLINE | s0..s3=x0,y0,x1,y1 · c4=color | 13 |
| 12 | DRAWARC | s0..s3=x,y,r,ir · u4,u5=angles · c6=color | 19 |
| 13 | DRAWWIDELINE | s0..s3 · c5=color · u4=width | 17 |
| 14–17 | TEXT (CENTER/RIGHT/LEFT/PRINT) | s0,s1=x,y · u2=size · u3=fg · u4=bg · str(13)=text — **bg==fg ⇒ transparent** | variable (min 13) |
| 18 | DRAWIMAGE | s0,s1=x,y · u2=center(0/1) · str(12)=path | variable (min 12) |
| 19 | DRAWPIXEL | s0,s1=x,y · c2=color | 9 |
| 20/21 | FASTVLINE / FASTHLINE | s0,s1 · s2=len · c3=color | 11 |
| 99 | SCREEN_INFO | u0=width · u1=height · p[7]=rotation | 8 |

**Buffer:** tanpa PSRAM `MAX_LOG_ENTRIES=40`, `MAX_LOG_SIZE=64`; PSRAM 64/128. Ring buffer —
entry lama tertimpa.

**Peran pasca-keputusan arsitektur (2026-12-25):** mirror = debug/fallback + WebUI navigator.
UI primer = render native app dari `optionsJSON`. App decoder: `BruceStreamParser.kt`
(wire split) + `DrawOp.kt` (payload decode per fn).

---

## 8. Keyboard bridge

Globals (`main.cpp` / `globals.h`): `keyboardActive`, `keyboardTitle`, `keyboardMaxSize`,
`keyboardMask` (→ field `keyboard` di optionsJSON); `serialKbText`, `serialKbReady`,
`serialKbCancel` (→ dari app).

**Flow:**
1. Firmware buka keyboard on-screen (mykeyboard) → `keyboardActive=true` → optionsJSON bawa
   `keyboard:{active:true,...}`.
2. App render text field phone keyboard (lebih enak dari D-pad).
3. App kirim `kb send <text>` (OK/inject) atau `kb cancel` (ESC) — di-intercept
   `handleSerialCommands` **sebelum** CLI parse (tanpa echo/backToMenu), fw balas `# `.
4. Loop keyboard fw konsumsi `serialKbText/Cancel` (`serialKbReady` set terakhir) → keyboard tutup.

---

## 9. Flashing (subsystem terpisah)

- Protokol: **ESP ROM bootloader / SLIP** (esptool-compatible) — app `:core` module `esp/`:
  `EspLoader.kt`, `Slip.kt`, `FirmwareImage.kt`, `FirmwareDownloader.kt`, `BootSniffer.kt`.
- Image: `Bruce-hck.bin` = merged (bootloader@0x1000, partitions@0x8000,
  boot_app0@0xe000, app@0x10000) → flash di **0x0**; atau `firmware.bin` @ 0x10000.
- Partisi: `custom_4Mb_full.csv`. ROM sync 115200, runtime 460800.
- Board HCK: ESP32 DevKitC V4 (WROOM-32U, 4MB, tanpa PSRAM), `USE_DUMMY_TFT=1`.

---

## 10. Web UI (jalur debug tanpa app)

ESPAsyncWebServer (`src/core/wifi/webInterface.cpp`): `/`, `/login`, `/logout`,
`/theme.css`, `/index.css`, `/index.js`, `/systeminfo`, `/getscreen` (capture layar dari tft
log buat navigator web), `/rename`, … — session token via `bruceConfig.isValidWebUISession`.
Dipicu `webui` command / startup app `WebUI`.

---

## 11. Peta kode (dua repo)

| Concern | Firmware (`bbh-hck`) | App (`bbh-bruce-remote`) |
|---|---|---|
| CLI parse, prompt, echo, kb intercept | `src/core/serialcmds.cpp` | `BruceViewModel.kt` (sends) |
| Command registry | `src/core/serial_commands/cli.cpp` + `<grup>_commands.cpp` | — |
| optionsJSON build | `src/core/utils.cpp` `getOptionsJSON()` | `BruceMenu.kt` (extract/parse) |
| Menu render/select, `menuActive` | `src/core/display.cpp` `loopOptions()` | UI screens (Compose) |
| Line kinds / noise | prints di display/utils | `BruceMenu.kt` `BruceLines` |
| Screen mirror | `src/core/tftLogger/*`, `include/tftLogger.h` | `BruceStreamParser.kt`, `DrawOp.kt` |
| RAM trace | `src/core/ram_profile.*` | `RamLog.kt` |
| BLE feed | `src/modules/ble/ble_common.cpp` | `BleScan.kt` |
| Transport | `src/core/USBSerial/`, serialcmds task | `UsbSerialLink.kt`, `DesktopSerialLink.kt`, `SerialIo.kt`, `RxQueue.kt` |
| Flasher | (ROM SLIP target) | `esp/EspLoader.kt` dkk. |
| Banner boot | `src/main.cpp` (loop `USE_DUMMY_TFT`) | — |

---

## 12. Aturan perubahan protokol

1. **Ubah protokol = ubah spec dua sisi.** PR yang menyentuh semantics wire update file ini
   (bump version + changelog §13) DAN kode app di PR yang sama.
2. **FW tambah field** → app wajib tolerate (loose parse / nullable default) — backward compat.
3. **App tambah command** → CLI unknown = `[CLI] Result: FALSE` + help output (graceful, tidak crash).
4. **`tftFuncs` order frozen** — fn baru appended di akhir (99 = SCREEN_INFO sudah dipakai).
5. **Baud & framing tidak boleh berubah** tanpa bump major (app `LINK_BAUD` ikut).
6. Improvement items (non-breaking, belum implemented): escape JSON labels di FW; structured
   attack-progress events; WIDS probe feed; capture metadata (handshake/PMKID) — lihat
   `docs/ROADMAP.md`.

---

## 13. Changelog

- **v1.6 (2026-12-25)** — P2 wave 1: `karma respond [sec]` (F7 auto-responder — pin channel strongest-known-AP, wildcard probe di-respond SSID known pertama, dedup mac\|ssid 800ms, feed `KARMA resp`), sentry pcap-ng ring (F6 — SPIRAM 2MB/heap 64KB keep-most-recent, SHB + IDB DLT105 + PB, feed `SENTRY pcap`, export `/sentry.pcapng` di menu & CLI), `jam_auto [watch] [thr] [esc]` (F3 v2 — watch deauth/disassoc rate ch 1-11 dwell 100ms, trip >= thr -> burst Total Denial lalu resume, feed `JAM auto`). Menu BBH Tools +2 (Karma Responder, Auto Jam). Wire format lama utuh.

- **v1.5 (2026-12-25)** — marker `JOURNAL start/end` вокруг markdown report (app bisa
  kumpulkan report native); `PROFILE list/item` lines terdokumentasi (parser `profile list`).

- **v1.4 (2026-12-25)** — fase 3 BBH-FEATURES (FULL FITUR v1): `sentry <sec>` (F6, feed
  `SENTRY`, census `/sentry.json`), `karma add|del|list|clear` (F7, `/karma_known.json`,
  WIDS flag `known`), `journal report|tail` (F8, `/journal.jsonl` + markdown report).
  Journal hook: profile/jam/capture/wids/sentry events. Module: `bbh_sentry`,
  `bbh_karma`, `bbh_journal`.

- **v1.3 (2026-12-25)** — fase 2 BBH-FEATURES: `total_denial <sec>` (F3, feed `JAM`),
  `capture list|watch <n>|clear` (F4, feed `CAPTURE`, record `/captures.json`),
  Payload Manager += kategori `/BadUSB/<cat>/` + transport label dinamis (F5),
  push payload via `write <path> <size>` (sudah ada). Module: `bbh_jam`, `bbh_capture`.

- **v1.2 (2026-12-25)** — fase 1 BBH-FEATURES: CLI `wids scan|show|clear|dump` +
  `profile list|run` (`bbh_commands.cpp`), feed `PROFILE`/`WIDS` (§6b), menu BBH Tools
  +2 (WIDS Scan+Dump, Profiles), module `src/modules/bbh/` (bbh_wids + bbh_profiles).
  Wire format lama tidak berubah.

- **v1.0 (2026-12-25)** — spec initial dari audit penuh dua repo: fw `38d73b85` (baseline strip
- **v1.1 (2026-12-25)** — `badusb run_from_file/run_from_buffer` ungated di BBH HCK (fallback
  BLE HID); menu main tambah **BBH Tools** (Jam Suite + Payload Manager) — wire format tidak
  berubah, hanya daftar menu & command yang hidup. Audit base: fw `bb74623f` (merge Bruce dev).
  BBH HCK di atas Bruce 1.17), app `4752d7a`. Mencakup: transport, command reference
  (menu API + inventaris CLI), optionsJSON schema, line classification, RAMLOG, BLESCAN,
  screen mirror packet format, keyboard bridge, flashing, Web UI.