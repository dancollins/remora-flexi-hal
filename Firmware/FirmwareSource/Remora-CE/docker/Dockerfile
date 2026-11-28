# Build environment for the Remora FlexiHAL Mbed CE firmware.
#
#   docker build -t remora-ce Firmware/FirmwareSource/Remora-CE/docker
#   docker run --rm -v "$PWD":/work remora-ce              # from the repo root
#   docker run --rm -v "$PWD":/work remora-ce -DREMORA_OPT=-O2
#
# Output lands in Firmware/FirmwareSource/Remora-CE/out/.
FROM ubuntu:24.04

ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib \
        cmake ninja-build python3 python3-venv python3-pip git ca-certificates \
    && rm -rf /var/lib/apt/lists/*

# The repo is bind-mounted and owned by another uid; let git use it anyway.
RUN git config --global --add safe.directory '*'

WORKDIR /work
ENTRYPOINT ["/work/Firmware/FirmwareSource/Remora-CE/build.sh"]
