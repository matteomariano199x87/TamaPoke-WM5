# TamaPoke WM5

**TamaPoke** ported to **Windows Mobile 5.0** (Pocket PC / Smartphone, ARMV4I).

A Tamagotchi-style virtual pet game with Pokémon — raise your creature, feed it, play minigames, and trade with other devices via **QR codes** scanned through the camera.

Based on [socquique/TamaPoke](https://github.com/socquique/TamaPoke) (MIT License).

---

## 🎮 Features

- **Full life cycle**: Egg → Baby → Adult → Evolutions
- **Care system**: Feed, heal, discipline, clean, play
- **Minigames**: Built-in entertainment for your pet
- **QR Code trading**: Scan codes via camera to exchange Pokémon with other devices
- **Camera integration**: Uses Windows Mobile Imaging API + SHCameraCapture (runtime-loaded from `aygshell.dll`)
- **Persistent save**: Local storage on device

---

## 📱 Supported Platforms

| Platform | SDK | Architecture |
|----------|-----|--------------|
| Pocket PC 2003 / WM5 / WM6 / WM6.1 / WM6.5 | Windows Mobile 5.0 Pocket PC SDK | ARMV4I |
| Smartphone 2003 / WM5 / WM6 | Windows Mobile 5.0 Smartphone SDK | ARMV4I |

Tested on: **HTC P3600 (Touch Cruise)**, **Doppler / HTC devices**, Windows Mobile 5/6 emulators.

---

## 🛠 Build Requirements

- **Visual Studio 2008** (VS2005 may work with adjustments)
- **Windows Mobile 5.0 Pocket PC SDK** (ARMV4I)
- **Windows Mobile 5.0 Smartphone SDK** (optional, for smartphone build)

No external dependencies — all libraries included:
- `quirc` — QR code recognition (C, embedded)
- `stb_image` / custom Imaging wrapper — JPEG loading via Windows Mobile Imaging API

---

## 🔨 Building

1. Open `TamaPokeWM.sln` in Visual Studio 2008
2. Select configuration: **Release** / **Windows Mobile 5.0 Pocket PC SDK (ARMV4I)**
3. Build → Deploy to device/emulator

**Note**: The project uses `rint` replacement and `wcsncpy` instead of `lstrcpyn` for compatibility with the old ARM compiler.

---

## 📸 QR Trading

1. Both devices: Menu → **Scambia** → **Mostra QR** (shows your Pokémon as QR code)
2. Other device: Menu → **Scambia** → **Scansiona QR** → point camera at code
3. Trade completes automatically

Camera capture uses `SHCameraCapture` from `aygshell.dll` (loaded at runtime — app runs even on devices without camera).

---

## 📁 Project Structure

```
TamaPokeWM/
├── quirc/              # QR code library (C)
│   ├── identify.cpp    # Pattern detection, perspective mapping
│   ├── decode.cpp      # QR decoding
│   ├── quirc.cpp       # Core API
│   └── version_db.cpp  # QR version info
├── tp_main.cpp         # Entry point, WinMain, message loop
├── gfx.cpp / gfx.h     # Graphics wrapper (GDI / DirectDraw)
├── pet.cpp / pet.h     # Pet logic, stats, evolution
├── trade.cpp / trade.h # QR trade encoding/decoding
├── qrcam.cpp / qrcam.h # Camera capture + JPEG→grayscale
├── sprites.cpp / sprites.h # Sprite rendering
├── strings.cpp / strings.h # Localization (IT/EN)
├── game.cpp            # Game loop, scenes
├── platform.h          # Platform abstractions
├── dex_wm.h            # Pokémon data (embedded)
└── tamapoke.rc         # Resources (icon, strings)
```

---

## 📄 License

**MIT License** — see [LICENSE](LICENSE-TamaPoke.txt).

Based on [TamaPoke](https://github.com/socquique/TamaPoke) by **socquique** (MIT).

Modifications for Windows Mobile 5.0 by **kensh**.

---

## 🙏 Credits

- **Original game**: [socquique](https://github.com/socquique) — TamaPoke
- **QR library**: [quirc](https://github.com/dlbeer/quirc) by Daniel Beer (ISC License)
- **Windows Mobile Imaging API** — Microsoft
- **Pokémon data**: Public Pokédex data