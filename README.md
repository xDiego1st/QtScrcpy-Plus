<p align="center">
  <img src="docs/image/brand-banner.png" alt="QtScrcpy Plus v1.4.0 by xDiego1st" width="100%" />
</p>

<p align="center">
  <a href="https://github.com/xDiego1st/QtScrcpy-Plus/releases/latest">
    <img src="https://img.shields.io/github/v/release/xDiego1st/QtScrcpy-Plus?style=for-the-badge&color=38BDF8&label=Release" alt="Latest Release" />
  </a>
  <img src="https://img.shields.io/badge/macOS-Apple%20Silicon%20Metal-34D399?style=for-the-badge&logo=apple&logoColor=white" alt="macOS Apple Silicon" />
  <img src="https://img.shields.io/badge/Android-8.0%20%E2%80%93%2016%2B-34D399?style=for-the-badge&logo=android&logoColor=white" alt="Android Companion" />
  <img src="https://img.shields.io/badge/UI-Bahasa%20Indonesia%20%E2%86%94%20English%20Live-0EA5E9?style=for-the-badge" alt="Live Bilingual UI" />
  <img src="https://img.shields.io/badge/C%2B%2B17%20%2F%20Qt6-Native%20All--in--One-0EA5E9?style=for-the-badge&logo=qt&logoColor=white" alt="Qt6 Native" />
  <img src="https://img.shields.io/badge/License-Apache%202.0-64748B?style=for-the-badge" alt="License" />
</p>

# QtScrcpy Plus • by xDiego1st

**QtScrcpy Plus** adalah ekosistem **All-in-One Low-Latency Android Gaming Mirror, Hybrid Mouse Macro Studio, Mode Tanpa-Video / Hanya-Kontrol, & Live Keymap Companion HUD** yang menyatukan seluruh kebutuhan gaming Android-ke-Desktop ke dalam **satu aplikasi native C++/Qt6** — kini hadir dengan **Bahasa Indonesia bawaan (`id_ID`) + peralihan bahasa *live 0-restart* ke `English`**, **6 tab terstruktur (`Umum | Tampilan | Keymap | Mobile | Macro | Lanjutan`)**, **Manajer Tombol Keymap + Radar Layar Interaktif 16:9**, **Mode Tanpa-Video / Hanya-Kontrol (`video=false`)**, serta **Hybrid Mouse Macro (`Direct Touch` + `macOS Quartz CGEventTap Fusion`)**.

> **Dokumen Spesifikasi Lengkap:** Baca [Product Requirements Document (PRD) — `docs/PRD.md`](docs/PRD.md).

---

## Mengapa QtScrcpy Plus `v1.4.0`?

| Sebelumnya (3 Aplikasi Terpisah) | **QtScrcpy Plus v1.4.0 (All-in-One Native)** |
| :--- | :--- |
| QtScrcpy standar + `nrtui` Python TUI terpisah + skrip `sync_overlay.py` terpisah | **Satu aplikasi native C++/Qt6** dengan 6 tab bersih: **`Umum \| Tampilan \| Keymap \| Mobile \| Macro \| Lanjutan`** |
| Main sambil melihat layar HP tetap membebani encoder video HP & GPU Mac | **Mode Tanpa-Video / Hanya-Kontrol (`v1.3.0+`)**: kirim `video=false`, **0% beban video/GPU**, ambil resolusi `wm size` sekali di awal untuk akurasi Keymap 1:1, dan tampilkan jendela kontrol kosong ringan |
| Bahasa antarmuka tercampur antara Indonesia & Inggris dan opsi Bahasa tidak bereaksi | **Lokalisasi Penuh Live 0-Restart (`v1.4.0`)**: default **Bahasa Indonesia (`id_ID`)** konsisten 100%, dapat beralih ke **`English`** atau **`Otomatis`** seketika (`<5ms`) tanpa restart |
| Macro kursor macOS sering macet / *sub-pixel truncation* atau bentrok dengan mode `~` | **Hybrid Mouse Macro Engine**: otomatis *Direct 0-Latency Touch* di dalam mode `~` HP & **macOS Quartz `CursorFusionState` + `CGEventTap` Fusion** di luar mode `~` + tombol **`🎯 Uji Kursor`** |
| Mengedit koordinat keymap harus menebak angka `(X, Y)` di JSON | **Manajer Tombol Keymap Studio + Radar Layar Interaktif 16:9**: cari, filter tipe, duplikat, rekam tombol universal, dan klik/geser langsung di layar mini 16:9 |
| Auto-install APK kadang memaksa unduh tanpa diminta | **Opt-In Companion Installer (Bawaan OFF)**: tidak pernah mengunduh/memasang APK tanpa izin, tetapi tetap menyambungkan **USB Sync (`:27199`)** otomatis bila Companion sudah terpasang di HP |

