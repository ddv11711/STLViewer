# STL Viewer

STL Viewer is a lightweight alternative to Microsoft 3D Viewer for Windows 10 and 11 (x64). Rotate, pan, and zoom to inspect 3D models, or find a part by its thumbnail in File Explorer.

The viewer and File Explorer thumbnails support binary STL, ASCII STL, and Wavefront OBJ.

## Getting started

1. Run `STLViewer-Setup-0.5.0-x64.exe`. On first installation, choose whether to install for yourself or all users, select the installation folder, and choose desktop and Start menu shortcuts.
2. On the **File associations** page, STL and OBJ are both selected by default. Clear either checkbox to keep your current app for that format. If any formats remain selected, setup opens **Default apps** in Windows Settings when it finishes. Choose **STL Viewer** for each selected extension to confirm.
3. In File Explorer, switch to **Large icons** or **Extra large icons** to see model thumbnails. Setup enables thumbnails for both formats regardless of your file associations and preserves existing thumbnail providers.
4. Drag an STL or OBJ file into the viewer or press `Ctrl+O` to open it.

The viewer starts maximized. Launching it without a file reopens the most recent model. If the history is empty or that model is unavailable, the viewer opens with an empty canvas. Use the arrow next to the **Open** button to reopen one of the last 10 files or clear the history.

## Language

The viewer starts in English on first use. Click the globe or press `Ctrl+L` to switch languages. The selection takes effect immediately and is saved for your Windows account. The thumbnail utility uses the same preference. Choose **Windows default** to match the Windows display language when a matching dictionary is available.

Setup always installs [EN.ini](Languages/EN.ini) and [RU.ini](Languages/RU.ini) in the `Languages` folder next to `STLViewer.exe`. The installer itself still follows the Windows display language, using Russian on Russian systems and English elsewhere. You can override it with `/LANG=english` or `/LANG=russian`.

### Add a translation

1. Copy `Languages\EN.ini` to a new file in the same folder, such as `Languages\DE.ini`.
2. Translate the values after `=`, keeping the keys unchanged. For example, change `open=Open` to `open=Öffnen`. Save the file as UTF-8.
3. Restart the viewer and choose **DE**. The menu uses the filename without `.ini`. No rebuild is needed.

The viewer scans this folder at startup. Missing or blank translations fall back to English. If the selected dictionary is missing, the viewer uses English even if the entire folder is gone. Updates replace `EN.ini` and `RU.ini` and preserve dictionaries with other names.

## Updating an existing installation

Run the new installer and click **Update**. The installer detects the existing copy, shows the installed and target versions, and reuses the installation folder, user scope, and shortcut choices. Your theme, language, and recent files stay intact.

When upgrading from a version before 0.4.1, setup asks about file associations once. Later updates remember your choices. You can change your default apps at any time in **Windows Settings → Apps → Default apps**.

After you confirm, the installer closes all windows of that copy and leaves other builds running. If the viewer stops responding, setup pauses before replacing files so you can close it and retry. The viewer stays closed after the update.

## Controls

| Action | Mouse or keyboard |
| --- | --- |
| Rotate the model | Drag with the left mouse button |
| Pan | Drag with the middle or right mouse button |
| Zoom | Scroll the mouse wheel |
| Fit the model while keeping its orientation | `F` |
| Restore the initial view | `Home` |
| Show recent files | `F4` |
| Change the interface language | `Ctrl+L` |
| Follow the Windows theme or choose light or dark mode | `Ctrl+,` |

## Supported formats

| Format | Maximum file size in the viewer | Maximum file size for thumbnails |
| --- | --- | --- |
| Binary STL | 256 MiB | 256 MiB |
| ASCII STL | 256 MiB | 64 MiB |
| Wavefront OBJ | 256 MiB | 64 MiB |

OBJ models can contain triangles, quads, concave polygons, and relative vertex indices. The viewer treats Y as the up axis and displays all groups together in blue. It ignores material libraries (`.mtl`) and textures. Binary compiler object files also use the `.obj` extension and are skipped by the thumbnail provider.

The OBJ loader accepts up to 6 million vertices, 5 million triangles after triangulation, and 8,192 corners per face. File Explorer may show a generic icon if reading and rendering a model takes longer than 2.5 seconds.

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

### Run the model loader and settings tests

After configuring a build above, enable the optional tests in that build directory. For Visual Studio 2026, replace the directory in the first line with `build\vs2026-x64`.

```powershell
$dir = "build"
cmake -S . -B $dir -DBUILD_TESTING=ON
cmake --build $dir --config Release --target MeshTests SettingsTests
ctest --test-dir $dir -C Release --output-on-failure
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
