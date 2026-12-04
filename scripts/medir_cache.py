#!/usr/bin/env python3
"""Mide llamadas a Actualizar y throughput en un intervalo de 60 segundos."""

from __future__ import annotations

import argparse
import csv
import re
import struct
import subprocess
import tempfile
import time
from pathlib import Path


T_US = 60_000_000
TAM_REGISTRO = 24
FORMATO = struct.Struct("<QIIHHHBB")
CAPACIDADES = (256, 4096, 65536, 0)


def recortar_intervalo(origen: Path, destino: Path) -> int:
    """Guarda el primer intervalo cerrado y un paquete centinela del siguiente."""
    inicio = None
    cantidad_intervalo = 0
    centinela_encontrado = False
    with origen.open("rb") as entrada, destino.open("wb") as salida:
        while registro := entrada.read(TAM_REGISTRO):
            if len(registro) != TAM_REGISTRO:
                raise ValueError("Registro incompleto al final del binario")
            timestamp = FORMATO.unpack(registro)[0]
            if inicio is None:
                inicio = timestamp
            salida.write(registro)
            if timestamp <= inicio + T_US:
                cantidad_intervalo += 1
            else:
                centinela_encontrado = True
                break
    if inicio is None or cantidad_intervalo == 0:
        raise ValueError("La traza está vacía")
    if not centinela_encontrado:
        raise ValueError("La traza no contiene un paquete posterior al primer intervalo de 60 s")
    return cantidad_intervalo


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("traza", type=Path)
    parser.add_argument("--programa", type=Path, default=Path("build/mgvd"))
    parser.add_argument("--salida", type=Path, default=Path("resultados/medicion_cache.csv"))
    argumentos = parser.parse_args()
    if not argumentos.traza.is_file():
        raise SystemExit(f"No se encontró la traza: {argumentos.traza}")
    if not argumentos.programa.is_file() and argumentos.programa.with_suffix(".exe").is_file():
        argumentos.programa = argumentos.programa.with_suffix(".exe")
    if not argumentos.programa.is_file():
        raise SystemExit(f"No se encontró el ejecutable: {argumentos.programa}")

    argumentos.salida.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="mgvd-cache-") as carpeta_temporal:
        muestra = Path(carpeta_temporal) / "primer_intervalo.bin"
        paquetes_intervalo = recortar_intervalo(argumentos.traza, muestra)
        filas = []
        for capacidad in CAPACIDADES:
            inicio = time.perf_counter()
            proceso = subprocess.run(
                [str(argumentos.programa), "consecutivos", str(muestra), "--T", "60",
                 "--k", "512", "--semilla", "42", "--B", str(capacidad), "--modo", "sketch"],
                check=True, capture_output=True, text=True,
            )
            segundos = time.perf_counter() - inicio
            cerrados = re.search(r"paquetes_cerrados=(\d+)", proceso.stderr)
            llamadas = re.search(r"actualizaciones_cerradas=(\d+)", proceso.stderr)
            if cerrados is None or llamadas is None:
                raise RuntimeError(f"No se encontraron las métricas esperadas: {proceso.stderr}")
            n = int(cerrados.group(1))
            c = int(llamadas.group(1))
            if n != paquetes_intervalo:
                raise RuntimeError(f"El programa cerró {n} paquetes; se esperaban {paquetes_intervalo}")
            filas.append({
                "B": capacidad,
                "paquetes_intervalo": n,
                "llamadas_actualizar": c,
                "fraccion_llamadas": c / n if n else "",
                "segundos": segundos,
                "paquetes_por_segundo": n / segundos if segundos else "",
                "memoria_cache_bytes_aprox": capacidad * 16,
            })

    with argumentos.salida.open("w", newline="", encoding="utf-8") as archivo:
        escritor = csv.DictWriter(archivo, fieldnames=filas[0].keys())
        escritor.writeheader()
        escritor.writerows(filas)
    print(f"Intervalo medido: {paquetes_intervalo:,} paquetes; resultados: {argumentos.salida}")


if __name__ == "__main__":
    main()