---

## Galeri Tampilan Studio (`v1.4.0`)

### 1. Studio Hub Utama — Tab `Umum` (Bawaan Bahasa Indonesia)
Preset 1-klik (`Mode Layar HP 0-Latensi 100 Kbps` & `Mode HD 1080p`), 6 tema Studio, toggle opsional **Mode Tanpa-Video / Hanya-Kontrol**, penerusan audio `sndcpy`, perekaman layar, dan sidebar kiri bersih (`Koneksi Cepat`, `Perangkat USB`, `Koneksi Wi-Fi`, `Log Aktivitas`).

<p align="center">
  <img src="docs/image/studio-umum-id.png" alt="QtScrcpy Plus v1.4.0 — Studio Hub Utama Tab Umum (Bahasa Indonesia)" width="100%" />
</p>

### 2. Manajer Tombol Keymap & Radar Layar Interaktif 16:9 — Tab `Keymap`
Kelola profil `gameforpeace.json` secara visual: pencarian instan, filter tipe (`● Tap`, `◎ 2× Tap`, `↗ Geser/Drag`, `⇄ Alihkan Kursor`), perekam tombol universal (`Keyboard`, `MB1–MB24`, `Scroll Wheel`), klik/geser langsung di **Radar Layar 16:9**, dan kalibrasi sensitivitas Kamera 360°, WASD, serta **Linear 1:1 Mouse macOS**.

<p align="center">
  <img src="docs/image/studio-keymap-radar.png" alt="QtScrcpy Plus v1.4.0 — Manajer Tombol Keymap dan Radar Layar Interaktif 16:9" width="100%" />
</p>

### 3. Built-in Mouse Macro Studio — Tab `Macro`
Gudang Preset senjata, mode backend **`Otomatis Hibrida (Direct Touch + macOS Quartz)`**, pengaturan presisi (`Tarikan Vertikal/Horizontal`, `Jeda Tick`, `Penghalusan 1–8x`, `Variasi Acak`), **Editor Kurva Multi-Tahap**, **Visualisasi Lintasan Spray 2D & Area Uji**, tombol **`🎯 Uji Kursor`**, dan mode jendela **`Pop-Out`** mengambang.

<p align="center">
  <img src="docs/image/studio-mouse-macro.png" alt="QtScrcpy Plus v1.4.0 — Built-in Mouse Macro Studio dan Visualisasi Spray 2D" width="100%" />
</p>

### 4. Companion APK Manager & Live HUD Controls — Tab `Mobile`
Pantau status koneksi secara langsung lewat **Connection Doctor** (`ADB`, `Companion`, `USB Sync :27199`), kelola instalasi **Companion APK** (*Opt-In / Bawaan Manual*), aktifkan **Edit Tata Letak Langsung di Layar HP**, **Tangkap Tombol Mac → Kirim ke HP**, dan toggle **Show Taps**.

<p align="center">
  <img src="docs/image/studio-mobile-companion.png" alt="QtScrcpy Plus v1.4.0 — Tab Mobile Companion HUD dan Connection Doctor" width="100%" />
</p>

