# ❄️ Claude Snow Sandbox

A cozy little winter playground built with **C++** and **raylib**.

Roll snowballs, build snowmen, shape snowy terrain, and watch the snow fall. There are no objectives or scores — just a small interactive sandbox to explore.

![Claude Snow Sandbox](pic.png)

## ✨ Features

- **Dynamic snowfall** — adjust the snowfall intensity.
- **Snowball physics** — roll, grab, and stack snowballs.
- **Terrain building** — shape the snow and create ramps.
- **Snowmen** — build snowmen from your snowballs.
- **Melting system** — toggle snow melting on or off.
- **Reduced motion** — enable a calmer visual experience.
- **Quick reset** — start fresh whenever you like.

## 🎮 Controls

| Input | Action |
|---|---|
| Move mouse | Clear snow |
| `Left Click + Drag` | Roll, grab, and stack snow |
| `Right Click + Drag` | Build ramps |
| `M` | Toggle snow melting |
| `F` | Toggle reduced motion |
| `R` | Reset the sandbox |
| Snow button | Change snowfall intensity |

## 🚀 Getting Started

### Download a release

The easiest way to get started is to download a prebuilt version from the project's [GitHub Releases](../../releases).

Available packages are intended for:

- **Linux** — `.deb` and `.tar.gz`
- **Windows** — `.zip` and `.exe` installer
- **macOS** — `.dmg` and `.zip`

### Build from source

#### Requirements

- A C++17-compatible compiler
- [CMake](https://cmake.org/download/)
- [Git](https://git-scm.com/)
- [Ninja](https://ninja-build.org/) (optional, used in the CI builds)

raylib is fetched automatically by CMake through the project's dependency configuration.

#### 1. Clone the repository

```bash
git clone <repository-url>
cd claude-snow
```

#### 2. Configure the project

```bash
cmake -S . -B build
```

#### 3. Build

```bash
cmake --build build --config Release --parallel
```

#### 4. Run

Find the generated executable inside the `build` directory and launch it.

## 🛠️ Built With

- **C++17** — application and simulation logic
- **[raylib](https://www.raylib.com/)** — graphics and input
- **[CMake](https://cmake.org/)** — build configuration
- **GitHub Actions** — automated builds and release packaging

## 📦 Automated Releases

This project uses GitHub Actions to build and package the application for Linux, Windows, and macOS.

To trigger a release, push a version tag:

```bash
git tag v1.0.0
git push origin v1.0.0
```

The workflow builds the application on all three platforms and publishes the generated packages to GitHub Releases.

## 📄 License

No license has been specified yet. Check back for licensing information.
