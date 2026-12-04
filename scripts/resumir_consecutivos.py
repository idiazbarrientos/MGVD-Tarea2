#!/usr/bin/env python3
"""Resume el barrido de intervalos y genera la figura de r para cada T."""

from __future__ import annotations

import argparse
import csv
import math
import statistics
from collections import defaultdict
from pathlib import Path


FILAS = (32, 128, 512)
BYTES_CELDA_CACHE = 16  # uint64_t cuenta + uint32_t IP y padding habitual.


def percentil_95(valores: list[float]) -> float:
    ordenados = sorted(valores)
    if not ordenados:
        return math.nan
    return ordenados[math.ceil(0.95 * len(ordenados)) - 1]


def cargar(rutas: list[Path]):
    por_t_k: dict[tuple[int, int], list[dict]] = defaultdict(list)
    por_t: dict[int, list[dict]] = defaultdict(list)
    for ruta in rutas:
        with ruta.open(newline="", encoding="utf-8") as archivo:
            for fila in csv.DictReader(archivo):
                fila = {clave: (valor if valor != "" else None) for clave, valor in fila.items()}
                fila["T"] = int(fila["T"])
                fila["semilla"] = int(fila["semilla"])
                fila["q"] = int(fila["q"])
                fila["N_actual"] = int(fila["N_actual"])
                fila["N_anterior"] = int(fila["N_anterior"])
                fila["L_exacto"] = float(fila["L_exacto"])
                fila["memoria_hash_estimada_bytes"] = int(fila["memoria_hash_estimada_bytes"])
                for clave in ("r_exacto", "r_estimado_32", "r_estimado_128", "r_estimado_512"):
                    if fila[clave] is not None:
                        fila[clave] = float(fila[clave])
                por_t[fila["T"]].append(fila)
                for k in FILAS:
                    por_t_k[(fila["T"], k)].append(fila)
    return por_t, por_t_k


def escribir_resumen(destino: Path, por_t_k: dict[tuple[int, int], list[dict]], capacidad: int):
    columnas = [
        "T", "k", "comparaciones", "L_cero", "errores_validos", "error_relativo_medio",
        "error_relativo_p95", "sd_estimado_sobre_exacto", "sd_teorica_pi_sobre_2_raiz_k",
        "memoria_sketch_bytes", "memoria_cache_bytes", "memoria_total_bytes",
        "memoria_hash_estimada_bytes",
    ]
    with destino.open("w", newline="", encoding="utf-8") as archivo:
        escritor = csv.DictWriter(archivo, fieldnames=columnas)
        escritor.writeheader()
        for (periodo, k), filas in sorted(por_t_k.items()):
            errores = []
            razones = []
            ceros = 0
            for fila in filas:
                exacto = fila["L_exacto"]
                estimado = float(fila[f"L_estimado_{k}"])
                if exacto == 0:
                    ceros += 1
                    continue
                errores.append(abs(estimado - exacto) / exacto)
                razones.append(estimado / exacto)
            bytes_sketch = 2 * k * 8
            bytes_cache = capacidad * BYTES_CELDA_CACHE
            escritor.writerow({
                "T": periodo,
                "k": k,
                "comparaciones": len(filas),
                "L_cero": ceros,
                "errores_validos": len(errores),
                "error_relativo_medio": statistics.fmean(errores) if errores else "",
                "error_relativo_p95": percentil_95(errores) if errores else "",
                "sd_estimado_sobre_exacto": statistics.stdev(razones) if len(razones) > 1 else "",
                "sd_teorica_pi_sobre_2_raiz_k": math.pi / (2 * math.sqrt(k)),
                "memoria_sketch_bytes": bytes_sketch,
                "memoria_cache_bytes": bytes_cache,
                "memoria_total_bytes": bytes_sketch + bytes_cache,
                "memoria_hash_estimada_bytes": max(
                    fila["memoria_hash_estimada_bytes"] for fila in filas
                ),
            })


def graficar(destino: Path, por_t: dict[int, list[dict]]):
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError as error:
        raise SystemExit("Falta matplotlib. Instale las dependencias con: python3 -m pip install -r requirements.txt") from error

    figura, ejes = plt.subplots(2, 2, figsize=(13, 8), constrained_layout=True, facecolor="#F6F5F0")
    colores = ["#087F83", "#E98962", "#1D3853", "#D6A542", "#30B9B0"]
    for eje, periodo in zip(ejes.flat, sorted(por_t)):
        eje.set_facecolor("#FFFFFF")
        for borde in eje.spines.values():
            borde.set_color("#D7E0E4")
        filas = por_t[periodo]
        semilla_referencia = min(int(fila["semilla"]) for fila in filas)
        exactos = sorted(
            (fila for fila in filas if int(fila["semilla"]) == semilla_referencia),
            key=lambda fila: int(fila["q"]),
        )
        eje.plot(
            [int(fila["q"]) for fila in exactos],
            [fila["r_exacto"] if fila["r_exacto"] is not None else math.nan for fila in exactos],
            color="#14263D", linewidth=1.8, label="Exacto",
        )
        for indice, semilla in enumerate(sorted({int(fila["semilla"]) for fila in filas})):
            serie = sorted((fila for fila in filas if int(fila["semilla"]) == semilla), key=lambda fila: int(fila["q"]))
            eje.plot(
                [int(fila["q"]) for fila in serie],
                [fila["r_estimado_512"] if fila["r_estimado_512"] is not None else math.nan for fila in serie],
                color=colores[indice % len(colores)], linewidth=1.0, alpha=0.82,
                label=f"Estimado σ={semilla}",
            )
        eje.set_title(f"T = {periodo} s", color="#14263D", fontsize=12, fontweight="bold")
        eje.set_xlabel("Intervalo q", color="#20364D")
        eje.set_ylabel("r = L / (Nq + Nq−1)", color="#20364D")
        eje.tick_params(colors="#697B8D")
        eje.grid(True, color="#D7E0E4", linewidth=0.65, alpha=0.8)
        eje.legend(fontsize=8, frameon=False)
    figura.suptitle("Cambio relativo del tráfico entre intervalos consecutivos (k=512)",
                    color="#14263D", fontsize=14, fontweight="bold")
    figura.savefig(destino, dpi=180, facecolor=figura.get_facecolor())
    plt.close(figura)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("archivos", nargs="+", type=Path, help="CSV producidos por mgvd barrido")
    parser.add_argument("--salida-dir", type=Path, default=Path("resultados"))
    parser.add_argument("--B", type=int, default=4096, help="Capacidad usada en el barrido")
    argumentos = parser.parse_args()
    argumentos.salida_dir.mkdir(parents=True, exist_ok=True)
    por_t, por_t_k = cargar(argumentos.archivos)
    escribir_resumen(argumentos.salida_dir / "resumen_consecutivos.csv", por_t_k, argumentos.B)
    graficar(argumentos.salida_dir / "r_consecutivos.png", por_t)


if __name__ == "__main__":
    main()
