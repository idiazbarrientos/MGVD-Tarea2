#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

bash scripts/construir.sh
cxx=${CXX:-g++}
python_cmd=${PYTHON_CMD:-}
if [[ -z "$python_cmd" ]]; then
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*) python_cmd=python ;;
        *) python_cmd=python3 ;;
    esac
fi
sufijo=""
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) sufijo=".exe" ;;
esac
"$cxx" ${CPPFLAGS:-} ${CXXFLAGS:--O3 -std=c++17 -Wall -Wextra -Wpedantic} \
    -Isrc tests/pruebas.cpp src/cauchy.cpp ${LDFLAGS:-} -o "build/pruebas${sufijo}"
"./build/pruebas${sufijo}"
"$python_cmd" tests/prueba_cli.py "./build/pcap2bin${sufijo}" "./build/mgvd${sufijo}"