### 5. Lokalisasi Penuh Live 0-Restart (`Bahasa Indonesia` ↔ `English`)
Ubah pilihan **Bahasa Aplikasi** di tab **`Lanjutan` (`Advanced`)** antara **`Bahasa Indonesia (Bawaan)`**, **`English`**, dan **`Otomatis (Ikuti Sistem)`** — seluruh antarmuka (6 tab, sidebar, radar, Mouse Macro, toolbar, menu bar macOS, tray, hingga jendela kontrol) langsung berubah seketika tanpa perlu restart.

<table>
  <tr>
    <td align="center" width="50%">
      <strong>Tab <code>Lanjutan</code> — Bahasa Indonesia (Bawaan)</strong><br/><br/>
      <img src="docs/image/studio-lanjutan-i18n.png" alt="Tab Lanjutan — Pengaturan Bahasa Live Indonesia" width="100%" />
    </td>
    <td align="center" width="50%">
      <strong>Live 0-Restart Switch — English Mode</strong><br/><br/>
      <img src="docs/image/studio-general-en.png" alt="Live 0-Restart English Mode — General Tab" width="100%" />
    </td>
  </tr>
</table>

### 6. Mode Tanpa-Video / Hanya-Kontrol (`No-Video / Control-Only Mode`)
Saat opsi **`⚡ Mode Tanpa-Video / Hanya-Kontrol`** diaktifkan pada tab **`Umum`**, encoding & stream video dari HP dimatikan (`video=false`), resolusi fisik layar HP diambil sekali via `adb shell wm size`, dan macOS menampilkan jendela kontrol ringan berpresisi sentuhan 1:1 — tekan **`~`** untuk mengunci mouse/WASD atau **`Ctrl + Shift + R`** untuk membalik orientasi kanvas *Lanskap ↔ Potret*.

<p align="center">
  <img src="docs/image/no-video-control-window.png" alt="QtScrcpy Plus v1.4.0 — Jendela Mode Tanpa-Video / Hanya-Kontrol" width="88%" />
</p>

---

## Arsitektur Ekosistem Terpadu

```mermaid
flowchart LR
    subgraph Desktop["QtScrcpy Plus Desktop v1.4.0 (C++17 / Qt6 Native)"]
        UI["Main Studio Hub (6 Tabs • Cyber Cyan • Live ID/EN AppI18n)"]
        MM["Built-in Mouse Macro Studio (Auto Hybrid + Quartz Fusion)"]
        ICG["InputConvertGame (0-Latency Touch-Delta & 1:1 No-Video Grid)"]
        OSB["Native OverlaySyncBridge (TCP 27199)"]
        CI["Opt-In CompanionInstaller (1-Click GitHub OTA + Bundled APK)"]
        HUD["In-Game Tactical Mini-HUD & BlankControlSurface"]
    end

    subgraph GitHub["GitHub Releases (xDiego1st/QtScrcpy-Plus)"]
        REL["Latest Release Assets (.dmg / .zip / .apk / SHA256)"]
    end

    subgraph Android["QtScrcpy Plus Companion (com.qtscrcpy.plus.companion)"]
        AUI["Branded Pro Dashboard (ID/EN + Health Pills)"]
        SVC["OverlayService (HUD Keymap + Live Editor + Macro Pill)"]
        SCR["scrcpy-server 4.1 (H.264 Stream atau Control-Only video=false)"]
    end

    REL -->|"HTTPS Download APK (1-Click / Opt-In)"| CI
    CI -->|"adb install -r -g + appops allow"| SVC
    UI --> MM
    MM -->|"Sub-Pixel Direct Delta"| ICG
    MM --> HUD
    ICG -->|"ControlMsg Socket"| SCR
    OSB <-->|"ADB Tunnel :27199 (Cursor + 2-Way JSON + Macro Status)"| SVC
    AUI --> SVC
```

---

## Fitur Utama

