<p align="center">
  <img src="docs/image/brand-banner.png" alt="QtScrcpy Plus by xDiego1st" width="100%" />
</p>

<p align="center">
  <a href="https://github.com/xDiego1st/QtScrcpy-Plus/releases/latest">
    <img src="https://img.shields.io/github/v/release/xDiego1st/QtScrcpy-Plus?style=for-the-badge&color=38BDF8&label=Release" alt="Latest Release" />
  </a>
  <img src="https://img.shields.io/badge/macOS-Apple%20Silicon%20Metal-34D399?style=for-the-badge&logo=apple&logoColor=white" alt="macOS Apple Silicon" />
  <img src="https://img.shields.io/badge/Android-8.0%20%E2%80%93%2016%2B-34D399?style=for-the-badge&logo=android&logoColor=white" alt="Android Companion" />
  <img src="https://img.shields.io/badge/C%2B%2B17%20%2F%20Qt6-Native%20All--in--One-0EA5E9?style=for-the-badge&logo=qt&logoColor=white" alt="Qt6 Native" />
  <img src="https://img.shields.io/badge/License-Apache%202.0-64748B?style=for-the-badge" alt="License" />
</p>

# QtScrcpy Plus • by xDiego1st

**QtScrcpy Plus** adalah ekosistem **All-in-One Low-Latency Android Gaming Mirror, Native Mouse Macro Studio, & Live Keymap Companion HUD** yang menyatukan seluruh kebutuhan gaming Android-ke-Desktop ke dalam **satu aplikasi native C++/Qt6** — dilengkapi **6 tab terstruktur (`General | Display | Keymap | Mobile | Macro | Advanced`)**, **Manajer Tombol Keymap + Interactive 16:9 Phone Screen Radar**, serta **Hybrid Mouse Macro (Direct Touch + macOS Quartz CGEventTap Fusion)**.

> **Dokumen Spesifikasi Lengkap:** Baca [Product Requirements Document (PRD) — `docs/PRD.md`](docs/PRD.md).

---

## Mengapa QtScrcpy Plus?

| Sebelumnya (3 Aplikasi Terpisah) | **QtScrcpy Plus v1.2.0 (All-in-One Native)** |
| :--- | :--- |
| QtScrcpy standar + `nrtui` Python TUI terpisah + skrip `sync_overlay.py` terpisah | **Satu aplikasi native C++/Qt6** dengan 6 tab bersih: **`General \| Display \| Keymap \| Mobile \| Macro \| Advanced`** |
| Macro kursor macOS sering macet/sub-pixel truncation atau bentrok dengan mode `~` | **Hybrid Mouse Macro Engine**: otomatis *Direct 0-Latency Touch* di dalam mode `~` HP & **macOS Quartz `CursorFusionState` + `CGEventTap` Fusion** di luar mode `~` + tombol uji **`🎯 Test Kursor`** |
| Mengedit koordinat keymap harus menebak angka `(X, Y)` di JSON | **Manajer Tombol Keymap Studio + Interactive 16:9 Phone Screen Radar**: cari, filter tipe, duplikat, dan klik/geser langsung di layar mini 16:9 |
| Auto-install APK kadang memaksa unduh tanpa diminta | **Opt-In Companion Installer (Default OFF)**: tidak pernah auto-download/install tanpa izin, tetapi otomatis menyambungkan **USB Sync (`:27199`)** bila Companion sudah terpasang di HP |

---

## Arsitektur Ekosistem Terpadu

```mermaid
flowchart LR
    subgraph Desktop["QtScrcpy Plus Desktop (C++17 / Qt6 Native)"]
        UI["Main Studio Hub & Cyber Cyan Theme"]
        NR["Native NRTUI v2 No-Recoil Studio"]
        ICG["InputConvertGame (0-Latency Touch-Delta)"]
        OSB["Native OverlaySyncBridge (TCP 27199)"]
        CI["Smart CompanionInstaller (GitHub OTA + Bundled APK)"]
        HUD["In-Game Tactical Mini-HUD"]
    end

    subgraph GitHub["GitHub Releases (xDiego1st/QtScrcpy-Plus)"]
        REL["Latest Release Assets (.dmg / .zip / .apk)"]
    end

    subgraph Android["QtScrcpy Plus Companion (com.qtscrcpy.plus.companion)"]
        AUI["Branded Pro Dashboard (ID/EN + Health Pills)"]
        SVC["OverlayService (HUD Keymap + Live Editor + Recoil Pill)"]
        SCR["scrcpy-server (H.264 Stream & Multi-Touch)"]
    end

    REL -->|"HTTPS Auto-Download APK"| CI
    CI -->|"adb install -r -g + appops allow"| SVC
    UI --> NR
    NR -->|"Sub-Pixel Direct Delta"| ICG
    NR --> HUD
    ICG -->|"ControlMsg Socket"| SCR
    OSB <-->|"ADB Tunnel :27199 (Cursor + 2-Way JSON + Recoil Status)"| SVC
    AUI --> SVC
```

