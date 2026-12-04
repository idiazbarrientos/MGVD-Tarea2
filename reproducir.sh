#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

python_cmd=${PYTHON_CMD:-python3}
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) python_cmd=${PYTHON_CMD:-python} ;;
esac
"$python_cmd" -c 'import matplotlib' || exit 1

resumir() {
    local archivos=()
    for semilla in 42 7 1234 2026 65537; do
        archivos+=("resultados/consecutivos_semilla_${semilla}.csv")
    done
    "$python_cmd" scripts/resumir_consecutivos.py --salida-dir resultados "${archivos[@]}"
    "$python_cmd" scripts/resumir_resultados.py
}

# Recalcular tablas y figura sin volver a procesar las capturas.
if [[ ${1:-} == --resumir ]]; then
    resumir
    exit
elif (( $# != 0 )); then
    echo "Uso: ./reproducir.sh [--resumir]" >&2
    exit 2
fi

mkdir -p resultados
bash scripts/construir.sh
{
    "$python_cmd" -c 'from datetime import datetime, timezone; print(datetime.now(timezone.utc).isoformat())'
    "${CXX:-c++}" --version | sed -n '1p'
    "$python_cmd" --version
    "$python_cmd" -c 'import matplotlib; print("Matplotlib", matplotlib.__version__)'
} > resultados/entorno.txt

# Validar la implementación y preparar las tres capturas IPv4.
bash scripts/test.sh 2>&1 | tee resultados/pruebas.log
bash scripts/preparar_trazas.sh 25 26 30 2>&1 | tee resultados/preparacion_trazas.log

programa=./build/mgvd
[[ -x "$programa" ]] || programa=./build/mgvd.exe
dia25=datos/201801251400.bin
dia26=datos/201801261400.bin
dia30=datos/201801301400.bin

# El barrido usa cinco semillas y los prefijos de 32 y 128 filas del sketch de 512.
"$python_cmd" scripts/validar_cache.py "$dia26" > resultados/validacion_cache_26.csv
bash scripts/barrido_consecutivos.sh "$dia26"
"$programa" comparar "$dia25" "$dia26" --T 60 --k 512 --semilla-a 42 --semilla-b 42 --B 4096 \
    > resultados/dias_25_26.csv 2> resultados/dias_25_26.log
"$programa" comparar "$dia25" "$dia26" --T 60 --k 512 --semilla-a 42 --semilla-b 7 --B 4096 \
    > resultados/dias_25_26_semillas_distintas.csv 2> resultados/dias_25_26_semillas_distintas.log
"$programa" comparar "$dia26" "$dia30" --T 60 --k 512 --semilla-a 42 --semilla-b 42 --B 4096 \
    > resultados/dias_26_30.csv 2> resultados/dias_26_30.log
"$programa" top-destinos "$dia26" "$dia30" --top 10 \
    > resultados/top_ips_26_30.csv 2> resultados/resumen_26_30.log

# Medir el costo con y sin caché sobre el primer intervalo cerrado de 60 segundos.
"$python_cmd" scripts/medir_cache.py "$dia26" --programa "$programa" --salida resultados/medicion_cache.csv
resumir
