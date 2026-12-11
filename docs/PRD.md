# Product Requirements Document (PRD): QtScrcpy Plus Ecosystem v1.0.0

> [!IMPORTANT]
> **Identitas Produk:** **QtScrcpy Plus • by xDiego1st**  
> **Repository Target:** `https://github.com/xDiego1st/QtScrcpy-Plus` (**Public**)  
> **Platform Rilis:** Desktop App (**QtScrcpy Plus** — macOS ARM64 Native Bundle `.dmg` / `.zip` + Cross-Platform CMake Source) & Android App (**QtScrcpy Plus Companion** — `com.qtscrcpy.plus.companion` Signed Release `.apk`).

---

## 1. Ringkasan Eksekutif & Visi Produk

Sebelumnya, ekosistem gaming low-latency Android-ke-Desktop ini terpecah menjadi **tiga aplikasi/proses terpisah**:
1. **QtScrcpy-src** — Aplikasi desktop C++/Qt6 mirroring & keymap FPS (VideoToolbox+Metal, WASD 0-drift, kamera 360°).
2. **nrtui** — Aplikasi terminal Python Textual TUI terpisah untuk *No-Recoil Compensation*, preset senjata, multi-stage spray curve, dan global hotkeys.
3. **qtscrcpy-overlay** — Aplikasi Android overlay (`com.qtscrcpy.keymapoverlay`) yang masih membutuhkan skrip Python terpisah (`sync_overlay.py`) serta instalasi manual lewat terminal ADB.

**QtScrcpy Plus v1.0.0** menyatukan seluruh komponen tersebut menjadi **satu ekosistem All-in-One profesional** di bawah brand **QtScrcpy Plus • by xDiego1st**:
- **Zero External Scripts:** Seluruh engine **NRTUI v2 No-Recoil Studio** dan **USB Overlay Sync Bridge (TCP `27199`)** dibangun ulang secara **native di dalam C++/Qt6**, sehingga pengguna cukup membuka satu aplikasi **QtScrcpy Plus**.
- **Zero-Touch Android Companion Onboarding:** Saat perangkat Android terhubung ke ADB dan belum memiliki aplikasi **QtScrcpy Plus Companion** (atau versinya lawas), aplikasi desktop otomatis mendeteksi, mengunduh `.apk` terbaru langsung dari **GitHub Releases** (dengan fallback `.apk` bawaan di dalam bundle saat offline), menginstal via `adb install -r -g`, memberikan izin `SYSTEM_ALERT_WINDOW` ("Tampilkan di atas aplikasi lain") secara otomatis via `appops`, dan menjalankan layanan overlay.
- **Professional Unified Branding:** Rebranding menyeluruh dengan palet khas **Cyber Cyan (`#38BDF8`) & Neon Emerald (`#34D399`)**, ikon vektor baru yang seragam di Desktop & Android, serta desain ulang aplikasi Android **QtScrcpy Plus Companion** yang modern, rapi, dan informatif.

---

## 2. Arsitektur Ekosistem Terpadu

```mermaid
flowchart LR
    subgraph Desktop["QtScrcpy Plus Desktop (C++17 / Qt6 Native)"]
        UI["Main Studio Hub & Theme Engine"]
        NR["Native NRTUI Recoil Studio\n(Multi-Stage + 2D Trajectory + Test Pad)"]
        ICG["InputConvertGame Core\n(0-Latency Direct Touch-Delta Recoil)"]
        OSB["Native OverlaySyncBridge\n(Auto adb forward + 120Hz Cursor & 2-Way Keymap)"]
        CI["Smart CompanionInstaller\n(GitHub Releases OTA + Offline Fallback + Auto-Permission)"]
        HUD["In-Game Tactical Mini-HUD\n(Floating Status Pill on Mirror Window)"]
    end

    subgraph GitHub["GitHub Public (xDiego1st/QtScrcpy-Plus)"]
        REL["GitHub Releases API\n(QtScrcpy-Plus.dmg/zip + Companion.apk)"]
    end

    subgraph Android["QtScrcpy Plus Companion (com.qtscrcpy.plus.companion)"]
        AUI["Branded Pro Dashboard Activity\n(Glass Cards + Health Pills + Quick Controls)"]
        SVC["OverlayService (TCP :27199)\n(HUD Keymap + Live Touch Editor + Recoil Badge)"]
        SCR["scrcpy-server\n(Video Stream + Multi-Touch Injection)"]
    end

    REL -->|"HTTPS Auto-Download APK"| CI
    CI -->|"adb install -r -g + appops allow"| SVC
    UI --> NR
    NR -->|"Direct In-Process Sub-Pixel Delta"| ICG
    NR --> HUD
    ICG -->|"ControlMsg Socket"| SCR
    OSB <-->|"ADB Tunnel TCP 27199\n(Cursor + 2-Way JSON + Recoil Telemetry)"| SVC
    AUI --> SVC
```

