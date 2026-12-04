"""Mide la diferencia relativa con y sin caché en el primer par cerrado de 10 s."""

import argparse
import csv
from pathlib import Path
import subprocess
import sys


def medir(programa, traza, capacidad):
    salida = subprocess.check_output(
        [str(programa), "consecutivos", traza, "--T", "10", "--k", "128", "--semilla", "42",
         "--B", str(capacidad), "--max-comparaciones", "1"],
        text=True,
    )
    fila = next(csv.DictReader(salida.splitlines()), None)
    if fila is None:
        raise SystemExit("Se necesita al menos un paquete posterior al segundo intervalo de 10 s")
    return fila


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("traza", help="Archivo binario producido por pcap2bin")
    argumentos = parser.parse_args()
    programa = Path(__file__).resolve().parent.parent / "build" / "mgvd"
    if not programa.is_file() and programa.with_suffix(".exe").is_file():
        programa = programa.with_suffix(".exe")
    con_cache = medir(programa, argumentos.traza, 4096)
    sin_cache = medir(programa, argumentos.traza, 0)
    l_cache, l_base = float(con_cache["L_estimado"]), float(sin_cache["L_estimado"])
    diferencia = abs(l_cache - l_base)
    relativa = diferencia / l_base if l_base != 0 else ""

    salida = csv.writer(sys.stdout, lineterminator="\n")
    salida.writerow(["T_s", "k", "semilla", "q", "N_actual", "N_anterior", "L_B4096", "L_B0",
                     "diferencia_absoluta", "diferencia_relativa"])
    salida.writerow([10, 128, 42, con_cache["q"], con_cache["N_actual"], con_cache["N_anterior"],
                     l_cache, l_base, diferencia, relativa])


if __name__ == "__main__":
    main()
