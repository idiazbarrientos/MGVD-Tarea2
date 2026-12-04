#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

solo_inspeccionar=false
if [[ ${1:-} == --inspeccionar ]]; then
    solo_inspeccionar=true
    shift
fi
if (( $# == 0 )); then
    set -- 25 26 30
fi
for dia in "$@"; do
    case "$dia" in
        25|26|30) ;;
        *) echo 'Uso: scripts/preparar_trazas.sh [--inspeccionar] [25] [26] [30]' >&2; exit 2 ;;
    esac
done

mkdir -p datos
bash scripts/construir.sh >&2
mgvd=./build/mgvd
pcap2bin=./build/pcap2bin
[[ -x "$mgvd" ]] || mgvd=./build/mgvd.exe
[[ -x "$pcap2bin" ]] || pcap2bin=./build/pcap2bin.exe
base=https://mawi.nezu.wide.ad.jp/mawi/samplepoint-F/2018
carpeta_pcap=${PCAP_DIR:-datos}
tamano_archivo() {
    if [[ -f "$1" ]]; then wc -c < "$1"; else echo 0; fi
}

for dia in "$@"; do
    (
        nombre="201801${dia}1400"
        binario="datos/${nombre}.bin"
        pcap="${carpeta_pcap}/${nombre}.pcap.gz"
        descargado=false
        echo "Traza ${nombre}" >&2
        if [[ -s "$binario" ]]; then
            "$mgvd" inspeccionar "$binario"
            exit
        fi
        if [[ ! -f "$pcap" ]]; then
            pcap="datos/${nombre}.pcap.gz.part"
            descargado=true
            url="${base}/${nombre}.pcap.gz"
            esperado=$(curl --fail --silent --show-error --location --head --connect-timeout 30 "$url" |
                awk 'tolower($1) == "content-length:" { gsub("\r", "", $2); n = $2 } END { print n }')
            [[ "$esperado" =~ ^[0-9]+$ ]] || { echo "No se pudo obtener el tamaño esperado de $url" >&2; exit 1; }
            actual=$(tamano_archivo "$pcap")
            actual=${actual//[[:space:]]/}
            if (( actual > esperado )); then
                echo "El parcial excede el tamaño anunciado ($actual > $esperado); se reinicia." >&2
                rm -f "$pcap"
                actual=0
            fi
            transferencia_completa=false
            for intento in {1..10}; do
                if (( actual == esperado )); then
                    transferencia_completa=true
                    break
                fi
                if curl --fail --silent --show-error --location --connect-timeout 30 \
                    --speed-limit 10240 --speed-time 60 --continue-at - \
                    --output "$pcap" "$url"; then
                    transferencia_completa=true
                    break
                fi
                actual=$(tamano_archivo "$pcap")
                actual=${actual//[[:space:]]/}
                echo "Descarga interrumpida en $actual/$esperado bytes (intento $intento/10); reanudando." >&2
                sleep 5
            done
            actual=$(tamano_archivo "$pcap")
            actual=${actual//[[:space:]]/}
            if [[ "$transferencia_completa" != true || "$actual" != "$esperado" ]]; then
                echo "Descarga incompleta; se conserva $pcap para reanudar." >&2
                exit 1
            fi
        fi
        if ! gzip -t "$pcap"; then
            echo "El gzip no es íntegro; se conserva como $pcap.invalido para diagnóstico." >&2
            mv "$pcap" "$pcap.invalido"
            exit 1
        fi
        if [[ "$solo_inspeccionar" == true ]]; then
            gzip -dc "$pcap" | "$pcap2bin" --ipv6 skip | "$mgvd" inspeccionar -
            if [[ "$descargado" == true ]]; then rm "$pcap"; fi
            exit
        fi

        temporal=$(mktemp "${binario}.XXXXXX")
        trap 'rm -f "$temporal"' EXIT
        gzip -dc "$pcap" | "$pcap2bin" --ipv6 skip > "$temporal"

        # Conservar el binario definitivo solo si terminó la conversión y pasa la inspección.
        "$mgvd" inspeccionar "$temporal"
        mv "$temporal" "$binario"
        if [[ "$descargado" == true ]]; then rm "$pcap"; fi
    )
done
