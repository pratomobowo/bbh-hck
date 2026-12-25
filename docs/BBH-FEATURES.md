# BBH HCK — Custom Features "Galak"

**Spec v0.1 · 2026-12-25 · Status: FULL FITUR v1 + P2 wave 1 (F3 jam_auto, F6 pcap-ng ring, F7 karma responder); smoke test hardware menunggu board**
Canonical: `bbh-hck/docs/BBH-FEATURES.md` · Mirror: `bbh-bruce-remote/docs/BBH-FEATURES.md`

> Bruce = arsenal. BBH HCK = arsenal + **orquestrasi** (combo jalan otomatis) +
> **awareness** (tahu siapa yang lewat & apa yang terjadi) + **bukti** (semua jadi report).
> "Galak" = damage lebih besar per menit engagement, dan rig-nya mikir sendiri.

---

## 0. Status pilar

| Pilar | Sudah ada (Bruce/HCK) | Custom BBH (doc ini) |
|---|---|---|
| WiFi attack | Arsenal penuh: deauth/beacon attack, evil portal, responder, karma, netcut, wifite/pixie dust, sniffer, channel+dual-band analyzer, SDR, scan hosts | F1 ProfileRunner, F2 WIDS, F3 Total Denial, F4 Capture Pipeline, F6 Spectrum Sentry |
| BT jamming | BLE_Suite (connection flood, adv spam, MITM, protocol fuzzer) + Jam Suite v1 (menu ✅) | F3 Total Denial (combo WiFi+BLE simultan + arbiter lite) |
| HID BadUSB | badusb_ble ducky (BLE HID ✅), CH9329 UART, CLI `badusb run_from_file` (BLE fallback ✅) | F5 Native Injector (XIAO USB HID native + kategori payload + app push) |
| Tools | **BBH Tools menu ✅** (Jam Suite v1, Payload Manager v1) | semua F di bawah nongkrong di menu ini |

---

## F1 — ProfileRunner (Attack Profiles) · P0

Satu profile JSON = satu sequence engagement penuh. Satu tombol = semua jalan.

```json
{
  "name": "sweep-kosan",
  "description": "Deauth top-3 + karma + portal + capture handshake",
  "steps": [
    {"do": "scan",         "duration_ms": 20000, "save": "targets"},
    {"do": "deauth_flood", "top": 3,             "from": "targets"},
    {"do": "karma_on",     "ssids": "known"},
    {"do": "portal",       "template": "captive"},
    {"do": "capture",      "type": "handshake",  "from": "targets", "save": "loot"},
    {"do": "report",       "format": "md"}
  ]
}
```

- Registry `do` = pembungkus fungsi existing (`scan`→WIDS/scan_hosts, `deauth_flood`→`deauthFloodAttack`, `karma_on`→karma_attack, `portal`→evil_portal, `capture`→`capture_handshake`, `report`→F8).
- Trigger: **BBH Tools → Profiles** (menu), CLI `profile run <name>`, tombol app (list profiles via feed protokol).
- Storage: `/profiles/*.json` di SD, atau PSRamFS (XIAO tanpa SD), atau app push `profile push <name>` (JSON via serial).
- Progress ke app (feed `PROFILE`, §9) → app render progress bar native per step.
- **Galak factor**: combo jalan tanpa ulur tangan; app bisa nonton live.

## F2 — WIDS "Who Is Dissin" · P0

Probe tracking pasif dari data sniffer — tabel "siapa yang lewat":

```json
{"mac": "AA:BB:CC:DD:EE:FF", "oui": "Apple", "rssi": -62, "count": 14,
 "first_seen_ms": 123456, "last_seen_ms": 999999,
 "ssids": ["iPhone-Bowo"], "type": "probe"}
```

Deteksi:
- **Rogue AP** — AP di luar known-list
- **Evil twin** — SSID sama, BSSID beda, RSSI lebih kuat
- **Deauth flood** — rate frame deauth di atas threshold per channel
- **Channel utilization** — persentase busy airtime

