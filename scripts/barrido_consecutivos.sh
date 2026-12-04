#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

traza=${1:-datos/201801261400.bin}
python_cmd=${PYTHON_CMD:-}
if [[ -z "$python_cmd" ]]; then
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*) python_cmd=python ;;
        *) python_cmd=python3 ;;
    esac
fi
if [[ ! -s "$traza" ]]; then
    echo "No se encontró la traza binaria: $traza" >&2
    echo "Prepárela con scripts/preparar_trazas.sh 26 o indique su ruta." >&2
    exit 1
fi

mkdir -p resultados
programa=./build/mgvd
[[ -x "$programa" ]] || programa=./build/mgvd.exe
firma_traza=$("$python_cmd" -c 'import os,sys; p=os.path.realpath(sys.argv[1]); s=os.stat(p); print(f"{p}:{s.st_size}:{s.st_mtime_ns}")' "$traza")
# Invalidar las corridas guardadas si cambia el ejecutable o sus parámetros.
firma_programa=$("$python_cmd" -c 'import hashlib,sys; print(hashlib.sha256(open(sys.argv[1],"rb").read()).hexdigest())' "$programa")
firma_corrida="${firma_traza}:${firma_programa}:B4096:k32,128,512:T10,30,60,120"
limite_paralelo=${MGVD_MAX_PARALLEL:-3}
if [[ ! "$limite_paralelo" =~ ^[1-9][0-9]*$ ]]; then
    echo "MGVD_MAX_PARALLEL debe ser un entero positivo." >&2
    exit 2
fi

procesar_semilla() {
    local semilla=$1
    local salida="resultados/consecutivos_semilla_${semilla}.csv"
    local registro="resultados/consecutivos_semilla_${semilla}.log"
    local marca="resultados/consecutivos_semilla_${semilla}.meta"
    if [[ -s "$salida" && -f "$marca" && "$(cat "$marca")" == "$firma_corrida" ]]; then
        echo "Semilla ${semilla}: resultado completo existente; se reutiliza." >&2
        return 0
    fi
    echo "Procesando T=10,30,60,120 con semilla ${semilla}" >&2
    rm -f "$marca"
    "$programa" barrido "$traza" --semilla "$semilla" --B 4096 > "${salida}.tmp" 2> "${registro}.tmp"
    mv "${salida}.tmp" "$salida"
    mv "${registro}.tmp" "$registro"
    printf '%s\n' "$firma_corrida" > "$marca"
    cat "$registro" >&2
}

pids=()
for semilla in 42 7 1234 2026 65537; do
    procesar_semilla "$semilla" &
    pids+=("$!")
    if (( ${#pids[@]} >= limite_paralelo )); then
        fallo=0
        for pid in "${pids[@]}"; do wait "$pid" || fallo=1; done
        pids=()
        if (( fallo != 0 )); then exit 1; fi
    fi
done
fallo=0
for pid in "${pids[@]}"; do wait "$pid" || fallo=1; done
if (( fallo != 0 )); then exit 1; fi

archivos=()
for semilla in 42 7 1234 2026 65537; do archivos+=("resultados/consecutivos_semilla_${semilla}.csv"); done
"$python_cmd" scripts/resumir_consecutivos.py --salida-dir resultados "${archivos[@]}"
