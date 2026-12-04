#!/usr/bin/env python3
"""Construye las tablas de resultados a partir de las corridas guardadas."""

import csv
import re
import statistics
from pathlib import Path

from verificar_resultados import cargar, media, p95

RAIZ = Path(__file__).resolve().parents[1]
SALIDA = RAIZ / 'resultados' / 'tablas'


def escribir(nombre, columnas, filas):
    with (SALIDA / nombre).open('w', newline='', encoding='utf-8') as archivo:
        salida = csv.writer(archivo)
        salida.writerow(columnas)
        salida.writerows(filas)


def main():
    datos = cargar()
    SALIDA.mkdir(exist_ok=True)
    preparacion = (RAIZ / 'resultados' / 'preparacion_trazas.log').read_text(encoding='utf-8')
    trazas = []
    for nombre, cantidad, inicio, fin, duracion in re.findall(
        r'Traza (\d+)\s+paquetes,primer_ts_us,ultimo_ts_us,duracion_us,primer_destino\s+'
        r'(\d+),(\d+),(\d+),(\d+),[^\r\n]+', preparacion
    ):
        trazas.append([nombre, cantidad, inicio, fin, int(duracion) / 1_000_000])
    if len(trazas) != 3:
        raise ValueError('Falta la inspección de alguna de las tres capturas')
    escribir('trazas.csv', ['captura', 'paquetes_IPv4', 'primer_ts_us', 'ultimo_ts_us',
                            'duracion_s'], trazas)
    duracion_us = datos['duracion_us']
    intervalos = []
    for periodo in (10, 30, 60, 120):
        cantidad = (duracion_us + periodo * 1_000_000 - 1) // (periodo * 1_000_000)
        comparaciones = sum(int(fila['T']) == periodo for fila in datos['semillas'][42])
        intervalos.append([periodo, duracion_us / 1_000_000, cantidad, comparaciones,
                           comparaciones * len(datos['semillas'])])
    escribir('intervalos.csv', ['T_s', 'D_s', 'Q', 'comparaciones_por_semilla',
                               'comparaciones_cinco_semillas'], intervalos)

    resumen = datos['resumen']
    escribir('precision_memoria.csv', list(resumen[0]), [fila.values() for fila in resumen])
    cache = datos['cache']
    escribir('cache.csv', list(cache[0]), [fila.values() for fila in cache])
    validacion = datos['validacion_cache']
    escribir('validacion_cache.csv', list(validacion[0]), [fila.values() for fila in validacion])

    totales, medios = [], []
    for nombre in ('dias_25_26', 'dias_25_26_semillas_distintas', 'dias_26_30'):
        filas = datos[nombre]['filas']
        total = datos[nombre]['total']
        n_a, n_b = int(total['total_paquetes_a']), int(total['total_paquetes_b'])
        exacto = int(total['L_exacto'])
        estimado = float(total['L_estimado'])
        totales.append([nombre, n_a, n_b, abs(n_a - n_b), exacto, estimado,
                        exacto / (n_a + n_b), estimado / (n_a + n_b),
                        abs(estimado / exacto - 1), (n_a + n_b - exacto) // 2])
        errores = [abs(float(fila['L_estimado']) / int(fila['L_exacto']) - 1)
                   for fila in filas if int(fila['L_exacto'])]
        medios.append([nombre, len(filas), media(filas, 'r_exacto'),
                       media(filas, 'r_estimado'), statistics.fmean(errores), p95(errores)])

    consecutivos = [fila for fila in datos['semillas'][42] if fila['T'] == '60']
    errores = [abs(float(fila['L_estimado_512']) / int(fila['L_exacto']) - 1)
               for fila in consecutivos if int(fila['L_exacto'])]
    medios.append(['26_consecutivo', len(consecutivos), media(consecutivos, 'r_exacto'),
                   media(consecutivos, 'r_estimado_512'), statistics.fmean(errores), p95(errores)])
    escribir('totales_dias.csv', ['comparacion', 'N_a', 'N_b', 'abs_delta_N', 'L_exacto',
             'L_estimado', 'r_exacto', 'r_estimado', 'error_relativo', 'solapamiento_cuentas'], totales)
    escribir('comparaciones_r.csv', ['comparacion', 'ventanas', 'r_exacto_medio',
             'r_estimado_medio', 'error_relativo_medio', 'error_relativo_p95'], medios)

    ventanas = []
    for a, b in zip(datos['dias_25_26']['filas'], datos['dias_26_30']['filas']):
        ventanas.append([a['q'], a['L_exacto'], a['L_estimado'], a['r_exacto'],
                         b['L_exacto'], b['L_estimado'], b['r_exacto']])
    escribir('ventanas_dias.csv', ['q', 'L_exacto_25_26', 'L_estimado_25_26', 'r_exacto_25_26',
             'L_exacto_26_30', 'L_estimado_26_30', 'r_exacto_26_30'], ventanas)

    top = datos['top'][:5]
    escribir('destinos.csv', list(top[0]), [fila.values() for fila in top])

    registro = (RAIZ / 'resultados' / 'pruebas.log').read_text(encoding='utf-8')
    pesos = re.search(r'Mediana de \|Cji\| \((\d+) pesos\): ([\d.eE+-]+)', registro)
    ip = re.search(r'IP única \(c=(\d+), k=(\d+)\): ([\d.eE+-]+)', registro)
    diferencia = re.search(r'Muestra de prueba.*diferencia relativa ([\d.eE+-]+)', registro)
    if not all((pesos, ip, diferencia)):
        raise ValueError('Faltan las mediciones de validación en resultados/pruebas.log')
    escribir('verificacion.csv', ['prueba', 'parametro', 'resultado'], [
        ['mediana_pesos', pesos.group(1), pesos.group(2)],
        ['IP_unica', f'c={ip.group(1)},k={ip.group(2)}', ip.group(3)],
        ['cache_sintetico', 'T=10,B=4096', diferencia.group(1)],
    ])
    print('Tablas guardadas en resultados/tablas/')


if __name__ == '__main__':
    main()
