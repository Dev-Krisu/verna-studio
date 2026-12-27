# Building Verna Studio

## Supported platforms

Verna Studio is primarily developed on GNU/Linux (easiest in GitHub Codespaces, below). Building upstream Kdenlive on Microsoft Windows and macOS using Craft is described in [Build with KDE Craft](#build-craft); that section is kept as a reference to the upstream tooling.

Currently supported GNU/Linux distributions are:

* Ubuntu 26.04 (Resolute Raccoon) and derivatives, or later.
* Arch Linux

But it should work on any platform fulfilling the requirements described below.

The minimum required dependencies are:
- [Qt](https://doc.qt.io/) >= 6.10.0 (Kdenlive dropped Qt5 support with version 24.12)
- [KDE frameworks 6 (KF6)](https://develop.kde.org/products/frameworks/) >= 6.21,
- [MLT](https://www.mltframework.org/) >= 7.42.0.

## Building in GitHub Codespaces

This needs nothing but a browser. The folder `.devcontainer` describes a machine with all dependencies and a desktop.

1. On GitHub, select the branch, then **Code** > **Codespaces** > **Create codespace**. The first start installs the system and takes several minutes.
2. Run `verna` in the terminal. It compiles what has changed, installs it and starts the program.
3. Open the link that it prints, the desktop is on port 6080.

To see changes that were pushed to the branch, run `git pull` and `verna` again.
`verna test` runs all tests, `verna test clipadjustmentstest` only one of them.

Codespaces stops after 30 minutes without activity. Only the editor and the terminal count as activity, using the desktop does not, so save your project.
There is no sound. The log of the desktop is `/tmp/desktop.log`.

## Building on Linux

Kdenlive usually requires the latest version of MLT, in which go several API updates, bugfixes and optimizations.
So, except if your distribution ships a very recent version of MLT, you'll have to build MLT alongside kdenlive.

You can check your installed MLT version with:

```bash
melt --version
```

It is recommended to uninstall the official kdenlive packages to avoid potential conflicts.

```bash
# Debian/Ubuntu
sudo apt remove kdenlive kdenlive-data

# Arch Linux
sudo pacman -R kdenlive
```

### Get the build dependencies

First, make sure you have the required tooling installed:

```bash
# Debian/Ubuntu
sudo apt install build-essential git cmake extra-cmake-modules libsm-dev clang-format
# For faster builds install Ninja
sudo apt install ninja-build

# Arch Linux
sudo pacman -S base-devel git cmake extra-cmake-modules libx11
# Optional for faster builds install Ninja
sudo pacman -S ninja
```

You can use your distribution packages information (if not too old) to easily get a complete build environment:

```bash
# Debian/Ubuntu -- Enable deb-src entries /etc/apt/sources beforehand
sudo apt build-dep mlt kdenlive
# Arch Linux -- Install expac beforehand
sudo pacman -S $(expac -S "%D" mlt) $(expac -S "%D" kdenlive)
# Fedora/CentOS -- Install builddep beforehand
dnf builddep mlt kdenlive
# OpenSUSE
zypper source-install --build-deps-only mlt kdenlive
```
Or install the dependencies explicitly:

```bash
# Qt6 modules
sudo apt install qt6-base-dev qt6-svg-dev qt6-multimedia-dev qt6-networkauth-dev \
qml6-module-qtqml-workerscript qml6-module-qtquick-window qml6-module-org-kde-desktop \
qt6-declarative-private-dev qt6-image-formats-plugins

# KDE Frameworks 6, based on Qt6
sudo apt install kf6-breeze-icon-theme libkf6archive-dev libkf6bookmarks-dev \
libkf6codecs-dev libkf6config-dev libkf6configwidgets-dev libkf6coreaddons-dev \
libkf6crash-dev libkf6dbusaddons-dev libkf6doctools-dev libkf6filemetadata-dev \
libkf6guiaddons-dev libkf6iconthemes-dev libkf6kio-dev libkf6newstuff-dev \
libkf6notifications-dev libkf6notifyconfig-dev libkf6purpose-dev \
libkf6solid-dev libkf6textwidgets-dev libkf6widgetsaddons-dev libkf6xmlgui-dev

# KDE Style Breeze
sudo apt install kde-style-breeze

# Multimedia stack
sudo apt install frei0r-plugins ffmpeg mediainfo

sudo apt install  ladspa-sdk libfftw3-dev libsdl1.2-dev libxine2-dev debhelper \
libarchive-dev libgdk-pixbuf-2.0-dev libsdl2-dev libxml2-dev libavdevice-dev \
librtaudio-dev libsox-dev frei0r-plugins-dev libdv4-dev libmovit-dev \
librubberband-dev libswscale-dev libebur128-dev libopencv-dev libsamplerate0-dev \
libvidstab-dev libexif-dev libpango1.0-dev libsdl1.2-compat-dev libvorbis-dev \
libavformat-dev libavcodec-dev libswresample-dev libavutil-dev libopentimelineio-dev

# Additional libraries

sudo apt install chrpath debhelper dh-python libxml2-dev python3-dev swig



# Dependencies for localization
sudo apt install ruby subversion gnupg2 gettext
```

### Define your environment variables

- Define where to install Kdenlive. One safe option is `/usr/local`.

```bash
INSTALL_PREFIX=/usr/local 
```

> [!WARNING]  
> If you have specific needs and know what you're doing, you can define where you want to install your builds, but please note that even if you have specified a user-writable INSTALL_PREFIX, some Qt plugins like the MLT thumbnailer are going to be installed in non-user-writable system paths to make them work. If you really do not want to give root privileges, you need to set KDE_INSTALL_USE_QT_SYS_PATHS to OFF in the line below.

- You can also set the `JOBS` variable to the number of threads your CPU can offer for builds.

```bash
JOBS=16
```

### KDDockWidgets

If your distribution ships a recent enough version of KDDockWidgets (which is not the case for Ubuntu 25.10), you could install the following package:

```bash
sudo apt install kddockwidgets-qt6
```

Otherwise, you should build KDDockWidgets:

```bash
git clone https://github.com/KDAB/KDDockWidgets.git
cd KDDockWidgets
mkdir build && cd build
# To build with Qt6
cmake .. -GNinja -DKDDockWidgets_QT6=ON -DKDDockWidgets_FRONTENDS=qtwidgets

# install (use make instead of ninja if ninja is not used)
ninja -j$JOBS
sudo ninja install
```

### Building MLT

If your distribution ships a recent enough version of MLT, you could install the following packages:

```bash
sudo apt install libmlt++-dev libmlt-dev melt
```

And start building Kdenlive itself.

Otherwise, you should make sure these packages are not installed:

```bash
sudo apt remove libmlt++-dev libmlt-dev melt
```

And build MLT:

```bash
# Install MLT dependencies
sudo apt install libxml++2.6-dev libavformat-dev libswscale-dev libavfilter-dev \
libavutil-dev libavdevice-dev libsdl1.2-dev librtaudio-dev libsox-dev \
libsamplerate0-dev librubberband-dev libebur128-dev libarchive-dev frei0r-plugins-dev \
liblilv-dev

# Get MLT's source code
# You will need --recurse-submodules to get the Glaxnimate code
#
git clone --recurse-submodules https://github.com/mltframework/mlt.git
cd mlt
mkdir build && cd build
# To build with Qt6, you may also enable other optional modules in this command (-GNinja is optional, to build with the faster Ninja command)
cmake .. -GNinja -DMOD_QT=OFF -DMOD_QT6=ON -DMOD_GLAXNIMATE=OFF -DMOD_GLAXNIMATE_QT6=ON \
-DMOD_RNNOISE=OFF

# install (use make instead of ninja if ninja is not used)
ninja -j$JOBS
sudo ninja install
```
If you want to uninstall it later, you can try

```bash
sudo xargs -d '\n' rm < install_manifest.txt
```

### Build Verna Studio

In your development directory, run:

```bash
git clone https://github.com/Dev-Krisu/verna.git
cd verna
mkdir build && cd build
cmake .. -GNinja -DCMAKE_INSTALL_PREFIX=$INSTALL_PREFIX -DKDE_INSTALL_USE_QT_SYS_PATHS=ON \
-DRELEASE_BUILD=OFF -DCMAKE_FIND_ROOT_PATH=/usr/local/KDAB/KDDockWidgets-2.5.0 -DBUILD_TESTING=ON
ninja -j$JOBS
sudo ninja install
```

Please note that `ninja install` is required for Verna Studio, otherwise the effects will not be installed and cannot be used.

The application library uses precompiled Qt and standard-library headers to speed up builds.
To build without precompiled headers, add `-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON` to the CMake command.

To uninstall Verna Studio:

```bash
sudo ninja uninstall
```

### Running Verna Studio

If you didn't build in a system path in which all libs and data are automatically found, you will need to set environment variables to point to them.
This is done by the auto-generated script in `verna/build` that must be sourced (to keep variables set in current shell, unlike just executing the script):

```bash
. prefix.sh
verna
```

## Building the Linux AppImage

The `appimage` job builds Release on x86-64 in an Arch Linux container. The separate `linux` job runs the debug tests. To reproduce the package build, use a fresh checkout with Docker installed and run these commands from the repository root.

```bash
mkdir -p .ccache-appimage
docker run --rm -v "$PWD:/src" -w /src \
  -e CCACHE_DIR=/src/.ccache-appimage -e CCACHE_MAXSIZE=1500M \
  archlinux:base-devel bash .github/build-appimage.sh
bash packaging/appimage/verify.sh Verna-*.AppImage
```

The build pins sharun, appimagetool and the AppImage runtime by version and SHA-256. It bundles Qt, KDE, MLT, frei0r, the render helper and FFmpeg tools. The dependency check prints the path of any binary or plugin with an unresolved shared library. Check which package provides the library before adding a dependency or excluding an unused plugin.

Run verification on the host with Bash, Python 3, GNU coreutils and `dbus-run-session` installed. It checks the SHA-256 file, runs the AppImage without FUSE in a temporary home directory and verifies that Verna reports AppImage mode and the expected effects and transitions. GitHub Actions runs this step on Ubuntu 24.04 before uploading the artifact.

## Building on Windows (MSYS2)

Verna Studio is built on Windows with [MSYS2](https://www.msys2.org/) (ucrt64 subsystem) and MinGW, the same toolchain used by the official MSYS2 Kdenlive package. The continuous integration job in [`.github/workflows/build.yml`](../.github/workflows/build.yml) shows the exact dependency list and CMake flags.

### Build

1. Install MSYS2, then open the **UCRT64** shell and install the dependencies:

```bash
pacman -S --needed git zip unzip \
  mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-ccache mingw-w64-ucrt-x86_64-python \
  mingw-w64-ucrt-x86_64-python-pefile mingw-w64-ucrt-x86_64-toolchain \
  mingw-w64-ucrt-x86_64-qt6-base mingw-w64-ucrt-x86_64-qt6-declarative \
  mingw-w64-ucrt-x86_64-qt6-multimedia mingw-w64-ucrt-x86_64-qt6-networkauth \
  mingw-w64-ucrt-x86_64-qt6-svg mingw-w64-ucrt-x86_64-qt6-imageformats \
  mingw-w64-ucrt-x86_64-qt6-tools mingw-w64-ucrt-x86_64-extra-cmake-modules \
  mingw-w64-ucrt-x86_64-karchive mingw-w64-ucrt-x86_64-kbookmarks \
  mingw-w64-ucrt-x86_64-kcodecs mingw-w64-ucrt-x86_64-kcolorscheme \
  mingw-w64-ucrt-x86_64-kcompletion mingw-w64-ucrt-x86_64-kconfig \
  mingw-w64-ucrt-x86_64-kconfigwidgets mingw-w64-ucrt-x86_64-kcoreaddons \
  mingw-w64-ucrt-x86_64-kcrash mingw-w64-ucrt-x86_64-kdbusaddons \
  mingw-w64-ucrt-x86_64-kddockwidgets mingw-w64-ucrt-x86_64-kguiaddons \
  mingw-w64-ucrt-x86_64-ki18n mingw-w64-ucrt-x86_64-kiconthemes \
  mingw-w64-ucrt-x86_64-kio mingw-w64-ucrt-x86_64-kitemviews \
  mingw-w64-ucrt-x86_64-knewstuff mingw-w64-ucrt-x86_64-knotifications \
  mingw-w64-ucrt-x86_64-knotifyconfig mingw-w64-ucrt-x86_64-ktextwidgets \
  mingw-w64-ucrt-x86_64-kwidgetsaddons mingw-w64-ucrt-x86_64-kxmlgui \
  mingw-w64-ucrt-x86_64-solid mingw-w64-ucrt-x86_64-purpose \
  mingw-w64-ucrt-x86_64-kfilemetadata mingw-w64-ucrt-x86_64-kdoctools \
  mingw-w64-ucrt-x86_64-mlt mingw-w64-ucrt-x86_64-opentimelineio \
  mingw-w64-ucrt-x86_64-qqc2-desktop-style mingw-w64-ucrt-x86_64-breeze-icons \
  mingw-w64-ucrt-x86_64-frei0r-plugins mingw-w64-ucrt-x86_64-ffmpeg \
  mingw-w64-ucrt-x86_64-sdl2-compat mingw-w64-ucrt-x86_64-sdl3 \
  mingw-w64-ucrt-x86_64-fftw mingw-w64-ucrt-x86_64-ladspa-sdk \
  mingw-w64-ucrt-x86_64-libebur128 mingw-w64-ucrt-x86_64-libsamplerate \
  mingw-w64-ucrt-x86_64-lilv mingw-w64-ucrt-x86_64-rnnoise \
  mingw-w64-ucrt-x86_64-rtaudio mingw-w64-ucrt-x86_64-rubberband \
  mingw-w64-ucrt-x86_64-sox mingw-w64-ucrt-x86_64-libexif \
  mingw-w64-ucrt-x86_64-shared-mime-info
```

2. Configure and build (Release, no tests/QML lint, no DBus, no Qt system paths — matching the MSYS2 package layout):

```bash
cmake -B build -G Ninja \
  -DCMAKE_INSTALL_PREFIX="${MINGW_PREFIX}" \
  -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=OFF -DBUILD_RUN_QMLLINT=OFF -DBUILD_QCH=OFF \
  -DKDE_INSTALL_USE_QT_SYS_PATHS=OFF -DFETCH_OTIO=OFF -DUSE_DBUS=OFF
cmake --build build
```

3. Install into a fresh staging directory, bundle the runtime and verify it:

```bash
ROOT="$PWD/staging${MINGW_PREFIX}"
cmake --install build --strip --prefix "$ROOT"
python packaging/stage-windows.py "$MINGW_PREFIX" "$ROOT"
archive="$PWD/verna-windows.zip"
(cd "$ROOT" && zip -qr "$archive" bin lib share)
target="$(mktemp -d)/Verna Studio"
unzip -q "$archive" -d "$target"
python packaging/stage-windows.py --verify "$target"
```

The staging script includes the SDL3 runtime loaded dynamically by SDL2, imported DLLs, Qt plugins, QML modules, MLT profiles, frei0r effects and FFmpeg tools. The verification step probes the extracted MLT modules, runs `bin/verna.exe --setup-report` with the build tools removed from PATH and checks representative effects and transitions.

## <a name="build-craft">Build with KDE Craft (Linux, Windows, macOS)</a>

[Craft](https://community.kde.org/Craft) is a convenient tool for building and packaging Kdenlive and its third-party dependencies across Linux, Windows and macOS.

It is well suited for quickly setting up a working build environment or creating distributable packages. However, manual builds are generally preferred for active development workflows, debugging and dependency customization.

1. Set up Craft as described [here](https://community.kde.org/Craft#Setting_up_Craft). (On Windows choose MinGW as compiler!)
2. Start building kdenlive. You can simply run `craft --option kdenlive.version=master kdenlive`
3. Within the craft environment running Kdenlive is as simple as `kdenlive`

### Tips for Craft

* If you want to compile kdenlive in debug mode, you can do so by running `craft --buildtype Debug kdenlive`
* If you want to compile the stable version instead of the master branch with that last changes, remove `--option kdenlive.version=master` from the craft command: `craft kdenlive`
* If you want to compile a specific branch from the kdenlive repository use `craft --option kdenlive.version=master --option kdenlive.branch=BRANCHNAME kdenlive` where `BRANCHNAME` is the name of the branch.
* With Craft you can also easily package Kdenlive as `.dmg`, `.exe` or `.appimage` (depending on your platform): `craft --target=master --package kdenlive` The output can be found in `CraftRoot/tmp`
* For more instructions and tips on Craft see https://community.kde.org/Craft

## Optional advanced development tools

### Debugging

Having debug symbols helps getting much more useful information from crash logs or analyzers outputs; this is enabled at configure stage.
- append `-DCMAKE_BUILD_TYPE=Debug` to `cmake` line of kdenlive and/or mlt


### Running tests

Kdenlive test coverage is focused mostly on timeline model code (extending tests to more parts is highly desired). To run those tests, append to `cmake` line for the build `-DBUILD_TESTING=ON` and execute `ctest` to run them.

### Fuzzer

Kdenlive embeds a fuzzing engine that can detect crashes and auto-generate tests. It requires to have clang installed (generally in `/usr/bin/clang++`). This can be activated in `cmake` line with:
`-DBUILD_FUZZING=ON -DCMAKE_CXX_COMPILER=/usr/bin/clang++`

To learn more fuzzing especially in the context of Kdenlive read this [blog post][fuzzer-blog].

### Help file for QtCreator, KDevelop, etc.

You can automatically build and install a `*.qch` file with the doxygen docs about the source code to use it with your IDE like Qt Assistant, Qt Creator or KDevelop. This can be activated in `cmake` line with:
`-DBUILD_QCH=ON`

You can find the `kdenlive.qch` at `build/src` and after `make install` at `${CMAKE_INSTALL_PREFIX}/lib/cmake/kdenlive`

To add the `kdenlive.qch` file to Qt Creator, select **Tools** > **Options** > **Help** > **Documentation** > **Add**.

### Speeding up compilations

Ninja build systems, compared to make, seems faster and better detecting which files are necessary to rebuild. You can enable it appending `-GNinja` to `cmake` line
CCache also helps: `-DCMAKE_CXX_COMPILER_LAUNCHER=ccache`

If you don't need tests, disabling them will also save build time (and disk space). Append to your `cmake` line `-DBUILD_TESTING=OFF`

### Analyzers

You can configure Kdenlive to embed tooling for runtime analysis, for example appending to cmake line:
`-DCMAKE_CXX_COMPILER=/usr/bin/clang++ -DECM_ENABLE_SANITIZERS='address'`

This one will report in terminal all memory handling errors found during execution.

### Building OpenCV tracking module

MLT/Kdenlive tracking effect relies on a "contrib" a OpenCV module that is not shipped by distributions.
We build it in our AppImage but you may want it on your system (note OpenCV deserves its reputation of being difficult to build!).

```bash
wget https://github.com/opencv/opencv/archive/4.5.5.tar.gz -O opencv-4.5.5.tar.gz
wget https://github.com/opencv/opencv_contrib/archive/4.5.5.tar.gz -O opencv_contrib-4.5.5.tar.gz
tar xaf opencv-4.5.5.tar.gz
tar xaf opencv_contrib-4.5.5.tar.gz
cd opencv-4.5.5
mkdir build
cd build
# Important: if want to install to the default location
# (ie. you left INSTALL_PREFIX empty in the previous step where we configured it)
# remove -DCMAKE_INSTALL_PREFIX=$INSTALL_PREFIX from the next command!
cmake .. -DCMAKE_INSTALL_PREFIX=$INSTALL_PREFIX \
  -DOPENCV_EXTRA_MODULES_PATH=../../opencv_contrib-4.5.5/modules \
  -DOPENCV_GENERATE_PKGCONFIG=ON -DBUILD_LIST=tracking -DOPENCV_BUILD_3RDPARTY_LIBS=OFF
make install
```

Then you will have to rebuild MLT appending `-DMOD_OPENCV=ON` to `cmake` line!

### Building frei0r

You may be interested in building latest frei0r effects library. So get dependencies, clone repository, and build-install:

```bash
sudo apt build-dep frei0r
git clone https://github.com/dyne/frei0r.git
cd frei0r
mkdir build
cd build
cmake .. -GNinja -DWITHOUT_OPENCV=true -DCMAKE_INSTALL_PREFIX=$INSTALL_PREFIX
```


### Building in Docker

It is possible to run the above commands inside a container, with a fresh Ubuntu for example.
Note that Kdenlive cannot be easily run from inside the Docker container as it is a GUI application.

```bash
# Spin up a Docker container
# The --rm flag removes the container after it is stopped.
docker run -it --rm ubuntu:22.04

# Now install the dependencies etc.
# Note that you are root in the container, and sudo neither exists nor works.
apt install …

# When you are done, exit
exit
```

## Translating Verna Studio

Verna Studio uses KDE's internationalization (i18n) system for translations. Polish translations live in [`po/pl/verna.po`](../po/pl/verna.po) in this repository; edit them there and include the change in your pull request.

The local translation workflow described below is for debugging purposes only. It can be useful when debugging translation issues or verifying translations work correctly in your local build in case you added or updated strings in the codebase.

**Note**: All text that should be translatable must use one of KDE's i18n functions like `i18nc()`, `i18np()`, etc. For more information about these functions, see the [KI18n documentation](https://api.kde.org/frameworks/ki18n/html/prg_guide.html).

#### Prerequisites

Make sure you have the required tools installed (extractrc, gettext):

```bash
# Arch Linux
sudo pacman -S gettext kde-dev-scripts

# Debian/Ubuntu
sudo apt install gettext kde-dev-utils
```

#### Translation Workflow

1. **Extract strings (creates `.pot` file with all translatable strings from the source code)**: `bash extract_i18n_strings.sh`
2. **Update existing translation (updates `.po` file)**: `msgmerge --update po/fi/verna.po po/verna.pot`
3. **Edit translations**: Modify the `msgstr` entries in the `.po` file
4. **Compile translations (creates .mo file)**: `msgfmt -o po/fi/verna.mo po/fi/verna.po`
5. **Test**: Run Verna Studio (Switch to the target language via Settings | Configure Language)

[fuzzer-blog]: https://kdenlive.org/en/2019/03/inside-kdenlive-how-to-fuzz-a-complex-gui-application/