- UI: BBH Tools → WIDS (tabel live) + `wids dump <path>` (export JSON/CSV).
- Feed protokol: `WIDS dev\t<mac>\t<oui>\t<rssi>\t<count>\t<type>` (bentuk sama kayak BLESCAN — parser app tinggal duplikat pola).
- **Galak factor**: tahu target & konteks sebelum nyerang; bahan report.

## F3 — Total Denial (Jam Suite v2 + Radio Arbiter Lite) · P1

- v1 (✅ shipped): jam pilih manual.
- v2: **combo simultan** — `total_denial(duration_ms, wifi_mode, ble_mode)`:
  - BLE advertising jalan di host task NimBLE (background), WiFi injection di foreground loop → **keduanya jalan bareng** (coexistence ESP32).
  - **Arbiter lite**: kalau link app/WebUI aktif saat jam → time-slicing injection (mis. 90% jam / 10% uplink) biar app gak drop.
- `jam_auto`: escalation otomatis — jam detect (existing) detect flood → escalate ke total denial.
- **P2 wave 1 (✅)**: `jam_auto [watch] [thr] [esc]` / menu Jam Suite "Auto Jam" — hop ch 1-11 (dwell 100ms) hitung deauth+disassoc; rate >= thr (default 10/s) → burst `totalDenial(esc)` lalu resume watch; feed `JAM auto` + journal.
- **Galak factor**: senyap 2.4GHz on-demand, link tetap hidup.

## F4 — Capture → Crack → Report Pipeline · P1

- Capture terstruktur (metadata lengkap, bukan file nyasar):

```json
{"file": "/captures/sweep-kosan/CafeWiFi_aaCCDD.ch1.hc22000",
 "ssid": "CafeWiFi", "bssid": "AA:CC:DD:EE:FF", "channel": 1, "rssi": -55,
 "type": "handshake", "captured_ms": 1735123200, "status": "pending"}
```

- `capture watch` mode: auto-save tiap handshake/PMKID + feed `CAPTURE saved <path> <type> <ssid>` → notif app.
- Upload opsional: `captureUploadUrl` (config) → server hashcat → `CAPTURE result <path> <status>` → notif app ("cracked: <pass>").
- **Galak factor**: loop crack tanpa laptop — rig nangkep, server nangkar, HP notif.

## F5 — Native Injector (BadUSB++) · P1 (butuh XIAO)

- XIAO `USB_as_HID=1` → ducky jalan di **USB HID native** (`hid_usb`) — tanpa CH9329, tanpa pairing BLE buat inject.
- **Kategori payload** (dunia badusb-xiao): `recon / loot / stealth / exec / chaos / exfil / demo` → `payload run <kategori>/<nama>`.
- **App push**: `payload push <nama>` + isi via serial → PSRamFS `/tmpramfile` → run (tanpa SD).
- Payload Manager v1 (✅) dapat **pemilih transport**: USB native (XIAO) / BLE / CH9329 — auto-detect.
- **Galak factor**: inject HID sambil WiFi jamming (jalur radio beda — simultan beneran).

## F6 — Spectrum Sentry (Channel-Hop + PCAP-ng) · P2 (XIAO PSRAM)

- Monitor mode hopping semua channel, ring buffer di PSRAM (8MB → ~40 detik full-capture pcap-ng, configurable).
- `sentry start [duration_ms]` / `sentry export <path>` (pcap-ng via chunk serial atau download WebUI).
- **Galak factor**: nangkep yang dilewatkan monitor single-channel.
- **P2 wave 1 (✅)**: ring buffer keep-most-recent (coba SPIRAM 2MB, fallback heap 64KB) + `exportPcapNg` — SHB + IDB per-channel (DLT 105, snaplen 512, if_tsprec=µs) + PB; auto-export `/sentry.pcapng` di menu & CLI `sentry <sec>`; feed `SENTRY pcap`. Deviasi spec: ring bukan full-capture 40s — frame lama di-overwrite (counter dropped).