### 1. Low-Latency Gaming Mirror & Universal Input Engine
- **Apple Silicon Hardware Acceleration (`VideoToolbox + Metal`)**: Dekode H.264 langsung di GPU dengan beban CPU mendekati 0% dan latensi ultra-rendah.
- **Preset 1-Klik `⚡ Mode Layar HP (0-Latensi 100 Kbps)`**: Menyetel `1280 Touch-Grid • 100 Kbps • 30 FPS • VideoToolbox + Metal • Overlay FPS OFF` untuk pemain yang bermain sambil melihat layar HP asli.
- **Preset `🖥 Mode HD 1080p`**: Menyetel `1080p • 4 Mbps • 60 FPS` untuk mirroring tajam di layar monitor/MacBook.
- **Universal All-Keys, All-Mouse & Scroll Wheel Engine**:
  - Mendukung **seluruh tombol keyboard** (`A–Z`, `0–9`, `F1–F24`, seluruh simbol, navigasi, numpad, serta ergonomika otomatis tombol fisik `Control` macOS & `Return`/`Numpad Enter`).
  - Mendukung **seluruh tombol mouse (`LMB`, `RMB`, `MMB`, `MB4`–`MB24`)** untuk semua jenis aksi (`Tap`, `2× Tap`, `Swipe/Drag`, `Toggle Kursor`).
  - Mendukung **Scroll Wheel (`WheelUp`, `WheelDown`, `WheelLeft`, `WheelRight`)** dengan anti-spam debounce 45ms dan namespace multi-touch ID bebas tabrakan.
  - **Manajer Tombol Keymap & Radar Layar 16:9** (tab **`Keymap`**): tambah, edit, duplikat, filter, rebind dengan **🎯 Rekam Tombol**, atau geser langsung koordinat tombol pada kanvas 16:9.
- **Perbaikan C++ Native `InputConvertGame`**:
  - **WASD 0-Drift Straight Lock**: Melepas tombol A/D saat masih menahan W/S tidak lagi membuat karakter berjalan serong.
  - **Kamera 360° Smooth & Auto Re-Anchor**: Sapuan kamera bebas tanpa mentok di tepi layar dengan re-anchor cepat 8ms di koridor kanan layar yang aman.
  - **Raw Relative Mouse Lock (`CocoaMouseTap`)** + pelindung penuh `Cmd+Key` di seluruh tombol gameplay agar shortcut macOS tidak memicu Hide/Minimize saat bermain.
- **6 Tema Studio**: Termasuk tema bawaan **`QtScrcpy Plus (Cyber Cyan)`**, *Midnight Neon*, *Obsidian Emerald*, *Crimson Carbon*, *Nord Frost*, dan *macOS Light*.

### 2. Mode Tanpa-Video / Hanya-Kontrol (`No-Video / Control-Only Mode` — `v1.3.0`+)
Fitur opsional di tab **`Umum`** (bawaan **OFF**) khusus untuk pemain yang hanya melihat layar fisik HP dan menginginkan **0% beban encoding video HP & GPU Mac**:
- **Matikan Stream Video di HP**: Mengirim `video=false audio=false` ke `scrcpy-server 4.1`, menggunakan satu *control socket* TCP berlatensi rendah, serta melewati `VTDecoder`/`Decoder`, `Demuxer`, dan `Recorder`.
- **Deteksi Resolusi 1:1 Sekali di Awal**: Membaca `adb shell wm size` (`Override size` > `Physical size`) + orientasi layar aktif sekali sebelum sesi dimulai (tanpa polling ADB berkala), sehingga pemetaan Keymap 1:1 tetap presisi penuh tanpa frame video.
- **Jendela Kontrol Kosong Ringan (`BlankControlSurface`)**: Pure-`QPainter` tanpa tekstur GPU/timer latar belakang — mempertahankan fokus keyboard, kunci mouse `~` (`CocoaMouseTap`), Keymap WASD + Kamera 360°, **Mouse Macro**, dan **USB Sync (`:27199`)**, lengkap dengan shortcut **`Ctrl + Shift + R`** untuk membalik kanvas *Lanskap ↔ Potret* dalam `0ms`.