---

## Fitur Utama

### 1. Low-Latency Gaming Mirror & Input Engine
- **Apple Silicon Hardware Acceleration (`VideoToolbox + Metal`)**: Dekode H.264 langsung di GPU dengan beban CPU mendekati 0% dan latensi ultra-rendah.
- **Preset 1-Klik `⚡ Mode HP` (Realtime 0-Latency)**: Menyetel `1280 Touch-Grid • 100 Kbps • 30 FPS • Show FPS OFF` untuk pemain yang bermain sambil melihat layar HP asli (bandwidth USB super ringan, respon sentuhan instan).
- **Preset `HD 1080p`**: Menyetel `1080p • 4 Mbps • 60 FPS` untuk mirroring tajam di layar monitor/MacBook.
- **Universal All-Keys, All-Mouse & Scroll Wheel Engine (`v1.1.0`)**:
  - Mendukung **seluruh tombol keyboard** (`A–Z`, `0–9`, `F1–F24`, seluruh simbol, navigasi, numpad, serta ergonomika otomatis tombol fisik `Control` macOS & `Return`/`Numpad Enter`).
  - Mendukung **seluruh tombol mouse (`LMB`, `RMB`, `MMB`, `MB4`–`MB24`)** untuk semua jenis aksi (`Tap`, `Double Tap`, `Multi-Tap`, `Swipe/Drag`, `Toggle Cursor`).
  - Mendukung **Scroll Wheel (`WheelUp`, `WheelDown`, `WheelLeft`, `WheelRight`)** dengan anti-spam debounce 45ms dan namespace multi-touch ID bebas tabrakan.
  - **Manajer Tombol Keymap Universal di Desktop** (tab *Emulator Pro*): tambah, edit, rebind, atau hapus tombol apa pun langsung dari Desktop dengan tombol **🎯 Rekam Tombol (Press Any Key / Mouse / Scroll)**.
- **Perbaikan C++ Native `InputConvertGame`**:
  - **WASD 0-Drift Straight Lock**: Melepas tombol A/D saat masih menahan W/S tidak lagi membuat karakter berjalan serong.
  - **Kamera 360° Smooth & Auto Re-Anchor**: Sapuan kamera bebas tanpa mentok di tepi layar dengan re-anchor cepat 8ms di koridor kanan layar yang aman.
  - **Raw Relative Mouse Lock (`CocoaMouseTap`)** + pelindung penuh `Cmd+Key` di seluruh tombol gameplay agar shortcut macOS tidak memicu Hide/Minimize saat bermain.
- **6 Tema Studio**: Termasuk tema default signature **`QtScrcpy Plus (Cyber Cyan)`**, *Midnight Neon*, *Obsidian Emerald*, *Crimson Carbon*, *Nord Frost*, dan *macOS Light*.

### 2. Built-in Mouse Macro Studio (Tab `Macro` — Native C++/Qt6)
Seluruh kemampuan macro mouse kini tertanam rapi di tab **`Macro`** (`General | Display | Keymap | Mobile | Macro | Advanced`):
- **Akses Cepat Mouse Macro**:
  - **Studio Header Badge (`⚡ Mouse Macro: STANDBY/ARMED`)** & **Tab `Macro`**.
  - **macOS Top Menu Bar (`Mouse Macro`)**: Buka Tab Mouse Macro (`Cmd+Shift+R`), Pop-Out Jendela Mengambang (`Cmd+Option+R`), Arm/Disarm (`F1`), Cycle Scope (`F9`), dan Toggle Mini-HUD.
  - **Jendela Pop-Out Mengambang (*Always-on-Top*)**: Lepaskan panel Mouse Macro menjadi jendela terpisah di samping layar game dan kembalikan kapan saja ke tab **`Macro`** dengan **`↙ Dock to Tab`**.
  - **Toolbar Samping Jendela Mirror (`🎯 Crosshair`)** & **Menu System Tray**: Klik untuk membuka Pop-Out Mouse Macro, atau `Shift + Klik` untuk toggle Arm/Disarm secara instan.