---

## 3. Identitas Brand & Sistem Desain ("Brand Kita")

| Elemen Brand | Spesifikasi |
| :--- | :--- |
| **Nama Produk Utama** | **QtScrcpy Plus** |
| **Signature Brand** | **QtScrcpy Plus • by xDiego1st** |
| **Nama Aplikasi Android** | **QtScrcpy Plus Companion** |
| **Android Package ID** | `com.qtscrcpy.plus.companion` (`versionCode = 100`, `versionName = "1.0.0"`) |
| **macOS Bundle ID** | `dev.xdiego1st.qtscrcpyplus` (`QtScrcpyPlus.app`, Display Name: `QtScrcpy Plus`) |
| **Palet Warna Utama** | Background Obsidian `#0B0F17`, Surface Card `#131A28`, Border `#24324A`, Primary Accent **Cyber Cyan** `#38BDF8`, Secondary Accent **Neon Emerald** `#34D399`, Armed/Alert **Tactical Amber** `#FBBF24`, Firing/Danger **Crimson Pulse** `#F43F5E` |
| **Tema Desktop Bawaan** | **QtScrcpy Plus (Cyber Cyan)** sebagai tema utama default di samping 5 tema lainnya |
| **Aset Ikon Seragam** | Ikon vektor geometris modern (squircle obsidian, frame/layar neon cyan-emerald, crosshair/play presisi, aksen `+`) di `.icns`, `.ico`, `logo.png`, dan Adaptive Launcher Icon Android |

---

## 4. Kebutuhan Fungsional Detail (Functional Requirements)

### FR-01: Rebranding Menyeluruh ke QtScrcpy Plus
1. Mengubah nama proyek executable/bundle, window title, header Studio bar, tray tooltip, `Info_Mac.plist.in`, `QtScrcpyPlus.rc`, dan konfigurasi default menjadi **QtScrcpy Plus • by xDiego1st**.
2. Migrasi data otomatis saat pertama kali dibuka dari direktori legacy `QtScrcpy` agar pengguna tidak kehilangan keymap atau konfigurasi lama, serta kompatibilitas 100% dengan `~/.config/nrtui/settings.json`.
3. Dialog **About & Update Center** untuk cek versi & pembaruan rilis GitHub secara langsung.

### FR-02: Native NRTUI v2 No-Recoil Studio di Dalam QtScrcpy Plus (C++/Qt6)
1. **Engine Kompensasi Presisi Tinggi (`RecoilEngine` C++ Native)**:
   - Loop presisi 2ms (`Qt::PreciseTimer` + monotonic `QElapsedTimer`) dengan akumulator sub-piksel floating-point (`offset_x`, `offset_y`, `delay_ms`, `smoothing` `1x`–`8x`).
   - **Direct Touch-Delta Mode (0-Latency, Zero Permission)**: Menyuntikkan delta recoil langsung ke akumulator sentuhan kamera di `InputConvertGame` saat mode `~` aktif.
   - **Dry-Run Simulation Mode**: Pengujian aman pada *Interactive Test Pad*.
   - **Trigger Modes**: `ADS + Fire (RMB + LMB)`, `LMB Only`, `RMB Only`, `MB4`, `MB5`, `Always (Test)`.
   - **Multi-Stage Spray Curve**: Editor tabel multi-stage lengkap dengan 4 template instan (*Linear Pull*, *Vertical Ramp (AR)*, *Heavy AK 7-Shape*, *Sustained LMG*).
   - **Humanize & Timing**: `Start Delay (ms)`, `Max Burst Duration (ms)`, `Humanize Jitter (X, Y, Timing %)`, `Scope Multipliers (1x–6x)`, dan `Global Sensitivity (0.1×–5.0×)`.