### 3. Lokalisasi Penuh Live 0-Restart (`v1.4.0`)
- **Bawaan Bahasa Indonesia (`id_ID`)**: Seluruh antarmuka secara bawaan tampil dalam Bahasa Indonesia yang bersih, konsisten, dan natural (migrasi otomatis satu kali dari konfigurasi lama).
- **Peralihan Instan Tanpa Restart**: Pilih **`Bahasa Indonesia (Bawaan)`**, **`English`**, atau **`Otomatis (Ikuti Sistem)`** di tab **`Lanjutan` (`Advanced`)** → engine `AppI18n` langsung memperbarui seluruh tab, sidebar, tooltip, Radar 16:9, Mouse Macro Studio, jendela Pop-Out, kanvas No-Video, toolbar samping, menu bar global macOS, System Tray, dan dialog Tentang secara *real-time* sekaligus menyimpan pilihan ke `config.ini`.

### 4. Built-in Mouse Macro Studio (Tab `Macro` — Native C++/Qt6)
Seluruh kemampuan macro mouse tertanam rapi di tab **`Macro`**:
- **Akses Cepat Mouse Macro**:
  - **Badge Header Studio (`⚡ Mouse Macro: STANDBY/ARMED`)** & **Tab `Macro`**.
  - **Menu Bar Atas macOS (`Mouse Macro`)**: Buka Tab Mouse Macro (`Cmd+Shift+R`), Pop-Out Jendela Mengambang (`Cmd+Option+R`), Aktifkan/Nonaktifkan (`F1`), Ganti Scope (`F9`), dan Toggle Mini-HUD.
  - **Jendela Pop-Out Mengambang (*Always-on-Top*)**: Lepaskan panel Mouse Macro menjadi jendela terpisah di samping layar game dan kembalikan kapan saja ke tab **`Macro`** dengan **`↙ Kembalikan ke Tab Utama`**.
  - **Toolbar Samping Jendela Mirror (`🎯 Crosshair`)** & **Menu System Tray**: Klik untuk membuka Pop-Out Mouse Macro, atau `Shift + Klik` untuk toggle Aktif/Nonaktif secara instan.
- **Hybrid Engine (`Otomatis Hibrida` Bawaan + `Direct Touch` + `macOS Quartz Cursor`)**:
  - Di dalam mode `~` HP: memakai **Direct 0-Latency Touch-Delta Injection** langsung ke jari kamera Android.
  - Di luar mode `~` (atau saat memilih **`macOS Quartz Cursor`**): memakai **C++ `CursorFusionState` + Single-Writer `CGEventTap` (`QOS_CLASS_USER_INTERACTIVE`) + `CGWarpMouseCursorPosition`** bebas *sub-pixel truncation* (0.5pt Retina) lengkap dengan tombol diagnostik 1-klik **`🎯 Uji Kursor`**.
- **Default Siap Pakai**: Backend **`Otomatis Hibrida`**, Pemicu **`Tahan RMB + LMB (ADS + Tembak)`**, Mini-HUD bawaan **OFF**, dan kompatibel 100% dengan `~/.config/nrtui/settings.json`.
- **Auto-Link Keymap ↔ Preset Senjata**, **Editor Kurva Multi-Tahap** (+ 4 template instan), **Perekam Tombol Universal** (`MB1–MB27` & 100+ keycode), **Visualisasi Lintasan Spray 2D + Area Uji**, serta **Mini-HUD Taktis** yang tersinkronisasi ke layar HP.

### 5. QtScrcpy Plus Companion (Android) & Opt-In ADB Installer (Tab `Mobile`)
- **Opt-In Companion Installer (Bawaan Manual / OFF)**:
  ```mermaid
  sequenceDiagram
      participant Phone as Android (USB ADB)
      participant App as QtScrcpy Plus Desktop
      participant GH as GitHub Releases
      participant Local as Bundled APK Fallback

      Phone->>App: Perangkat Terdeteksi / Mulai Mirror
      App->>Phone: Cek com.qtscrcpy.plus.companion & versionCode
      alt Klik "Unduh & Pasang" di Tab Mobile (atau Auto-Install ON)
          App->>GH: Cek rilis terbaru (QtScrcpy-Plus-Companion.apk)
          alt Online
              GH-->>App: Unduh APK + Progress Bar
          else Offline
              Local-->>App: Gunakan APK Bawaan App
          end
          App->>Phone: adb install -r -g QtScrcpy-Plus-Companion.apk
          App->>Phone: adb shell appops set ... SYSTEM_ALERT_WINDOW allow
          App->>Phone: Start Foreground OverlayService
      end
      alt Companion Sudah Terpasang di HP
          App->>Phone: adb forward tcp:27199 & Live 2-Way Sync Otomatis
      end
  ```
