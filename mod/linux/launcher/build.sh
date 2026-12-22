#!/bin/sh
# Build build/roadside_linux_launcher (Linux only, 64-bit). Static, so that it
# runs on any distribution. Usage: sh build.sh
set -e
cd "$(dirname "$0")"
out=../../../build
mkdir -p "$out"
${LINUX_CXX:-g++} -O2 -s -static -std=c++17 -Wall -Wextra -o "$out/roadside_linux_launcher" \
    main.cpp steam_search.cpp message.cpp clean_env.cpp detach.cpp
echo "built $out/roadside_linux_launcher"