2. **Preset Armory & Auto-Link Keymap ↔ Recoil Preset**:
   - Baca/tulis `~/.config/nrtui/settings.json` v2 (dan auto-migrasi v1) dengan pencarian, kategori, favorit (`★`), CRUD penuh, Import/Export JSON, serta fitur **Auto-Link Keymap ↔ Preset** saat berpindah profil keymap.
3. **Visualisasi 2D Spray Trajectory & Test Pad (`SprayCanvasWidget` QPainter)**:
   - Kanvas anti-aliased real-time membandingkan prediksi kurva multi-stage vs jejak tembakan live + tombol *Hold to Simulate Fire*.
4. **Global & In-Game Hotkeys**:
   - `F1` Arm/Disarm, `F7`/`F8` Next/Prev Preset, `F9` Cycle Scope, `-`/`=` Fine-tune vertical pull (±0.10 / Shift ±0.01).

### FR-03: In-Game Tactical Mini-HUD (Desktop & Android Sync)
1. **Mini-HUD di `VideoForm`**: Pill semi-transparan non-interaktif (`WA_TransparentForMouseEvents`) di sudut layar mirror menampilkan status (`STANDBY`/`ARMED`/`FIRING`), preset, scope, dan pull rate.
2. **Tactical Recoil Pill di Android Companion**: Sinkronisasi real-time via TCP `27199` (`R` packet) agar pengguna *Mode Layar HP* tetap melihat status recoil aktif di layar HP.

### FR-04: Mekanisme Auto-Download, Auto-Install & Auto-Permission Companion APK via ADB
```mermaid
sequenceDiagram
    participant Phone as Android Device (ADB)
    participant App as QtScrcpy Plus Desktop
    participant GH as GitHub Releases (xDiego1st/QtScrcpy-Plus)
    participant Bundle as Local Bundled APK Fallback

    Phone->>App: Perangkat Terdeteksi / Start Server
    App->>Phone: adb shell dumpsys package com.qtscrcpy.plus.companion
    alt Belum Terpasang atau Versi Lebih Lama
        App->>GH: GET /releases/latest (cari QtScrcpy-Plus-Companion.apk)
        alt Online & Asset Tersedia
            GH-->>App: Download APK ke Cache + Progress Bar UI
        else Offline / Gagal Unduh
            Bundle-->>App: Gunakan Bundled Companion APK bawaan App
        end
        App->>Phone: adb install -r -g QtScrcpy-Plus-Companion.apk
        App->>Phone: adb shell appops set com.qtscrcpy.plus.companion SYSTEM_ALERT_WINDOW allow
        App->>Phone: adb shell am start-foreground-service com.qtscrcpy.plus.companion/.OverlayService
        Phone-->>App: Companion Siap & Terhubung ke Port 27199
    else Sudah Terpasang & Versi Terbaru
        App->>Phone: Pastikan OverlayService aktif & sambungkan TCP 27199
    end
```
- Mendukung toggle Auto-Install, progress bar real-time, hybrid OTA GitHub Releases + offline bundled APK fallback, auto-grant `SYSTEM_ALERT_WINDOW` & `POST_NOTIFICATIONS`, serta deteksi pembersihan paket lawas `com.qtscrcpy.keymapoverlay`.

### FR-05: Native USB Overlay Sync Bridge (`OverlaySyncBridge` C++/Qt6)
- Otomatis menjalankan `adb forward tcp:27199 tcp:27199`, streaming kursor 60–120Hz (otomatis tersembunyi saat mode `~`), sinkronisasi JSON keymap 2-arah instan (tanpa izin Accessibility macOS), dan broadcast telemetry recoil ke HP.

