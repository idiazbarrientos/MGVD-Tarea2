#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

if command -v make >/dev/null 2>&1; then
    make all
    exit
fi

cxx=${CXX:-g++}
sufijo=""
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) sufijo=".exe" ;;
esac
mkdir -p build
"$cxx" ${CPPFLAGS:-} ${CXXFLAGS:--O3 -std=c++17 -Wall -Wextra -Wpedantic} \
    src/main.cpp src/cauchy.cpp src/traza.cpp ${LDFLAGS:-} -o "build/mgvd${sufijo}"
"$cxx" ${CPPFLAGS:-} ${CXXFLAGS:--O3 -std=c++17 -Wall -Wextra -Wpedantic} \
    src/pcap2bin.cpp ${LDFLAGS:-} -o "build/pcap2bin${sufijo}"