## F7 — Karma Deep · P2

- Known-SSID list **persisten di NVS**: respond probe request apa pun buat SSID known (gaya certkiller) → HP target auto-connect.
- `karma known add|remove|list`; counter respond (existing `ssidResponseCount`) → statistik WIDS.
- **P2 wave 1 (✅)**: auto-responder `karma respond [sec]` / menu BBH Tools "Karma Responder" — pin channel strongest-known-AP (fallback strongest-any → ch1), respond probe SSID known (wildcard → SSID known pertama), dedup mac\|ssid 800ms, BSSID = softAP's; feed `KARMA resp` + counter total + journal.

## F8 — Engagement Journal · P2

- Timeline semua kegiatan rig: profile runs, attacks, captures, WIDS detections, jam sessions → `/journal/*.jsonl`.
- `journal report [md|html]` → engagement log gaya **hack-jurnal** → export via app/WebUI/serial.
- **Galak factor**: bukti engagement buat report/lab — nyambung ke dunia SOC/hack-jurnal.

---

## 9. Protocol additions (fw → app)

Semua feed baru = **baris teks** (wire sama, parser toleran — pola NOISE/LineKind §4 PROTOCOL.md):

| Feed | Format | Dipakai |
|---|---|---|
| `PROFILE` | `PROFILE step=<i>/<n> do=<name> state=<running\|done\|failed>` | F1 progress UI |
| `WIDS` | `WIDS dev\t<mac>\t<oui>\t<rssi>\t<count>\t<type>` | F2 tabel |
| `CAPTURE` | `CAPTURE saved <path> <type> <ssid>` / `CAPTURE result <path> <status>` | F4 notif |
| `JAM` | `JAM state=<idle\|wifi\|ble\|combo> remaining=<ms>` | F3 UI |
| `JOURNAL` | `JOURNAL event <ts> <kind> <detail>` | F8 timeline |

CLI baru: `profile list|run|push`, `wids dump`, `total_denial`, `capture watch`,
`payload run|push`, `sentry start|export`, `karma known ...`, `journal report`.

Tiap feature ship → **PROTOCOL.md bump** (v1.2, v1.3, ...) — aturan §12 tetap.

## 10. Matriks board

| Feature | DevKitC `hck` (4MB, no PSRAM) | XIAO `hck-xiao` (8MB+8MB PSRAM) |
|---|---|---|
| Profiles/WIDS/Journal | ✅ storage SD | ✅ SD ekspansi **atau** PSRamFS |
| Total Denial | ✅ | ✅ |
| Native USB HID | ❌ (BLE/CH9329 fallback) | ✅ native |
| Payload app push | ⚠️ via SD temp (`run_from_buffer` butuh PSRamFS → gagal di DevKitC) | ✅ PSRamFS |
| Spectrum Sentry buffer | ⚠️ kecil (heap 320KB) | ✅ PSRAM 8MB (~40s pcap-ng) |

## 11. Urutan bangun

- **Fase 1 (P0)**: F1 ProfileRunner + F2 WIDS → engine fw + feeds protokol + UI app (tombol profile, tabel WIDS). Foundation: semua fitur lain ngandelin registry step + tabel WIDS.
- **Fase 2 (P1)**: F3 Total Denial + F4 Pipeline + F5 Native Injector (pas XIAO datang).
- **Fase 3 (P2)**: F6 Sentry + F7 Karma Deep + F8 Journal.

Tiap fase = firmware + app + bump PROTOCOL + update status doc ini.

## 12. Open questions (buat Bowo)

1. **Capture upload server** — endpoint `usbypkp.ac.id`? Auth token?
2. **Format report** — markdown (hack-jurnal), HTML, atau dua-duanya?
3. **Profile storage default** — SD? Library di app (push ke device)?
4. **SD ekspansi XIAO** — jadi beli, atau XIAO living from PSRamFS doang?