- **Hybrid Engine (`Auto Hybrid` Default + `Direct Touch Only` + `macOS Quartz Cursor`)**:
  - Di dalam mode `~` HP: memakai **Direct 0-Latency Touch-Delta Injection** langsung ke jari kamera Android.
  - Di luar mode `~` (atau saat memilih **`macOS Quartz Cursor`**): memakai **C++ `CursorFusionState` + Single-Writer `CGEventTap` (`QOS_CLASS_USER_INTERACTIVE`) + `CGWarpMouseCursorPosition`** bebas *sub-pixel truncation* (0.5pt Retina) lengkap dengan tombol diagnostik 1-klik **`🎯 Test Kursor (+25px)`**.
- **Default Siap Pakai (`v1.2.0`)**: Backend **`Auto Hybrid`**, Trigger **`Hold RMB + LMB (ADS + Fire)`**, Mini-HUD default **OFF**, dan kompatibel 100% dengan `~/.config/nrtui/settings.json`.
- **Auto-Link Keymap ↔ Recoil Preset**: Kaitkan profil keymap (mis. `gameforpeace.json`) dengan preset senjata favorit sehingga otomatis aktif bersamaan.
- **Multi-Stage Spray Curve Editor**: Tabel multi-stage (`Duration ms`, `Offset X`, `Offset Y`, `Delay ms`) + 4 template instan (*Linear Pull*, *Vertical Ramp (AR)*, *Heavy AK 7-Shape*, *Sustained LMG*).
- **Precision Controls & Universal Key/Mouse Recorder (`v1.1.0`)**: `Trigger Modes` lengkap (`ADS + Fire`, `LMB`, `RMB`, `MMB`, `MB4`, `MB5`, **`Custom Key / Mouse Button`**, **`ADS + Custom Key/Mouse`**, `Always`), **Per-Preset Direct Weapon Hotkey**, dan **1-Click Press-Any-Key/Mouse Recorder** untuk semua Global Hotkeys (mendukung 100+ keycode keyboard + `MB1–MB27`), plus `Scope Multipliers` (`1x`–`6x`), `Global Sens` (`0.1×`–`5.0×`), `Micro-Step Smoothing (1x–8x)`, `Start Delay`, `Max Burst Cap`, dan `Humanize Jitter (X, Y, Timing %)`.
- **2D Spray Trajectory Visualizer & Interactive Test Pad**: Kanvas vektor real-time yang membandingkan pola prediksi multi-stage vs jejak burst aktif lengkap dengan tombol **Hold to Simulate Fire**.
- **In-Game Tactical Mini-HUD**: Pill status semi-transparan non-interaktif di sudut jendela mirror **dan tersinkronisasi langsung ke layar HP** (`⚡ ARMED • M416 • 3x • 320px/s`).

### 3. QtScrcpy Plus Companion (Android) & Auto-ADB Installer
- **Auto-Download & Auto-Install saat ADB Terhubung**:
  ```mermaid
  sequenceDiagram
      participant Phone as Android (USB ADB)
      participant App as QtScrcpy Plus Desktop
      participant GH as GitHub Releases
      participant Local as Bundled APK Fallback

      Phone->>App: Perangkat Terdeteksi / Start Server
      App->>Phone: Cek com.qtscrcpy.plus.companion & versionCode
      alt Belum Terpasang atau Lawas
          App->>GH: Cek rilis terbaru (QtScrcpy-Plus-Companion.apk)
          alt Online
              GH-->>App: Download APK + Progress Bar
          else Offline
              Local-->>App: Gunakan APK Bawaan App
          end
          App->>Phone: adb install -r -g QtScrcpy-Plus-Companion.apk
          App->>Phone: adb shell appops set ... SYSTEM_ALERT_WINDOW allow
          App->>Phone: Start Foreground OverlayService
      end
      App->>Phone: adb forward tcp:27199 & Live 2-Way Sync
  ```
