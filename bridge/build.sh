#!/usr/bin/env bash
# 编译 Radio Bridge（本机 macOS/Linux 用于模拟验证；Windows 用相同的 cpp 在 VS 中编译）
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
g++ -std=c++17 -O2 -Wall -Wextra -pthread radio_bridge.cpp -o build/radio_bridge
echo "built: $(pwd)/build/radio_bridge"