- **Desain Profesional (`com.qtscrcpy.plus.companion` v1.1.0)**:
  - Identitas visual **QtScrcpy Plus • by xDiego1st** (Cyber Cyan & Neon Emerald, Adaptive Launcher Icon, switch bahasa **ID / EN**).
  - **System Health Strip**: Indikator langsung *Overlay Permission*, *Notifications*, *TCP :27199*, dan *Macro Engine Link*.
  - **Live Touch Keymap Editor Universal di Layar HP**: Katalog penuh semua tombol berkategori, 4 mode aksi (`Tap`, `2× Tap`, `Swipe/Drag`, `Toggle Kursor`), **⇄ Ganti Key Instan**, **🎯 Tangkap Tombol Mac → Kirim ke HP**, *Snap-to-Grid*, *Alignment Guides*, **↶ Undo** (20 langkah), *Fine Nudge* 4-arah, dan 4 tema visual badge.
  - **Kursor Mouse USB Otomatis Sembunyi** saat masuk mode FPS `~` & **Pembersih Otomatis Overlay Lama (`v2.1`)** 1-klik di tab **`Mobile`**.

---

## Unduh & Instalasi Cepat (Quick Start)

### 1. Download Release Resmi (`v1.4.0`)
Unduh paket rilis terbaru dari halaman **[GitHub Releases](https://github.com/xDiego1st/QtScrcpy-Plus/releases/latest)**:

| File Rilis | Platform | Keterangan |
| :--- | :--- | :--- |
| **`QtScrcpy-Plus-v1.4.0-macOS-arm64.dmg`** | macOS Apple Silicon (M1/M2/M3/M4) | Installer DMG siap pakai (sudah berisi bundled Companion APK & Qt6) |
| **`QtScrcpy-Plus-v1.4.0-macOS-arm64.zip`** | macOS Apple Silicon | Arsip portable `QtScrcpyPlus.app` |
| **`QtScrcpy-Plus-Companion.apk`** | Android 8.0 – 16+ | Aplikasi Companion Android v1.1.0 (install 1-klik dari tab `Mobile`) |
| **`QtScrcpy-Plus-Companion-v1.4.0.apk`** | Android 8.0 – 16+ | Salinan APK bertag versi rilis `v1.4.0` |
| **`SHA256SUMS.txt`** | Semua Platform | Checksum verifikasi integritas file |

### 2. Instalasi Bersih di macOS
1. Tutup dan hapus versi `QtScrcpy.app` / `QtScrcpyPlus.app` sebelumnya dari folder **`Applications`**.
2. Buka `QtScrcpy-Plus-v1.4.0-macOS-arm64.dmg` lalu seret **`QtScrcpyPlus.app`** ke folder **`Applications`**.
3. Karena aplikasi ditandatangani dengan *ad-hoc signature* (open-source tanpa sertifikat berbayar Apple Developer), jalankan sekali perintah berikut di Terminal jika macOS Gatekeeper memunculkan peringatan:
   ```bash
   xattr -dr com.apple.quarantine "/Applications/QtScrcpyPlus.app"
   ```
4. Jalankan **QtScrcpy Plus** dari Launchpad / Applications (otomatis tampil dalam **Bahasa Indonesia** — bisa diubah ke **English** kapan saja di tab **`Lanjutan`** tanpa restart).

### 3. Mulai Bermain dalam 30 Detik
1. Aktifkan **USB Debugging** di HP Android lalu colokkan kabel USB ke Mac.
2. Klik **`⚡ Koneksi USB`** atau pilih serial di **Perangkat USB** → pilih profil keymap (`gameforpeace.json` di tab **`Keymap`**) → tekan **`▶ Mulai Mirror`** (atau centang **`⚡ Mode Tanpa-Video / Hanya-Kontrol`** di tab **`Umum`** lalu tekan **`▶ Mulai Kontrol (Tanpa Video)`** untuk 0% beban video!).
3. *(Opsional)* Untuk overlay HUD langsung di layar HP, buka tab **`Mobile`** dan klik **`⬇ Unduh & Pasang Companion APK`** (bila sudah terpasang, layanan USB Sync `:27199` otomatis tersambung setiap kali mulai sesi).
4. Tekan **`~` (Tilde)** pada jendela mirror/kontrol untuk masuk mode kamera 360° + WASD.
5. Tekan **`F1`** untuk mengaktifkan (**ARM**) **Mouse Macro**, dan gunakan **`✎ Edit Tata Letak Langsung`** di layar HP atau **Radar Layar 16:9** kapan saja untuk menyesuaikan posisi tombol!

---

## Daftar Shortcut & Hotkey

| Shortcut | Fungsi |
| :--- | :--- |
| **`~` (Tilde)** | Toggle Mode Kamera FPS 360° & Kontrol Keyboard WASD |
| **`Ctrl + Shift + R`** *(Jendela Tanpa-Video)* | Balik Orientasi Kanvas Blank Control Window (*Lanskap ↔ Potret*) secara instan |
| **`Cmd + Shift + R`** | Buka Tab **Mouse Macro** |
| **`Cmd + Option + R`** | Pop-Out / Kembalikan Jendela **Mouse Macro Mengambang (Always-on-Top)** |
| **`F1`** | **Aktifkan / Nonaktifkan (Arm / Disarm)** Mouse Macro |
| **`F7` / `F8`** | Pindah ke Preset Senjata Berikutnya / Sebelumnya |
| **`F9`** | Ganti Pengali Scope (`1x` → `2x` → `3x` → `4x` → `6x`) |
| **`-` / `=`** | Atur Halus Tarikan Vertikal (`±0.10`, tahan **`Shift`** untuk langkah mikro `±0.01`) |
| **`Ctrl + F`** | Toggle Layar Penuh Jendela Mirror |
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
- Python 3 + PyObjC (untuk generator ikon & banner)

### Build Satu Perintah (Desktop + Android APK + DMG + ZIP + SHA256)
```bash
git clone https://github.com/xDiego1st/QtScrcpy-Plus.git
cd QtScrcpy-Plus
bash scripts/build_all_release.sh
```
Seluruh hasil build siap distribusi akan tersimpan rapi di `dist/v1.4.0/`.

### Instalasi Bersih ke `/Applications` di MacBook
```bash
bash scripts/install_to_mac.sh
```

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
│   ├── QtScrcpyCore/        # Core C++/Qt scrcpy + No-Video Control-Only + WASD 0-drift + 360° Camera
│   ├── recoil/              # Built-in C++/Qt6 Mouse Macro Engine, Quartz Fusion, 2D Canvas & Studio UI
│   ├── companion/           # Opt-In OTA/ADB CompanionInstaller & Native OverlaySyncBridge (:27199)
│   ├── ui/                  # 6-Tab Studio Hub, ThemeManager (6 Themes), 16:9 Radar, BlankControlSurface
│   ├── util/                # Config Manager & AppI18n Live 0-Restart Localization Engine (ID ↔ EN)
│   ├── render/              # Apple Silicon VideoToolbox + Metal & OpenGL YUV Renderers
│   └── res/                 # Brand Icons (.icns, .ico, logo.png), QSS & Resources
├── android-companion/       # QtScrcpy Plus Companion Android App (com.qtscrcpy.plus.companion)
│   ├── src/com/qtscrcpy/plus/companion/
│   ├── res/                 # Adaptive Launcher Icons & Resources
│   └── build_companion_apk.sh
├── keymap/                  # Default Game Keymap Profile (gameforpeace.json)
├── scripts/                 # Dynamic Brand Icon/Banner Generator, Clean Mac Installer & Release Pipeline
└── docs/                    # PRD.md, Build Notes & Real v1.4.0 Studio Screenshots (docs/image/)
```

---

## Riwayat Rilis Singkat

- **`v1.4.0`**: **Lokalisasi Penuh Live 0-Restart** dengan bawaan **Bahasa Indonesia (`id_ID`)**, peralihan instan **`Bahasa Indonesia` ↔ `English` ↔ `Otomatis`** di tab **`Lanjutan`**, konsistensi bahasa 100% di seluruh UI, serta galeri dokumentasi & banner baru.
- **`v1.3.0`**: **Mode Tanpa-Video / Hanya-Kontrol (`No-Video / Control-Only Mode`)** opsional (`video=false`), deteksi resolusi `wm size` 1:1 sekali di awal, dan **Blank Control Window** ringan di macOS dengan shortcut **`Ctrl + Shift + R`**.
- **`v1.2.0`**: Rebranding **Mouse Macro**, perbaikan penuh **macOS Quartz `CursorFusionState` + `CGEventTap` Fusion**, 6 tab terstruktur, **Radar Layar Interaktif 16:9**, konfigurasi default gaming (`1280 / 100 Kbps / 30 FPS / VideoToolbox+Metal`), dan **Opt-In Companion Installer (Default OFF)**.
- **`v1.1.0` – `v1.1.3`**: Engine tombol universal (`All Keys`, `MB1–MB27`, `Scroll Wheel`), perekam tombol 1-klik, jendela Pop-Out Mouse Macro, dan installer bersih MacBook.
- **`v1.0.0`**: Rilis perdana ekosistem terpadu **QtScrcpy Plus • by xDiego1st** & **QtScrcpy Plus Companion**.

---

## Troubleshooting

- **macOS menampilkan *"QtScrcpyPlus is damaged"* atau diblokir Gatekeeper:**
  Jalankan `xattr -dr com.apple.quarantine "/Applications/QtScrcpyPlus.app"` di Terminal lalu buka ulang (jangan jalankan `xattr -cr` pada bundle bertanda tangan).
- **Kursor Mouse Macro tidak bergerak di luar mode `~` pada macOS:**
  Berikan izin **Aksesibilitas (*Accessibility*)** dan **Pemantauan Input (*Input Monitoring*)** ke `QtScrcpy Plus` di *System Settings → Privacy & Security*, lalu klik **`🎯 Uji Kursor`** di tab **`Macro`** untuk memverifikasi.
- **Izin Overlay di HP Xiaomi (HyperOS/MIUI) / Realme / Vivo belum aktif otomatis:**
  Aktifkan opsi **"USB Debugging (Security settings)"** di *Developer Options* agar `adb install` & `appops set SYSTEM_ALERT_WINDOW allow` diizinkan, atau buka aplikasi **QtScrcpy Plus** di HP lalu ketuk banner **Buka Pengaturan Izin**.
- **Paket overlay lama (`com.qtscrcpy.keymapoverlay`) masih tampil bersamaan:**
  Di tab **`Mobile`** pada **QtScrcpy Plus**, tombol merah **Hapus Overlay Lama (v2.1)** akan muncul otomatis untuk membersihkannya dalam satu klik.

---

## Lisensi & Kredit

- Dikembangkan dan di-rebrand sebagai **QtScrcpy Plus • by xDiego1st**.
- Dibangun di atas proyek open-source [barry-ran/QtScrcpy](https://github.com/barry-ran/QtScrcpy) (Apache-2.0) dan [Genymobile/scrcpy](https://github.com/Genymobile/scrcpy) (Apache-2.0).
- Modul *Mouse Macro Studio* terinspirasi dan kompatibel penuh dengan format konfigurasi `nrtui` v2 (`~/.config/nrtui/settings.json`).