- **Desain Profesional Baru (`com.qtscrcpy.plus.companion` v1.1.0)**:
  - Identitas visual **QtScrcpy Plus • by xDiego1st** (Cyber Cyan & Neon Emerald, Adaptive Launcher Icon, switch bahasa instan **ID / EN**).
  - **System Health Strip**: Indikator langsung *Overlay Permission*, *Notifications*, *TCP :27199*, dan *Recoil Engine Link*.
  - **Live Touch Keymap Editor Universal di Layar HP (`v1.1.0`)**:
    - **Katalog Penuh Semua Tombol Berkategori** (`Mouse & Wheel`, `Huruf A–Z`, `Angka 0–9`, `F1–F12`, `Mod & Nav`, `Simbol`) — tidak lagi terbatas 24 tombol!
    - **4 Mode Aksi**: `Tap`, `2× Tap`, `Swipe/Drag`, dan `Toggle Kursor`.
    - **⇄ Ganti Key Instan** pada tombol yang sudah ada & **🎯 Tangkap Tombol PC/Mac** (tekan tombol keyboard/mouse/scroll apa saja di Desktop untuk langsung mengirim kodenya ke HUD HP via TCP `27199`).
    - Dilengkapi **Snap-to-Grid**, **Alignment Guides**, **↶ Undo** (20 langkah), *Fine Nudge* 4-arah, dan 4 tema visual badge (*Neon Ring*, *Glass Pill*, *Minimal*, *Emerald*).
  - **Kursor Mouse USB Otomatis Sembunyi**: Tampil mulus di layar HP saat navigasi menu/lobby dan langsung menghilang begitu masuk mode FPS `~`.
  - **Pembersih Otomatis Versi Lama**: Mendeteksi paket legacy `com.qtscrcpy.keymapoverlay` dan menyediakan tombol hapus 1-klik.

---

## Unduh & Instalasi Cepat (Quick Start)

