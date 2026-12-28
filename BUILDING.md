# Building projectMSDL

- [Standalone Windows version](#building-the-standalone-windows-version), the release zip and the Linux release of this fork
- [Building from source](#building-from-source): the original projectM instructions for Windows, Linux and macOS, which
  build the regular version with the libraries as separate files

The presets and textures aren't part of this repository. Get them from
[presets-cream-of-the-crop](https://github.com/projectM-visualizer/presets-cream-of-the-crop) and
[presets-milkdrop-texture-pack](https://github.com/projectM-visualizer/presets-milkdrop-texture-pack) (the images are
inside its `textures` folder). `presets` and `textures` folders next to the program are used automatically.

## Building the standalone Windows version

This builds a single `projectMSDL.exe` with all libraries (SDL2, Poco, FreeType, GLEW, projectM and the Visual C++
runtime) linked in statically, so no DLLs are needed. Requires Visual Studio (2026 here, adjust the generator name for
other versions) and [vcpkg](https://github.com/microsoft/vcpkg) (here in `C:\vcpkg`). vcpkg builds all dependencies
from `vcpkg.json` automatically during the first configure, which can take a while.

libprojectM 4.1.8 is built from the overlay port in `vcpkg-overlay/ports/projectm` (set in
`vcpkg-configuration.json`): the official vcpkg port plus these patches, which the Linux workflow applies too:

- `beat-sensitivity.patch`: makes the Beat Sensitivity setting work.
- `animation-speed.patch`: Ambient Speed and Same Speed at Any FPS.
- `band-sensitivity.patch`: Bass/Mid/Treble Sensitivity and the frequency bands.
- `render-fbo.patch`: lets projectM render into an offscreen image (for Spout and the effects), a backport of
  `projectm_opengl_render_frame_fbo()` from libprojectM 4.2.
- `failed-texture-retry.patch`: a texture file that failed to load isn't read again on every frame (from
  [iceyaye/projectm](https://github.com/iceyaye/projectm)).
- `transition-effects.patch`: choose the transition effects, the Beat Pulse and Datamosh effects (from
  [C06alt1/projectm_ext](https://github.com/C06alt1/projectm_ext)), and transitions that never go past 100%.
- `load-timings.patch`: how long each part of a preset load took, written to the log.
- `preset-preload.patch`: preset preloading with background shader compilation.

Spout output uses [Spout2](https://github.com/leadedge/Spout2) (BSD 2-Clause license) from vcpkg.

One-time setup of the build folder (the exe is installed into `C:\dev\projectm-standalone`):

```shell
cmake -G "Visual Studio 18 2026" -A x64 -S . -B cmake-build-static ^
  -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake ^
  -DVCPKG_TARGET_TRIPLET=x64-windows-static ^
  "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded$<$<CONFIG:Debug>:Debug>" ^
  -DCMAKE_INSTALL_PREFIX=C:/dev/projectm-standalone ^
  -DENABLE_FLAT_PACKAGE=ON
```

Build and install after each change:

```shell
cmake --build cmake-build-static --config Release --parallel
cmake --install cmake-build-static --config Release
```

The install folder then contains `projectMSDL.exe` and the optional, commented default `projectMSDL.properties`. To
get the same layout as the release download, add the `presets` and `textures` folders (see above) and a
`portable.txt` file next to the exe:

```
projectMSDL.exe
projectMSDL.properties  (optional)
portable.txt            (optional, turns on portable mode)
presets\
  Dancer\
  Fractal\
  ...
textures\
```

### Building the release zip

[`packaging/windows-portable/make-release.ps1`](packaging/windows-portable/make-release.ps1) creates
`projectMSDL-portable-windows-x64.zip` exactly as it is published in the releases. Run it from the repository folder:

```shell
powershell -ExecutionPolicy Bypass -File packaging\windows-portable\make-release.ps1
```

It builds the static exe (and configures `cmake-build-static` first if it doesn't exist yet), installs it into a clean
folder, downloads the current presets and textures from the official repositories, adds `portable.txt`, `README.txt`
(both from `packaging/windows-portable`) and `LICENSE.md`, starts the exe for a few seconds as a test and zips it all
into a `release` folder next to the repository. Your own install and settings aren't touched. `-OutputDir` changes
where the zip is created and `-SkipTest` skips the test start.

### Building the Linux release

The Linux tarball is built on GitHub by the
[Portable Linux Release](.github/workflows/release-linux-portable.yaml) workflow (Actions tab > Portable Linux Release >
Run workflow). It builds on Ubuntu 22.04 with Poco and libprojectM linked in statically, adds the presets, textures and
the files from `packaging/linux-portable`, starts the program for 10 seconds on a virtual display as a test and
creates `projectMSDL-portable-linux-x86_64.tar.gz`. Enter a release tag to attach it to that release, otherwise it can
be downloaded from the workflow run.

## Building from source

### Build and install libprojectM

First, [build libprojectM](https://github.com/projectM-visualizer/projectm/wiki/Building-libprojectM) or get it via your
favorite dependency management/packaging tool. For testing, you can install libprojectM somewhere inside your
home/development directory using `CMAKE_INSTALL_PREFIX`, then pass the same install path to the frontend-sdl2 build
using `CMAKE_PREFIX_PATH`. Please refer
to [CMake's documentation](https://cmake.org/cmake/help/latest/variable/CMAKE_PREFIX_PATH.html) for details.

Without `vcpkg-overlay/ports/projectm/beat-sensitivity.patch` everything works, except that the Beat Sensitivity
setting has no effect. To apply it to a libprojectM 4.1 checkout: `git -C projectm apply /path/to/beat-sensitivity.patch`.

### Dependencies

This project requires third-party libraries in addition to libprojectM's core library dependencies:

- SDL2 (version 2.0.16 or higher)
- POCO (recommended version 1.12 or higher, minimum is 1.9.x)
- Freetype 2 (optional, will provide better looking UI text)

**Important**: projectMSDL will _not compile_ against Poco versions from 1.10.0 up to 1.11.1, as these versions of Poco
include a serious issue that causes the application to crash. Either use Poco 1.9.x, or upgrade to 1.11.2 or higher.

Depending on your needs, you can either build them yourself or install them using your favorite package manager. Here
are some examples for the three major desktop platforms:

```shell
sudo apt install libsdl2-dev libpoco-dev libfreetype-dev cmake  # Debian/Ubuntu Linux
brew install sdl2 poco freetype  # macOS
vcpkg install sdl2 poco freetype # Windows, should be pulled in automatically via vcpkg.json
```

### Configure and build projectMSDL

After cloning or updating the Git repository, always remember to initialize and update the submodules as well. this is
not required when building from a release tarball or ZIP.

```shell
# Newer git versions also support "git submodule update --init" to perform both step in a single command.
git submodule init
git submodule update
```

If all dependencies are in the CMake and/or the system search directories, you can configure and build the application
with these commands, executed from the source dir:

```shell
mkdir cmake-build
cmake -S . -B cmake-build -DCMAKE_BUILD_TYPE=Release
cmake --build cmake-build --config Release
```

You can optionally add the `--parallel` argument with the number of CPU cores to use to the build command to speed up
the build.

If your dependencies are in different locations than the default search paths, or you're cross-compiling, you'll need to
add more options like `CMAKE_PREFIX_PATH`. Covering all CMake options is out of the scope of this document. Please read
the [Mastering CMake guide](https://cmake.org/cmake/help/book/mastering-cmake/index.html) and
the [CMake documentation](https://cmake.org/cmake/help/latest/) for more information.

The above command will use CMake's default build file generator for your current platform and build the project in
Release (optimized) configuration. If the build was successful, you should have an executable in the build directory. On
Windows, you may need to specify the correct Visual Studio generator and architecture manually.

### Install projectMSDL

While you can run projectMSDL directly from the build directory, it's recommended to install the project. This will copy
all required files, including a default configuration file, into the installation dir.

You can set the installation target path in the first CMake command which configures the build. The `install` target
will then copy everything under this directory:

```shell
mkdir cmake-build
cmake -S . -B cmake-build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/path/to/install/dir
cmake --build cmake-build --config Release --target install
```

### Run directly from the build dir

You should have a directory of visual presets you wish to use. You can fetch a giant trove of curated
presets [here](https://github.com/projectM-visualizer/presets-cream-of-the-crop). You will also need textures (images)
used in many presets. The projectM team has
assembled [a pack of textures](https://github.com/projectM-visualizer/presets-milkdrop-texture-pack), which covers the
needs of most presets.

If you want to run the executable from the build dir, you'll need to pass any non-default settings via arguments. You
can also create a user configuration file in your user's home directory. Depending on the platform, this will be:

- Windows: `%APPDATA%\projectM\projectMSDL.properties`
- Linux:
    - If `XDG_CONFIG_HOME` env var is non-empty: `$XDG_CONFIG_HOME/projectM/projectMSDL.properties`
    - Otherwise: `~/.config/projectM/projectMSDL.properties`
- macOS: `~/Library/Preferences/projectM/projectMSDL.properties`

You can copy the [config file template](src/resources/projectMSDL.properties.in) there and change anything in `@@`.

Depending on the build system, you'll find the projectM executable in `cmake-build/src/`, or a subdirectory with the
name of your build type (`Release`, `Debug` and so on).

If you're not using a config file, provide the presets and texture paths you wish to use when starting projectMSDL:

```shell
cmake-build/src/projectMSDL --presetPath /path/to/presets-cream-of-the-crop --texturePath /path/to/textures
```

Press ESC to toggle the UI.

## System-Specific CMake Examples

The following examples show how to configure and build projectMSDL with CMake on the different supported platforms.

### Windows

To generate a Visual Studio 2022 project for Win64 and build for Release, with then option to also compile a Debug build
from within the generated solution:

```shell
mkdir cmake-build
cmake -G "Visual Studio 17 2022" -A x64 -S . -B cmake-build -DCMAKE_CONFIGURATION_TYPES=Debug,Release
cmake --build cmake-build --config Release
```

### Linux

To generate a UNIX Makefile project build for Release:

```shell
mkdir cmake-build
cmake -G "Unix Makefile" -S . -B cmake-build -DCMAKE_BUILD_TYPE=Release
cmake --build cmake-build
```

To generate a Ninja project build for Release:

```shell
mkdir cmake-build
cmake -G "Ninja" -S . -B cmake-build -DCMAKE_BUILD_TYPE=Release
cmake --build cmake-build
```

### macOS

To generate an Xcode project and build for Release:

```shell
mkdir cmake-build
cmake -G Xcode -S . -B cmake-build -DCMAKE_CONFIGURATION_TYPES=Debug,Release
cmake --build cmake-build --config Release
```

#### macOS: Full build from source (including libprojectM)

Pre-built macOS binaries are not currently published. Use the following to build everything from source:

**Prerequisites**

```shell
xcode-select --install
brew install cmake ninja sdl2 poco freetype git
```

**1. Build and install libprojectM**

```shell
git clone --recurse-submodules https://github.com/projectM-visualizer/projectm.git
cd projectm && mkdir cmake-build
cmake -G Ninja -S . -B cmake-build \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=~/dev/projectm-install \
  -DENABLE_PLAYLIST=ON \
  -DBUILD_SHARED_LIBS=ON
# Optional: add -DENABLE_MACOS_FRAMEWORK=ON to build as a .framework bundle
# (libprojectM 4.2+ only — easier to link against in Xcode projects)
cmake --build cmake-build --parallel
cmake --install cmake-build
cd ..
```

**2. Build frontend-sdl2**

```shell
git clone --recurse-submodules https://github.com/projectM-visualizer/frontend-sdl2.git
cd frontend-sdl2 && mkdir cmake-build
cmake -G Ninja -S . -B cmake-build \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=~/dev/projectm-install \
  -DCMAKE_INSTALL_PREFIX=~/dev/projectm-app
cmake --build cmake-build --parallel
cmake --install cmake-build
```

`projectM.app` will be in `~/dev/projectm-app/`. Edit
`projectM.app/Contents/Resources/projectMSDL.properties` to set your preset and texture paths, then launch the app.
