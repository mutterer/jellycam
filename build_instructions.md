# Building JellyCam and ScrollCam

These instructions build firmware for the **original Raspberry Pi Pico
(RP2040, 2 MiB flash)**. You do not need to compile anything to use the ready-made
UF2 files in `firmware-images/`.

Install the compiler and download the dependencies separately; they are not
included in this repository. The commands below use a Linux shell and keep SDK
checkouts in `$HOME/pico-deps`, outside the project. Run the final configure and
build commands from this repository's root.

## Required software

- **Git**, to download the SDK and TinyUSB.
- **CMake 3.20 or newer**, plus Make (or Ninja).
- **Python 3**, used to generate ScrollCam's initial FAT12 filesystem.
- A **native C/C++ compiler**, used for build utilities such as picotool.
- An **Arm bare-metal C/C++ compiler**, `arm-none-eabi-gcc` and
  `arm-none-eabi-g++`, with Newlib and the C++ standard library. The compiler
  used for the preserved releases was **Arm GNU Toolchain 13.2.Rel1**.
- **Pico SDK 2.2.0** and the **TinyUSB revision** listed below.

On Debian/Ubuntu, install the build packages with:

```sh
sudo apt update
sudo apt install git cmake make python3 build-essential \
  gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib
```

This follows the [Pico SDK's Linux setup instructions](https://github.com/raspberrypi/pico-sdk/blob/2.2.0/README.md#unix-command-line).
Distribution packages may provide a compiler version different from 13.2.Rel1.
To match that version, download the **13.2.Rel1 arm-none-eabi** package for your
host from [Arm GNU Toolchain downloads](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads),
extract it outside the repository, and add its `bin` directory to `PATH`.
Choose `arm-none-eabi`, rather than the Linux-targeting `arm-none-linux-gnueabihf`.

For macOS or Windows host setup, follow Raspberry Pi's
[C/C++ SDK installation guide](https://www.raspberrypi.com/documentation/microcontrollers/c_sdk.html).
Install the same dependencies and use absolute SDK checkout paths in the CMake
command below; the shell commands here are written for Linux.

Check the installation:

```sh
cmake --version
python3 --version
arm-none-eabi-gcc --version
arm-none-eabi-g++ --version
```

## Download the SDK and TinyUSB

Use the revisions recorded for this project, rather than a moving development
branch:

```sh
mkdir -p "$HOME/pico-deps"
git clone https://github.com/raspberrypi/pico-sdk.git "$HOME/pico-deps/pico-sdk"
git -C "$HOME/pico-deps/pico-sdk" checkout a1438dff1d38bd9c65dbd693f0e5db4b9ae91779
git -C "$HOME/pico-deps/pico-sdk" submodule update --init --recursive

git clone https://github.com/hathach/tinyusb.git "$HOME/pico-deps/tinyusb"
git -C "$HOME/pico-deps/tinyusb" checkout befe85e0e07afc0c87ca78598821c461d4229bc5
```

The first revision is Pico SDK **2.2.0**. This project uses the separate TinyUSB
checkout's board support and USB stack, even though the SDK also has a TinyUSB
submodule. See [TinyUSB's setup documentation](https://docs.tinyusb.org/en/stable/getting_started.html)
for background. Internet access is needed for these downloads.

## Configure and compile

From the project root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DBOARD=raspberry_pi_pico \
  -DPICO_SDK_PATH="$HOME/pico-deps/pico-sdk" \
  -DTINYUSB_PATH="$HOME/pico-deps/tinyusb"
cmake --build build --parallel 4
```

Alternatively, export `PICO_SDK_PATH` and `TINYUSB_PATH` before configuring;
CMake reads them when it first creates its cache. If your Arm compiler is not
on `PATH`, append `-DPICO_TOOLCHAIN_PATH="/absolute/path/to/extracted-toolchain"`
to the configure command. This path is the toolchain directory containing
`bin/`, not the `bin/` directory itself.

On the first build, the SDK can download and compile its matching **picotool**
utility. This requires internet access and the native C/C++ compiler. A
separately installed compatible picotool can be selected with
`-Dpicotool_DIR="/absolute/path/to/directory-containing-picotoolConfig.cmake"`.
Picotool generates UF2 files during the build; flashing by copying a UF2 does
not require running it manually.

Build just one demo with:

```sh
cmake --build build --target JellyCam --parallel 4
cmake --build build --target ScrollCam --parallel 4
```

The results are **`build/JellyCam.uf2`** and **`build/ScrollCam.uf2`**. Normal
builds leave the preserved images in `firmware-images/` unchanged. The other
`.elf`, `.bin`, `.map`, `.hex`, and generated files are build outputs.

CMake caches dependency and compiler paths. After moving dependencies or
switching toolchains, use a fresh build directory (for example `-B build-new`)
in both commands, or delete only the generated `build/` directory and configure
again. If configuration fails, resolve that error before compiling.

## Flash and edit the message

Hold **BOOTSEL** while connecting the Pico over USB, then copy the desired UF2
from `build/` to the **RPI-RP2** drive. The Pico restarts automatically. Select
**JellyCam** or **ScrollCam** in your camera application; some browsers show
**UVC Control** instead.

ScrollCam's source default is `scroll/fs/MESSAGE.TXT`. Editing this file and
rebuilding changes the initial filesystem embedded in the firmware. An existing
PICOTEXT filesystem survives firmware updates, so reflashing does **not** replace
its saved message. To update a previously used Pico, edit `MESSAGE.TXT` on the
**PICOTEXT** USB drive, close the camera, and safely eject the drive to save.

## Optional checks

After building both targets, compare their compiled USB video descriptors:

```sh
python3 scroll/tests/check_video_mode.py build "$(command -v arm-none-eabi-nm)"
```

Renderer and USB scheduling checks also need a native `cc` compiler:

```sh
python3 jelly/tests/check_renderer.py build "$(command -v arm-none-eabi-nm)"
python3 jelly/tests/check_transport.py
```

The supported video mode is **QCIF (176 × 144), 10 fps, uncompressed YUY2**.
Each frame contains 50,688 bytes; two frame buffers occupy 101,376 bytes before
stacks and USB state. Rendering runs on core 1 while core 0 services USB.
These host checks do not replace testing capture on a Pico.

To verify the preserved firmware files on Linux, run
`sha256sum -c firmware-images/SHA256SUMS` from the project root. On macOS, use
`shasum -a 256 -c firmware-images/SHA256SUMS`.