### 1. Download Release Resmi
Unduh paket rilis terbaru dari halaman **[GitHub Releases](https://github.com/xDiego1st/QtScrcpy-Plus/releases/latest)**:

| File Rilis | Platform | Keterangan |
| :--- | :--- | :--- |
| **`QtScrcpy-Plus-v1.2.0-macOS-arm64.dmg`** | macOS Apple Silicon (M1/M2/M3/M4) | Installer DMG siap pakai (sudah berisi bundled Companion APK & Qt6) |
| **`QtScrcpy-Plus-v1.2.0-macOS-arm64.zip`** | macOS Apple Silicon | Arsip portable `QtScrcpyPlus.app` |
| **`QtScrcpy-Plus-Companion.apk`** | Android 8.0 – 16+ | Aplikasi Companion Android v1.1.0 (install 1-klik dari tab `Mobile`) |
| **`SHA256SUMS.txt`** | Semua Platform | Checksum verifikasi integritas file |

### 2. Instalasi di macOS
1. Buka `QtScrcpy-Plus-v1.2.0-macOS-arm64.dmg` lalu seret **`QtScrcpyPlus.app`** ke folder **`Applications`** (hapus versi sebelumnya terlebih dahulu).
2. Karena aplikasi ditandatangani dengan *ad-hoc signature* (open-source tanpa sertifikat berbayar Apple Developer), jalankan sekali perintah berikut di Terminal jika macOS Gatekeeper memunculkan peringatan:
   ```bash
   xattr -dr com.apple.quarantine "/Applications/QtScrcpyPlus.app"
   ```
3. Jalankan **QtScrcpy Plus** dari Launchpad / Applications.

### 3. Mulai Bermain dalam 30 Detik
1. Aktifkan **USB Debugging** di HP Android lalu colokkan kabel USB ke Mac/PC.
2. Klik **Refresh Devices** atau **USB Connect** — **QtScrcpy Plus** otomatis mendeteksi perangkat Anda, mengunduh & memasang **QtScrcpy Plus Companion** ke HP, memberikan izin overlay otomatis, dan membuka tunnel sinkronisasi `TCP :27199`.
3. Pilih profil keymap (mis. `gameforpeace.json`) dan tekan **▶ Start Server**.
4. Tekan **`~` (Tilde)** untuk masuk mode kamera 360° + WASD.
5. Tekan **`F1`** untuk mengaktifkan (**ARM**) **No-Recoil Studio**, dan tekan **`✎ Edit`** di layar HP kapan saja untuk menyesuaikan posisi tombol langsung di atas game!

---

## Daftar Shortcut & Hotkey

| Shortcut | Fungsi |
| :--- | :--- |
| **`~` (Tilde)** | Toggle Mode Kamera FPS 360° & Kontrol Keyboard WASD |
| **`Cmd + Shift + R`** | Buka Tab **Mouse Macro** |
| **`Cmd + Option + R`** | Pop-Out / Dock Jendela **Mouse Macro Mengambang (Always-on-Top)** |
| **`F1`** | **Arm / Disarm** Mouse Macro |
| **`F7` / `F8`** | Pindah ke Preset Senjata Berikutnya / Sebelumnya |
| **`F9`** | Cycle Scope Multiplier (`1x` → `2x` → `3x` → `4x` → `6x`) |
| **`-` / `=`** | Fine-tune Vertical Pull (`±0.10`, tahan **`Shift`** untuk langkah mikro `±0.01`) |
| **`Ctrl + F`** | Toggle Fullscreen Mirror Window |
| **`Ctrl + G`** | Sesuaikan Rasio Aspek Jendela |
| **`Ctrl + W`** | Hapus Pinggiran Hitam (Fit Window) |
| **`Ctrl + H` / `Ctrl + B`** | Android Home / Back |
| **`Ctrl + O` / `Ctrl + Shift + O`** | Matikan / Nyalakan Layar HP |

---

## Build dari Source Code

### Prasyarat (macOS Apple Silicon)
- Xcode Command Line Tools (`clang++` C++17)
- Homebrew: `brew install cmake qt`
- Android SDK (`build-tools` + `platforms/android-35` atau `android-36`) + JDK 11+ (`javac` & `keytool`)
- Python 3 + PyObjC (untuk generator ikon opsional)

### Build Satu Perintah (Desktop + Android APK + DMG + ZIP + SHA256)
```bash
git clone https://github.com/xDiego1st/QtScrcpy-Plus.git
cd QtScrcpy-Plus
bash scripts/build_all_release.sh
```
Seluruh hasil build siap distribusi akan tersimpan rapi di `dist/v1.2.0/`.

### Build Aplikasi Android Companion Saja
```bash
bash android-companion/build_companion_apk.sh
# Output: android-companion/dist/QtScrcpy-Plus-Companion.apk
```

---

## Struktur Proyek

```text
QtScrcpy-Plus/
├── QtScrcpy/
│   ├── QtScrcpyCore/        # Core C++/Qt scrcpy + WASD 0-drift + 360° Camera + Recoil Hook
│   ├── recoil/              # Native C++/Qt6 NRTUI v2 Engine, Config Store, 2D Canvas & Studio UI
│   ├── companion/           # Smart OTA/ADB CompanionInstaller & Native OverlaySyncBridge (:27199)
│   ├── ui/                  # Main Studio Hub, ThemeManager (6 Themes), VideoForm Mini-HUD
│   ├── render/              # Apple Silicon VideoToolbox + Metal & OpenGL YUV Renderers
│   └── res/                 # Brand Icons (.icns, .ico, logo.png), QSS & Resources
├── android-companion/       # QtScrcpy Plus Companion Android App (com.qtscrcpy.plus.companion)
│   ├── src/com/qtscrcpy/plus/companion/
│   ├── res/                 # Adaptive Launcher Icons & Resources
│   └── build_companion_apk.sh
├── keymap/                  # Default Game Keymap Profiles (.json)
├── scripts/                 # Brand Icon Generator & All-in-One Release Pipeline
└── docs/                    # PRD.md, Build Notes & Visual Assets
```

---

## Troubleshooting

- **macOS menampilkan *"QtScrcpyPlus is damaged"* atau diblokir Gatekeeper:**
  Jalankan `xattr -dr com.apple.quarantine "/Applications/QtScrcpyPlus.app"` di Terminal lalu buka ulang.
- **Izin Overlay di HP Xiaomi (HyperOS/MIUI) / Realme / Vivo belum aktif otomatis:**
  Aktifkan opsi **"USB Debugging (Security settings)"** di *Developer Options* agar `adb install` & `appops set SYSTEM_ALERT_WINDOW allow` diizinkan, atau buka aplikasi **QtScrcpy Plus** di HP lalu ketuk banner **Buka Pengaturan Izin**.
- **Paket overlay lama (`com.qtscrcpy.keymapoverlay`) masih tampil bersamaan:**
  Di tab **Emulator Pro** pada **QtScrcpy Plus**, tombol merah **Hapus Overlay Lama (v2.1)** akan muncul otomatis untuk membersihkannya dalam satu klik.

---

## Lisensi & Kredit

- Dikembangkan dan di-rebrand sebagai **QtScrcpy Plus • by xDiego1st**.
- Dibangun di atas proyek open-source [barry-ran/QtScrcpy](https://github.com/barry-ran/QtScrcpy) (Apache-2.0) dan [Genymobile/scrcpy](https://github.com/Genymobile/scrcpy) (Apache-2.0).
- Modul *No-Recoil Studio* terinspirasi dan kompatibel penuh dengan format konfigurasi `nrtui` v2 (`~/.config/nrtui/settings.json`).
