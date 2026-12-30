#!/bin/sh
set -eu
cd "$(dirname "$0")"
export IDF_TARGET=esp32s3 IDF_COMPONENT_MANAGER=0
idf.py build
(cd build && python -m esptool --chip esp32s3 merge_bin -o ../sim.bin @flash_args)
