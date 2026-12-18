#!/bin/sh
set -eu
if ! command -v brew >/dev/null 2>&1; then
    echo 'Install Homebrew from https://brew.sh, then run make setup again.' >&2
    exit 1
fi
brew install i686-elf-gcc x86_64-elf-gcc aarch64-elf-gcc nasm qemu mtools dosfstools python
