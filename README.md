# PicoPlay 🎮
**A Native PICO-8 Fantasy Console Player & Arcade for PlayStation 4**

[![Release](https://img.shields.io/github/v/release/birth1mark/picoplay-ps4?label=Latest%20PKG%20Release&color=ff004d)](https://github.com/birth1mark/picoplay-ps4/releases/latest)
[![PKG-Zone](https://img.shields.io/badge/PKG--Zone-PPLA00008-blueviolet.svg?logo=playstation)](https://pkg-zone.com/details/PPLA00008)
[![Platform](https://img.shields.io/badge/Platform-PlayStation%204-003791.svg)](https://github.com/OpenOrbis)
[![SDK](https://img.shields.io/badge/SDK-OpenOrbis%20Toolchain-blue.svg)](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain)
[![Trailer](https://img.shields.io/badge/YouTube-Gameplay%20Trailer-red.svg?logo=youtube)](https://www.youtube.com/shorts/e_c7nUM1crY)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE.MD)
[![Firmware](https://img.shields.io/badge/PS4%20Firmware-5.05%20--%2011.00-brightgreen.svg)](https://github.com/birth1mark/picoplay-ps4/releases)
[![Buy me a coffee](https://img.shields.io/badge/☕_Buy_me_a_coffee-amber?style=flat-square)](https://donate.stripe.com/14AfZh8sC6bagMa0dte3e00)

**PicoPlay** brings the magical world of PICO-8 indie retrogaming natively to the PlayStation 4. Powered by an optimized C++ SDL2 engine, it delivers pixel-perfect 60 FPS gameplay, full DualShock 4 controller integration, an in-app BBS Store to download cartridges on-the-fly, and an out-of-the-box arcade experience with celebrated community titles like *Celeste Classic*.

> 🎬 **Watch the 30-Second Showcase:** [**PlayStation 4 Gameplay & DualShock 4 Controls (YouTube Shorts)**](https://www.youtube.com/shorts/e_c7nUM1crY)

> 📱 **Also Available on Android:** Looking for the mobile & handheld edition? Check out [**PicoPlay Android (`birth1mark/picoplay-android`)**](https://github.com/birth1mark/picoplay-android) with a custom Pocket Touch Gamepad, Bluetooth controller support, and Google Play Store compliance.

---

## 📸 Screenshots

| 🕹️ **PicoPlay Arcade Carousel** | 🌐 **In-App Lexaloffle BBS Store** |
| :---: | :---: |
| ![PicoPlay Arcade Carousel](docs/screenshots/arcade-menu.png) | ![In-App BBS Store](docs/screenshots/bbs-store.png) |
| ⚡ **1-Click Download & Launch** | 🍓 **Pixel-Perfect 60 FPS Gameplay** |
| ![1-Click BBS Download](docs/screenshots/bbs-download.png) | ![Celeste Classic Gameplay](docs/screenshots/gameplay-celeste.png) |

---

## 🚀 Quick Install (PlayStation 4 PKG)

Pre-built packages are ready to install on any jailbroken PlayStation 4 running firmware **5.05 up to 11.00+** (GoldHEN / Mira / HEN):

### 🕹️ Option A: Direct PS4 Installation (via PKG-Zone / Homebrew Store)
1. On your jailbroken PS4, launch the **Homebrew Store / PKG-Zone** or **Itemzflow** app.
2. Search for **PicoPlay** (Title ID: `PPLA00008`).
3. Press **Cross (✕)** to install directly to your PS4 hard drive — no PC or USB stick required!
4. You can also view the official listing online at [**pkg-zone.com/details/PPLA00008**](https://pkg-zone.com/details/PPLA00008).

### 📥 Option B: Manual USB Installation (Sideload via PKG)
1. **Download the PKG:** [**⬇️ Download `picoplay-ps4.pkg` (v1.1.0)**](https://github.com/birth1mark/picoplay-ps4/releases/latest/download/picoplay-ps4.pkg) *(or view all [**GitHub Releases**](https://github.com/birth1mark/picoplay-ps4/releases))*.
   * *Or Build It Locally:* Run `make pkg` to generate `picoplay-ps4.pkg` in seconds.
2. Format a USB flash drive as **exFAT** or **FAT32**.
3. Copy `picoplay-ps4.pkg` directly to the root of your USB drive (e.g. `X:\picoplay-ps4.pkg`).
4. Insert the USB drive into your PS4.
5. On your PS4 (with **GoldHEN** or **HEN** enabled), navigate to:
   * **Settings** ➔ **GoldHEN** ➔ **Package Installer**
   *(or **Settings** ➔ **Debug Settings** ➔ **Game** ➔ **Package Installer**)*
6. Select `picoplay-ps4.pkg` and press **Cross (✕)** to install.
7. Launch **PicoPlay** from the PS4 Home Screen (XMB) and start playing!

---

## ✨ Features

- **2-Player Local Multiplayer (DualShock 4):** Connect a 2nd DualShock 4 controller on PS4 for native `btn(i, 1)` / `btnp(i, 1)` couch co-op and versus gameplay!
- **Quick Save / Quick Load (Save States):** Instant per-cartridge save states powered by Eris Lua + RAM + Audio persistence directly inside the Pause Menu (`Options`), stored in `/data/picoplay/states/`.
- **CRT Scanlines & Retro Arcade Bezel:** Crisp 60 FPS PICO-8 cabinet bezel and optional subtle Trinitron scanlines with zero performance loss — toggle anytime via **`L1 + △`** or the Pause Menu.
- **In-App Lexaloffle BBS Store + Live Search:** Browse curated community classics, **search the Lexaloffle BBS live by game title**, or enter any custom cart ID for 1-click download & play!
- **Favorites & Library Filtering:** Press **`Up (▲)`** in the Arcade Carousel to star your favorite cartridges and **`Down (▼)`** to filter between All Carts and Favorites (`/data/picoplay/favorites.txt`).
- **DualShock 4 Touchpad & Right Stick Mouse:** Smooth cursor emulation (`stat 32, 33, 34`) for mouse-driven classics like *Slipways*.
- **Plug-and-Play USB Loading:** Automatically scans and launches `.p8` and `.p8.png` cartridges from USB drives (`/mnt/usb0/picoplay/`).
- **Starter Classics Included & Persistent Cart Data:** Ships pre-bundled with open-source classics; `cartdata()` saves automatically to `/data/picoplay/cdata/`.
- **Published on PKG-Zone:** Officially available on the PS4 Homebrew Store ecosystem ([pkg-zone.com/details/PPLA00008](https://pkg-zone.com/details/PPLA00008)). Built 100% clean-room with the community OpenOrbis toolchain (no copyrighted Sony SDK components).

---

## 🕹️ Controls (DualShock 4)

| DualShock 4 Button | PICO-8 Virtual Input | Function |
| :--- | :--- | :--- |
| **D-Pad / Left Stick** | `Left / Right / Up / Down` | Directional Movement (Arcade Menu: `◀▶` Browse · `▲` Favorite · `▼` Filter) |
| **2nd DualShock 4** | `Player 2 (btn(i, 1))` | Full 2-Player Local Multiplayer (D-Pad / Left Stick + `✕` / `◯` / `▢`) |
| **Cross (✕)** | `❎ (Button 5 / P8_KEY_X)` | Select / Play in Arcade Menu · Action 2 in Game |
| **Circle (◯)** | `🅾 (Button 4 / P8_KEY_O)` | Switch Tab / Back in Menu · Action 1 in Game |
| **Square (▢)** | `🅾 (Button 4 / P8_KEY_O)` | Alternate Action 1 in Game |
| **Triangle (△)** | *Toggle Scaling* | Cycle Pixel-Perfect, Fit, and 16:9 Aspect Modes |
| **L1 + Triangle (△)** | *Display Filter* | Cycle Clean / CRT Scanlines / Retro Arcade Bezel / Bezel + CRT |
| **Right Stick / Touchpad** | `Mouse X / Y (stat 32, 33)` | Cursor Movement in Mouse-Driven Games (*Slipways*) |
| **R2 / Touchpad Click / L2** | `Mouse Click (stat 34)` | Left / Right Click in Mouse-Driven Games |
| **Options** | `Pause / Menu` | Pause Menu: Continue, **Quick Save**, **Quick Load**, Display Filter, Reset, Exit |
| **L1 + R1 + Options** | *Exit* | Quick Exit back to PS4 Home Screen |

---

## 📁 Loading Your Own Cartridges

You can easily add new PICO-8 cartridges using any of the following methods:

1. **In-App Lexaloffle BBS Store (Recommended):**
   Press **Circle (◯)** in the arcade menu to switch to the **🌐 BBS Store**! Browse curated community games (*Celeste 2*, *Slipways*, *Mistigri*, *Mai-Chan*, *Hellspawn*, *Dank Tomb*, etc.) or enter any custom cart ID. Press **Cross (✕)** to download and play immediately!

2. **USB Drive:**
   Create a folder named `picoplay` on the root of your USB flash drive:
   ```text
   USB Drive -> /picoplay/my_game.p8.png
   ```
   Plug it into your PS4. **PicoPlay** will detect and index your carts immediately!

3. **Internal PS4 Storage (FTP):**
   Copy your `.p8` or `.p8.png` files to:
   ```text
   /data/picoplay/carts/
   ```

---

## 🛠️ Building from Source

**PicoPlay** features an automated dual-target build system: test locally on your PC/Linux desktop in seconds, or cross-compile and package for PS4 with a single command.

### 1. Local Desktop Build (Linux / EndeavourOS)
Requires `g++`, `SDL2`, and `libcurl`:
```bash
# Compile and run on your desktop
make desktop
./platform/SDL2Desktop/picoplay
```

### 2. PS4 Executable (`eboot.bin`)
Requires the [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) installed:
```bash
# Cross-compiles C++ sources, links FreeBSD 12 ELF, and signs eboot.bin
make ps4
```
Generates `platform/ps4/eboot.bin` and stages it in `pkg/eboot.bin`.

### 3. PS4 Fake PKG (`picoplay-ps4.pkg`)
Builds the complete installable Fake PKG image with starter games and assets in one step:
```bash
make pkg
```
This automatically compiles the code, creates `eboot.bin`, synthesizes `param.sfo` (`PPLA00008`) and `icon0.png`, bundles starter carts, signs PlayGo digests, and seals `picoplay-ps4.pkg` in the project root.

---

## 📜 Credits & Attributions

This project stands on the shoulders of brilliant creators and open-source contributors:

- **PicoPlay Port & Development:** **birth1mark**
- **Core Emulator Engine:** [FAKE-08](https://github.com/jtothebell/fake-08) by **jtothebell** (MIT License).
- **PlayStation 4 Toolchain:** [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) community developers.
- **PICO-8 Platform & Virtual Architecture:** [Lexaloffle Games](https://www.lexaloffle.com/) (Joseph White / zep).
- **Included Starter Games:**
  - *Celeste Classic* (v8) & *Celeste 2: Lani's Trek* by **Maddy Thorson** and **Noel Berry** (Creative Commons).
  - *Astero* by **Alex Morris** (Open Source).
- **Embedded Libraries:**
  - *z8lua* / Lua runtime adapted by **jtothebell**
  - *LodePNG* by **Lode Vandevenne**
  - *miniz* by **Rich Geldreich** / contributors
  - *SimpleIni* by **Brodie Thiesfield**
  - *SDL2* by the **Simple DirectMedia Layer** team

---

## ☕ Support

If you enjoy playing PICO-8 classics natively on your PlayStation 4 with PicoPlay, consider [buying me a coffee](https://donate.stripe.com/14AfZh8sC6bagMa0dte3e00) to help fund ongoing development and homebrew releases!
