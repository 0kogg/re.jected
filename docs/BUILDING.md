# Building RE:jected

Build from the repository root with CMake 3.21 or newer, a C++20 compiler, and
Ninja or a native CMake generator. The desktop UI uses Qt 6 with QML, Quick
Controls, Multimedia, and SVG. libusb enables the direct AVerMedia USB backend,
and FFmpeg development libraries enable recording. CTest runs the software tests
without capture hardware.

## Linux

Install the development packages. On Ubuntu:

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build pkg-config \
  qt6-base-dev qt6-declarative-dev qt6-multimedia-dev qt6-svg-dev \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-dialogs qml6-module-qtquick-layouts \
  qml6-module-qtquick-templates qml6-module-qtquick-window qml6-module-qtqml-workerscript \
  qml6-module-qtmultimedia \
  libusb-1.0-0-dev libavformat-dev libavcodec-dev libavutil-dev \
  libswscale-dev libswresample-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DREJECTED_BUILD_UI=ON -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$PWD/stage"
```

For Clang, install `clang` and configure a fresh build directory with
`-DCMAKE_CXX_COMPILER=clang++`. Start the installed desktop app with
`./stage/bin/rejected`. The device node must be accessible to the account
running the app. Use a distribution USB access rule or a local udev rule for
the specific USB vendor and product IDs.

## Windows (x86-64)

### MSVC

Install Visual Studio 2022 with **Desktop development with C++**, CMake, Ninja,
Git, and [vcpkg](https://learn.microsoft.com/vcpkg/get_started/overview).
Install a matching **MSVC 2022 64-bit** Qt 6 kit with Multimedia via the Qt
installer. From a VS Developer PowerShell, set `VCPKG_ROOT` to the vcpkg checkout
and set `QT_ROOT_DIR` to the Qt kit directory, for example
`C:/Qt/6.8.3/msvc2022_64`.

```powershell
& "$env:VCPKG_ROOT/vcpkg.exe" install libusb:x64-windows ffmpeg:x64-windows pkgconf:x64-windows
$vcpkgPrefix = "$env:VCPKG_ROOT/installed/x64-windows"
$env:PKG_CONFIG_PATH = "$vcpkgPrefix/lib/pkgconfig;$vcpkgPrefix/share/pkgconfig"
$env:Path = "$env:QT_ROOT_DIR/bin;$vcpkgPrefix/bin;$env:Path"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  "-DPKG_CONFIG_EXECUTABLE=$vcpkgPrefix/tools/pkgconf/pkgconf.exe" `
  "-DCMAKE_PREFIX_PATH=$env:QT_ROOT_DIR" -DVCPKG_TARGET_TRIPLET=x64-windows `
  -DREJECTED_BUILD_UI=ON -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix stage
```

To create a portable ZIP with the Qt runtime, QML plugins, and vcpkg DLLs:

```powershell
windeployqt --release --qmldir src/ui/qml stage/bin/rejected.exe
Copy-Item "$vcpkgPrefix/bin/*.dll" stage/bin/
Compress-Archive -Path stage/* -DestinationPath REjected-windows-x64.zip
```

Build the core and tests without a Qt kit by configuring with
`-DREJECTED_BUILD_UI=OFF`.

### MinGW-w64

Open the [MSYS2 UCRT64 shell](https://www.msys2.org/docs/environments/) and
install matching UCRT64 packages. Configure and build from that shell.

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,pkgconf,qt6-base,qt6-declarative,qt6-multimedia,qt6-svg,libusb,ffmpeg}
cmake -S . -B build-mingw -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DREJECTED_BUILD_UI=ON -DBUILD_TESTING=ON
cmake --build build-mingw
ctest --test-dir build-mingw --output-on-failure
cmake --install build-mingw --prefix stage-mingw
```

### WinUSB for the direct AVerMedia backend

1. Connect the device and identify the correct USB device/interface in Device
   Manager. CV710 reports VID/PID `07CA:0710`.
2. In [Zadig](https://zadig.akeo.ie/), choose **Options → List All Devices**,
   select the verified capture device/interface, and choose **WinUSB**.
3. Reconnect the device and select it in RE:jected. UVC devices use the Windows
   camera driver and should keep their existing driver binding.

Replacing the vendor binding can affect the official AVerMedia driver. Read the
[Windows driver compatibility notice](HARDWARE_SAFETY.md#official-avermedia-driver-on-windows)
before changing it.

## macOS (Apple Silicon and Intel)

Install Xcode Command Line Tools and use Homebrew running natively on the target
architecture. Homebrew normally uses `/opt/homebrew` on Apple Silicon and
`/usr/local` on Intel.

```sh
brew install cmake ninja pkgconf qt@6 libusb ffmpeg
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt@6)" \
  -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" \
  -DREJECTED_BUILD_UI=ON -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$PWD/stage"
```

Grant camera and microphone permissions for OS-managed capture when prompted.
Homebrew supplies libraries for one architecture per installation. CI builds and
tests on both architectures and combines the two core archives with `lipo`.
Distribute architecture-specific desktop packages when using single-architecture
Homebrew runtimes. A universal desktop package also needs universal builds of
its linked runtime libraries.

## Optional OBS Studio source

Install the OBS Studio development package for the OBS version and architecture
you use, then configure with `-DREJECTED_BUILD_OBS_PLUGIN=ON`. If necessary, add
the libobs installation prefix to `CMAKE_PREFIX_PATH` or set `libobs_DIR` to
the directory containing its CMake package configuration. You can also set
`OBS_SOURCE_DIR` to an OBS Studio source tree with libobs already configured as a
target in a superbuild, or to an OBS build tree containing the libobs package
configuration.

Build `obs-rejected` and install the resulting module in your OBS plugins
directory. You can set `REJECTED_OBS_PLUGIN_INSTALL_DIR` to select the module
destination for `cmake --install`. A standard Windows installation accepts
`obs-rejected.dll` in `obs-plugins/64bit` under the OBS installation. On macOS,
copy `obs-rejected.plugin` into `~/Library/Application Support/obs-studio/plugins`.
Start OBS, add the **RE:jected Capture Device** source, and select the capture
device in its properties. Close other applications using the device before
opening it from OBS.
