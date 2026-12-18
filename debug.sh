#!/bin/sh
set -eu
cd "$(dirname "$0")"
exec make debug ARCH=x86_64 "$@"
