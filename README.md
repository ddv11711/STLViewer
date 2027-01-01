# STL Viewer

STL Viewer is a lightweight alternative to Microsoft 3D Viewer for Windows 10 and 11 (x64). Open binary or ASCII STL files and use the mouse to rotate, pan, and zoom.

The installer enables STL thumbnails in File Explorer so you can find the right part without opening each file.

## Build the viewer

Install Visual Studio with the **Desktop development with C++** workload, MSVC for x64, and the Windows SDK. Run the commands in PowerShell from the repository root. Choose the instructions for your version of Visual Studio.

### Visual Studio 2022

Use [CMake 3.21 or later](https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2017%202022.html).

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

### Visual Studio 2026

Run `.\build.cmd` for a Release build or `.\build.cmd debug` for a Debug build. The script looks for the CMake executable bundled with Visual Studio.

To run the [CMake presets](CMakePresets.json) directly, use [CMake 4.2 or later](https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2018%202026.html). Check the version on your `PATH` with `cmake --version`.

```powershell
cmake --preset vs2026-x64
cmake --build --preset release
```

## Build the installer

Packaging requires [Inno Setup 6](https://jrsoftware.org/inno-setup/downloads) with the Russian language file (`Languages\Russian.isl`). The installer was tested with Inno Setup 6.7.4. You can build the viewer without Inno Setup.

CMake looks for `ISCC.exe` in the standard installation folders and on `PATH`. For a portable installation, place the compiler and its supporting files in `build\tools\Inno Setup 6\`. This directory is local to your machine and is ignored by Git.

Run the commands for your version of Visual Studio. The first command lets CMake detect Inno Setup and enable the `installer` target. The target builds the viewer, the thumbnail provider, and its registration utility before packaging them.

**Visual Studio 2022**

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target installer
```

**Visual Studio 2026**

```powershell
cmake --preset vs2026-x64
cmake --build --preset release --target installer
```

## Build outputs

Both configurations use the `build` directory. Each Visual Studio generator has its own CMake cache.

| Visual Studio | Viewer | Installer directory |
| --- | --- | --- |
| 2022 | `build\Release\STLViewer.exe` | `build\installer\` |
| 2026 | `build\vs2026-x64\Release\STLViewer.exe` | `build\vs2026-x64\installer\` |

The [installer script](installer/STLViewer.iss) produces `STLViewer-Setup-<version>-x64.exe` using the project version from [CMakeLists.txt](CMakeLists.txt).
