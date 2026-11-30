<img src="docs/screenshots/App.png">

# Cutefish Font Manager

[![License: BSD-3-Clause](https://img.shields.io/badge/License-BSD--3--Clause-blue.svg)](LICENSE)

A native Wayland font manager for **Cutefish OS** (and Debian-based Linux desktops), built in **C++20** using **Cutefish Toolkit** (Skia + GLES + Wayland).

Browse, preview, inspect glyphs, install, remove, and move fonts between User and System directories, or download fonts directly from **Google Fonts** and custom **GitHub** repositories.

---

## Features

- **Installed Font Browser**: Categorized automatically via the OS/2 `sFamilyClass` table, with PANOSE and name fallbacks (`Sans Serif`, `Serif`, `Display`, `Script`, `Symbol`, `Hand Written`, `Fixed Width`) plus `Variable`, `User` / `System`, and file format (`TTF`, `OTF`, `TTC`) filters.
- **Collapsible Sidebar Groups**: Expand or collapse Sources, Collections, File Types, and License from the chevron on each header.
- **Live Specimen & Waterfall Preview**: Real-time custom preview text, adjustable font size (12–72 px), and multi-size waterfall rendering.
- **Glyph Coverage Map**: Inspect all Unicode glyphs covered by any font face.
- **Local & Drag-and-Drop Install**: Install `.ttf`, `.otf`, `.ttc`, `.otc` files or entire folders into User (`~/.local/share/fonts`) or System (`/usr/share/fonts`) directories, organized into `<Family>/` folders.
- **Move Between User & System**: Easily move installed font families between `User` and `System` scopes (`Move to System` / `Move to User`).
- **Manual Category, License & Spacing Override**: Click the pencil on the category, license, or spacing badge to correct a misdetected value; a confirmation asks first, and the choice is saved in the user config.
- **Single-Prompt Bulk Polkit Auth**: Bulk system installs, removals, and moves authenticate once via `pkexec`.
- **Online Font Repositories**: Built-in **Google Fonts** catalog plus support for adding and removing custom **GitHub** font repositories.

---

## Project Structure

```text
cutefish-font-manager/
├── .github/workflows/build.yml   # GitHub Actions CI: builds .deb & .AppImage
├── CONTRIBUTOR.md                # Version history and release rules
├── CMakeLists.txt                # Build config (C++20 + CMake)
├── cutefish-font-manager.desktop
├── assets/
│   └── icons/                    # App icon (PNG + source PDF)
├── docs/
│   ├── DESIGN.md                 # Cutefish OS Design Rules reference
│   └── screenshots/              # App screenshots
├── tests/
│   └── classification_test.cpp   # License and category classification checks
├── src/
│   ├── main.cpp
│   ├── font_database.*           # Fontconfig + FreeType scanner & classifier
│   ├── font_installer.*          # User/System install, remove, move & fc-cache
│   ├── font_preview_cache.*      # Background download cache for online previews
│   ├── font_repository.*         # Google Fonts & GitHub repository client
│   └── ui/                       # Cutefish Toolkit UI views, preview & dialogs
└── cutefish-toolkit/             # Cutefish UI Toolkit (submodule)
```

---

## Building from Source (Debian / Ubuntu)

### 1. Install Dependencies

```bash
sudo apt update
sudo apt install -y \
  cmake ninja-build clang pkg-config python3 git \
  libwayland-dev wayland-protocols libegl-dev libgles-dev libxkbcommon-dev libsystemd-dev \
  libfontconfig-dev libfreetype-dev libharfbuzz-dev libicu-dev \
  libpng-dev libjpeg-dev zlib1g-dev libexpat1-dev \
  libwebp-dev libtiff-dev libheif-dev libjxl-dev \
  curl unzip policykit-1
```

> **Note:** `cutefish-toolkit` requires `wayland-protocols >= 1.39` (available in Debian Trixie/Sid and Ubuntu 25.04+).

### 2. Clone & Build Cutefish Toolkit

```bash
git clone --recursive https://github.com/<your-username>/cutefish-font-manager.git
cd cutefish-font-manager

# If cutefish-toolkit is empty, clone it:
# git clone --depth 1 https://github.com/cutefishos/cutefish-toolkit.git cutefish-toolkit

cd cutefish-toolkit
bash scripts/fetch-skia.sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/../.toolkit-prefix"
cmake --build build -j"$(nproc)"
cmake --install build
cd ..
```

### 3. Build & Run the Application

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
./build/cutefish-font-manager
```

To install system-wide:

```bash
sudo cmake --install build
```

---

## Packaging (.deb & .AppImage)

This repository includes an automated GitHub Actions workflow at [`.github/workflows/build.yml`](.github/workflows/build.yml) that builds inside `debian:trixie` and outputs:

- `cutefish-font-manager_<version>_amd64.deb`
- `cutefish-font-manager-<version>-x86_64.AppImage`

---

## License

Licensed under the **BSD-3-Clause** License — see [LICENSE](LICENSE).
