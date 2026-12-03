# QR Code Generator GUI (Qt rewrite)

Originally this project built a QR-code generator GUI with **gtkmm-4.0** plus the
**QrCode** library from the Nayuki project. It has been redesigned and rewritten
to use the **Qt 6 Widgets** framework, still in C++17.

## Files

| File | Description |
|---|---|
| `main.cpp` | Qt 6 GUI application (rewrite of the old gtkmm `main.cpp`) |
| `QrCode.hpp` / `QrCode.cpp` | Nayuki QR Code generator library — unchanged, pure C++, no GTK dependency |
| `TinyPngOut.hpp` / `TinyPngOut.cpp` | Legacy PNG writer used by the old CLI helper — kept for reference (the Qt app saves PNGs natively via `QImage::save`) |
| `QrToPng.h` / `QrToPng.cpp` | Legacy CLI helper class — kept for reference; not needed by the Qt GUI |
| `legacy_gtkmm/main_gtkmm.cpp` | The original gtkmm-4.0 GUI source, archived |
| `CMakeLists.txt` | Recommended build file (CMake + Qt6, AUTOMOC enabled) |
| `qrgui.pro` | Alternative qmake build file |
| `main.cbp` | Old Code::Blocks project (gtkmm based, obsolete) |

## Features (same as the gtkmm version)

- Modes: Text/URL, Wi-Fi, vCard, Image URL, Location (live preview on every keystroke)
- Custom module color (QColorDialog), module shapes: Square / Circle / Rounded
- Center logo overlay with enable checkbox and size percentage (5–60%)
- Save as PNG (black frame + "SCAN ME" label bar, identical layout to the original)

## Build (Linux)

```sh
sudo apt install qt6-base-dev qt6-svg-dev cmake g++   # qt6-svg-dev optional
cmake -B build && cmake --build build
./build/qr_gui_qt
```

Or with qmake:

```sh
qmake6 qrgui.pro && make
```

On Windows/MSYS2 the same sources build with `qt6-base` (`pacman -S mingw-w64-x86_64-qt6-base`).
