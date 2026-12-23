# Mediafinder

A high-performance, cross-platform Qt 6 media viewer and organizer designed for Linux desktops and Android mobile devices, featuring a sleek cyberpunk terminal aesthetic and buttery-smooth inertial motion blur scrolling.

---

## Features

- **Cyberpunk Terminal UI**: High-contrast dark neon styling (`style.h`) mimicking terminal displays.
- **120Hz Smooth Scrolling & Motion Blur**: Exponential-smoothing momentum wheel-scroll with velocity-driven blur effects (`widgets.h`).
- **Cross-Platform Support**:
  - **Linux**: Full desktop integration including DBus and MPRIS media key bindings.
  - **Android - Coming soon**: Custom `AndroidManifest.xml`, automatic JSON fallback when libsodium is unavailable, and touch-optimized navigation.
- **Robust Media Toolset**: Password-protected private view, folder blacklist filtering, and fast media navigation.

---

## Project Structure

```text
├── CMakeLists.txt        # Cross-platform build configuration (Linux / Android)
├── build.fish            # Quick Linux build script
├── main.cpp              # Application entry point
├── mediafinder.cpp/.h    # Main application window & UI logic
├── mediaviewer.cpp/.h    # Media viewing component with motion blur
├── setupdialog.cpp/.h    # Settings and configuration dialog
├── passworddialog.cpp/.h # Secure password entry dialog
├── blacklist.cpp/.h      # Excluded paths manager
├── config.cpp/.h         # Configuration persistence (sodium / JSON fallback)
├── mpris.cpp/.h          # Linux MPRIS media player controls
├── style.h               # Cyberpunk stylesheet definitions
├── widgets.h             # 120Hz smooth scrolling & blur widgets
└── android/              # Android package manifests and resources
```

---

## Building & Installation

### Linux Desktop

Prerequisites: Qt 6.5+, CMake, C++17 compiler.

```bash
fish build.fish
```
The binary will be located at `build/mediafinder`.

### Android Cross-Compilation - Might work

Prerequisites: Android SDK/NDK (r26b recommended), Qt 6 for Android (`arm64-v8a`).

Configure and build via CMake with the Android NDK toolchain:

```bash
cmake -S . -B build-android \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=$ANDROID_SDK_ROOT/ndk/26.b/build/cmake/android.toolchain.cmake \
    -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-24 \
    -DQt6_DIR=/home/olle/Qt/6.7.3/android_arm64_v8a/lib/cmake/Qt6 \
    -DQT_HOST_PATH=/home/olle/Qt/6.7.3/gcc_64

cmake --build build-android --parallel $(nproc)
```

---

## License

MIT License.