### FR-06: Desain Ulang Profesional Android App (`QtScrcpy Plus Companion`)
- Dashboard modern beraksen Cyber Cyan & Emerald (`QtScrcpy Plus • by xDiego1st`), switch bahasa **ID / EN**, *System Health Strip*, 4-tile telemetry (termasuk Recoil Engine status), *Tactical Recoil HUD Pill*, 4 gaya badge (*Neon Ring*, *Glass Pill*, *Minimal*, *Emerald Tactical*), serta Live Keymap Editor dengan **Snap-to-Grid**, **Alignment Guides**, dan **Undo**.

### FR-07: Fitur Tambahan Ekosistem
- **Connection & Input Doctor**: Diagnostik cepat ADB, status Companion APK, tunnel TCP `27199`, dan akselerasi mouse macOS linear `1:1`.
- **Automated All-in-One Build Pipeline**: `scripts/build_all_release.sh` untuk membuild ikon, APK Android, bundle macOS ARM64 signed, `.dmg`, `.zip`, dan `SHA256SUMS.txt`.

### FR-08: Repository GitHub, README Detail & Rilis Resmi `v1.0.0`
- Monorepo publik `https://github.com/xDiego1st/QtScrcpy-Plus` dengan `QtScrcpyCore` terintegrasi penuh, `android-companion/`, `README.md` lengkap, dan GitHub Release `v1.0.0` berisi `.dmg`, `.zip`, `QtScrcpy-Plus-Companion.apk`, `QtScrcpy-Plus-Companion-v1.0.0.apk`, dan `SHA256SUMS.txt`.

---

## 5. Spesifikasi Protokol Sinkronisasi Desktop ↔ Android (TCP Port `27199` v3)

| Arah | Format Pesan Baris (`\n`) | Fungsi |
| :--- | :--- | :--- |
| Desktop → Android | `P` | Ping & permintaan ukuran layar + rotasi |
| Android → Desktop | `PONG <width> <height> <rotation>` | Dimensi fisik layar & rotasi (`0..3`) |
| Desktop → Android | `C <normX> <normY> <active>` | Koordinat kursor ternormalisasi (`0..1`) dan visibilitas (`0` saat `~`) |
| Desktop → Android | `K <base64_json>` | Push payload JSON keymap aktif ke HP |
| Desktop → Android | `PROFILES <active.json> <csv_list>` | Daftar seluruh file profil keymap |
| Desktop → Android | `R <state> <scope> <pullY> <preset_b64>` | **v3:** Broadcast status No-Recoil Studio real-time untuk Tactical Recoil Pill di HP |
| Desktop → Android | `E <0\|1>` / `L <0\|1>` / `V <0\|1>` | Toggle Edit Mode, Layout Visibility, dan Cursor Visibility |
| Android → Desktop | `SAVE_B64 <base64_json>` | Simpan hasil edit posisi tombol di layar HP langsung ke Desktop & auto-apply |
| Desktop → Android | `SAVED AUTO_APPLIED` | Konfirmasi penyimpanan & penerapan instan di Desktop |
| Android → Desktop | `SWITCH_PROFILE <filename.json>` | Ganti profil keymap aktif di Desktop dari HP |
| Android → Desktop | `CAPTURE_KEY_REQ` | **v1.1.0:** Meminta Desktop menangkap tombol keyboard/mouse/scroll fisik berikutnya |
| Desktop → Android | `CAPTURED_KEY <rawKey> <shortLabel>` | **v1.1.0:** Mengirim hasil tangkapan tombol fisik ke Live Editor Android untuk tambah/rebind |
| Android → Desktop | `SYNC_REQ` | Meminta pengiriman ulang profil & keymap aktif |

---

## 6. Target Non-Fungsional & Kriteria Keberhasilan

- **Latensi Injeksi Recoil:** `< 0.2 ms` overhead CPU, `0` drift kursor sistem.
- **Onboarding Companion APK:** `< 5 detik` dari ADB terhubung hingga Companion terpasang, izin overlay aktif, dan HUD tersambung.
- **Ukuran & Kualitas Binary:** APK Android `< 250 KB` tanpa dependency eksternal; macOS `.app` ARM64 self-contained dan lulus `codesign --verify --deep --strict`.
- **Kompatibilitas Preset:** 100% file `~/.config/nrtui/settings.json` terbaca & tersimpan utuh.
