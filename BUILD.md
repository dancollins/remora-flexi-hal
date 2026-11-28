# Building the firmware

The FlexiHAL firmware is built with [Mbed CE](https://github.com/mbed-ce/mbed-os),
the community-maintained continuation of Arm Mbed OS. The build runs in a Docker
container, so the same steps work on Linux, macOS, Windows and GitHub Actions.

The sources in `Firmware/FirmwareSource/Remora-OS5` are compiled in place. The
Mbed CE build itself (CMake project, board target, configuration and container)
lives in `Firmware/FirmwareSource/Remora-CE`. The older Mbed Studio project in
`Remora-OS5` is still there and builds the same sources.

## Quick start (Docker)

You need Docker and git. From the repository root:

```sh
git clone --recurse-submodules <this repo>
cd remora-flexi-hal

docker build -t remora-ce Firmware/FirmwareSource/Remora-CE/docker
docker run --rm -v "$PWD":/work remora-ce
```

Windows (PowerShell):

```powershell
docker build -t remora-ce Firmware/FirmwareSource/Remora-CE/docker
docker run --rm -v "${PWD}:/work" remora-ce
```

The output is written to `Firmware/FirmwareSource/Remora-CE/out/`:

| File | Use |
|---|---|
| `firmware.bin` | Flash this with `flash_flexi` (see below) |
| `firmware.hex` | The same image as Intel HEX, for other flashing tools |
| `firmware.elf` | With symbols, for debugging and disassembly |
| `SHA256SUMS` | Checksums of the three files |

Notes:

- The first build takes a while. Mbed CE fetches its own dependencies (the
  STM32 HAL, CMSIS) and sets up a Python environment in
  `Remora-CE/mbed-os/venv`. That needs network access to GitHub and PyPI.
  Later builds reuse both and only recompile what changed. On Windows the
  bind-mounted source tree makes every step slower than on Linux.
- If you cloned without `--recurse-submodules`, `build.sh` fetches the Mbed CE
  submodule for you. You can also run `git submodule update --init`.
- Extra CMake options go on the end of the `docker run` command, for example
  `docker run --rm -v "$PWD":/work remora-ce -DREMORA_OPT=-O2`.
- Builds are reproducible for a given toolchain: checkout paths are stripped,
  so the same commit built with the same container image gives a
  byte-identical `firmware.bin` on any machine. The image's base and packages
  are not pinned, so an image built later may have a newer compiler and give
  different bytes. That is not an error in itself.
- Each `docker run` builds with the defaults plus the options on that command
  line. Options from an earlier build are not remembered.
- Podman works the same way. Add `:Z` to the volume on SELinux hosts
  (`-v "$PWD":/work:Z`).

## Native build (no container)

On Ubuntu 24.04, install the same packages as the Dockerfile:

```sh
sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi \
    libstdc++-arm-none-eabi-newlib cmake ninja-build python3-venv git
Firmware/FirmwareSource/Remora-CE/build.sh
```

`build.sh` throws away `build/` or `mbed-os/venv` if they were created at a
different path or on a different system, so you can switch between native and
container builds.

## Build options

| CMake option | Default | Meaning |
|---|---|---|
| `-DREMORA_OPT=-O2` | `-Os` | Optimisation for the Remora sources only. Mbed CE itself stays at its Release profile (`-Os`). |
| `-DFLEXIHAL_UF2=ON` | `OFF` | Link at 0x08010000, after the UF2 bootloader, instead of 0x08000000. Untested, and no `.uf2` conversion is set up. |
| `-DSTEP_LEN_TICKS=n` | 1 | Base-thread periods STEP is held high (8.33 µs each at 120 kHz) |
| `-DSTEP_SPACE_TICKS=n` | 1 | Minimum base-thread periods STEP is low between pulses |

The maximum step rate per joint is `120000 / (STEP_LEN_TICKS + STEP_SPACE_TICKS)`,
60 kHz with the defaults. Set `STEP_TICKS` in `LinuxCNC/Components/Flexi/flexi.h`
to the same sum and rebuild the component (`sudo halcompile --install flexi.c`),
so LinuxCNC never asks for more than the firmware can output. Update the
firmware and the component together: with new firmware and an old component,
LinuxCNC can command up to 120 kHz, and fast moves get following errors. CI
artifacts have the step length in their name (`…-steplen1`).

Step pulse widths are nominal. Each edge is written from the base-thread
interrupt, which can occasionally be held off, so a single pulse can be a few
µs shorter or longer. With the defaults, the shortest pulse measured on a
FlexiHAL was 5.5 µs and the median about 8 µs.

## GitHub Actions

`.github/workflows/firmware-mbed-ce.yml` builds the container and the firmware
on every push or pull request that touches the firmware. It uploads
`firmware.bin`, `.hex`, `.elf` and `SHA256SUMS` as a build artifact, and lists
the checksums in the run summary. Use **Run workflow** on the Actions tab to
build with a different optimisation level or step pulse length.

## Flashing

The default build is linked at 0x08000000, the same as the binary in
`Firmware/FirmwareBin/FLEXIHAL`. Flash it from the Pi with the script in
`Tools/Pi Scripts/Pi4` or `Pi5`:

```sh
~/flash_flexi /path/to/firmware.bin
```

The script puts the STM32 into its ROM serial bootloader (BOOT0 and NRST on the
Pi header), writes the image with `stm32flash` and resets the board. Use a full
path: the script changes to your home directory before flashing. Stop
LinuxCNC first, including its realtime part (`halrun -U` clears a stuck
shutdown).

Flashing at 0x08000000 replaces the UF2 bootloader. To restore it, see the main
README.

The firmware console is USART1 (PA9/PA10, 115200 baud 8N1), the same UART the
Pi uses for flashing. `stm32flash` leaves the port at 8E1, so set 8N1
explicitly or the output is garbled. On the Pi:

```sh
stty -F /dev/ttyAMA0 115200 cs8 -parenb -cstopb raw -echo
cat /dev/ttyAMA0   # then run ~/reset_flexi in another shell
```

A healthy boot ends with `## Entering IDLE state`.

To go back to the original firmware, flash
`Firmware/FirmwareBin/FLEXIHAL/firmware.bin` the same way.

## How the Mbed CE build differs from the Mbed Studio build

- **Target**: `Remora-CE/custom_targets/TARGET_FLEXIHAL` is Mbed CE's
  NUCLEO_F446RE pin map with the same entries added and removed as
  `Remora-OS5/TARGET_FLEXIHAL`. Changed lines are marked `FLEXIHAL`. The
  clocks use Mbed CE's standard 180 MHz setup with the 25 MHz crystal (falling
  back to HSI), which gives the same SYSCLK, APB1 and APB2 clocks (180, 45 and
  90 MHz) as the Mbed 5 `system_clock.c`.
- **API shims**: `Remora-CE/compat/mbed_os5_compat.h` provides `wait()` and
  `wait_ms()`, which were removed in Mbed OS 6, as the same busy-waits. It is
  force-included, so no `Remora-OS5` source needed changing.
- **Toolchain**: GCC, the only toolchain Mbed CE supports, instead of Arm
  Compiler 6 at `-Oz`. The image is larger (about 365 KB against 150 KB),
  mostly because `std::cout` in `hardwarePwm.cpp` pulls in GCC's iostream
  code. It fits easily in the 512 KB of flash. Base-thread timing is within a
  few percent of the original.
- **Vector table**: the Mbed Studio build sets `VTOR` to 0x08010000 (for the UF2
  bootloader) although its shipped binary is linked at 0x08000000. From the
  disassembly, it appears to work only because every interrupt the firmware
  uses is installed with `NVIC_SetVector()`, which would leave the fault
  handlers pointing into unrelated code. The Mbed CE build sets `VTOR` to the
  address it is linked at, so Mbed's fault report on the console should work.
