#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/tcp
for src in Radio_send Radio_recv test/tcp_fpga; do
  "${CXX:-c++}" -std=c++17 -Wall -Wextra -DSINCGARS_TCP_LAB "$src.cpp" -lz -o "build/tcp/${src##*/}"
done
