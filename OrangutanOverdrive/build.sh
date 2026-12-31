#!/bin/sh
set -eu
cd "$(dirname "$0")"
docker build --platform linux/amd64 -t orangutan-overdrive-builder .
docker run --rm --platform linux/amd64 -v "$PWD:/src" -w /src orangutan-overdrive-builder make package
