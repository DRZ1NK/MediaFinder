# Mediafinder

A high-performance, cross-platform Qt 6 media viewer and organizer designed for Linux and Windows, featuring a sleek cyberpunk terminal aesthetic and buttery-smooth inertial motion blur scrolling.

---

## Features

- **Cyberpunk Terminal UI**: High-contrast dark neon styling (`style.h`) mimicking terminal displays.
- **120Hz Smooth Scrolling & Motion Blur**: Exponential-smoothing momentum wheel-scroll with velocity-driven blur effects (`widgets.h`).
- **Cross-Platform Support**:
  - **Linux**: Full desktop integration including DBus and MPRIS media key bindings.
  - **Windows**: Built with MSYS2 (no MPRIS media integration).
- **Robust Media Toolset**: Password-protected private view, folder blacklist filtering, and fast media navigation.

---

## Project Structure

```text
├── CMakeLists.txt        # Cross-platform build configuration (Linux / Windows)
├── build.fish            # Quick Linux build script
├── build-windows.sh      # Windows build script (MSYS2)
├── main.cpp              # Application entry point
├── mediafinder.cpp/.h    # Main application window & UI logic
├── mediaviewer.cpp/.h    # Media viewing component with motion blur
├── setupdialog.cpp/.h    # Settings and configuration dialog
├── passworddialog.cpp/.h # Secure password entry dialog
├── blacklist.cpp/.h      # Excluded paths manager
├── config.cpp/.h         # Configuration persistence (libsodium)
├── mpris.cpp/.h          # Linux MPRIS media player controls
├── style.h               # Cyberpunk stylesheet definitions
├── widgets.h             # 120Hz smooth scrolling & blur widgets
```

---

## Building & Installation

### Linux Desktop

Prerequisites: Qt 6.5+, CMake, C++17 compiler.

```bash
fish build.fish
```
The binary will be located at `build/mediafinder`.

### Windows

Install [MSYS2](https://www.msys2.org/), open the **MSYS2 UCRT64** shell, then:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,pkgconf,libsodium,qt6-base,qt6-multimedia}
bash build-windows.sh
```

The app and its DLLs end up in `dist/`.

---

## License

MIT License.
