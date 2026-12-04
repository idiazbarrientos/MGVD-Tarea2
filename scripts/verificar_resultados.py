"""Comprueba la consistencia de las corridas y sus estadísticas."""
from __future__ import annotations
import csv
import math
import re
import statistics
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[1]
SEMILLAS = (42, 7, 1234, 2026, 65537)
PERIODOS = (10, 30, 60, 120)
FILAS = (32, 128, 512)

def leer_csv(nombre):
    with (RAIZ / 'resultados' / nombre).open(encoding='utf-8-sig', newline='') as f:
        return list(csv.DictReader(f))

def log(nombre):
    texto = (RAIZ / 'resultados' / nombre).read_text(encoding='utf-8')
    return dict(re.findall(r'(\w+)=([^\s]+)', texto))

def p95(valores):
    return sorted(valores)[math.ceil(0.95 * len(valores)) - 1]

def media(filas, clave):
    return statistics.fmean(float(f[clave]) for f in filas if f[clave] != '')

def cargar():
    resumen = leer_csv('resumen_consecutivos.csv')
    por_semilla = {s: leer_csv(f'consecutivos_semilla_{s}.csv') for s in SEMILLAS}
    d_us = int(log('consecutivos_semilla_42.log')['duracion_observada_us'])
    datos = {'resumen': resumen, 'semillas': por_semilla, 'duracion_us': d_us,
             'cache': leer_csv('medicion_cache.csv'),
             'validacion_cache': leer_csv('validacion_cache_26.csv'),
             'top': leer_csv('top_ips_26_30.csv')}
    if {(int(f['T']), int(f['k'])) for f in resumen} != {(t,k) for t in PERIODOS for k in FILAS}:
        raise ValueError('El resumen debe cubrir las doce combinaciones T/k')
    for t in PERIODOS:
        referencia = None
        for s, registros in por_semilla.items():
            filas = [f for f in registros if int(f['T']) == t]
            esperadas = max(0, (d_us + t*1_000_000 - 1)//(t*1_000_000) - 2)
            if [int(f['q']) for f in filas] != list(range(2, esperadas+2)):
                raise ValueError(f'Comparaciones Q-2 incorrectas: T={t}, semilla={s}')
            exactos = [(f['q'], f['N_actual'], f['N_anterior'], f['L_exacto']) for f in filas]
            if referencia is not None and exactos != referencia:
                raise ValueError('La referencia exacta cambió entre semillas')
            referencia = exactos
            for f in filas:
                n, p, l = int(f['N_actual']), int(f['N_anterior']), int(f['L_exacto'])
                if not abs(n-p) <= l <= n+p:
                    raise ValueError('Distancia exacta fuera de sus cotas')
                if not math.isclose(float(f['r_exacto']), l/(n+p), rel_tol=1e-12):
                    raise ValueError('r exacto no coincide con L/(N actual+N anterior)')
        for k in FILAS:
            filas = [f for registros in por_semilla.values() for f in registros if int(f['T']) == t]
            razones = [float(f[f'L_estimado_{k}']) / int(f['L_exacto']) for f in filas if int(f['L_exacto'])]
            errores = [abs(r-1) for r in razones]
            fila = next(f for f in resumen if int(f['T']) == t and int(f['k']) == k)
            valores = {'error_relativo_medio': statistics.fmean(errores),
                       'error_relativo_p95': p95(errores),
                       'sd_estimado_sobre_exacto': statistics.stdev(razones),
                       'sd_teorica_pi_sobre_2_raiz_k': math.pi/(2*math.sqrt(k))}
            for clave, valor in valores.items():
                if not math.isclose(float(fila[clave]), valor, rel_tol=1e-11, abs_tol=1e-12):
                    raise ValueError(f'Resumen desactualizado: {clave}, T={t}, k={k}')
    for nombre in ['dias_25_26', 'dias_25_26_semillas_distintas', 'dias_26_30']:
        filas, total = leer_csv(nombre+'.csv'), log(nombre+'.log')
        if len(filas) != int(total['intervalos_comparados']):
            raise ValueError('Cantidad de comparaciones entre días inconsistente')
        for f in filas:
            n,p,l = int(f['N_a']),int(f['N_b']),int(f['L_exacto'])
            if not abs(n-p) <= l <= n+p:
                raise ValueError('L entre días fuera de cotas')
            if not math.isclose(float(f['r_exacto']), l/(n+p), rel_tol=1e-12):
                raise ValueError('r entre días inconsistente')
        n,p,l = int(total['total_paquetes_a']),int(total['total_paquetes_b']),int(total['L_exacto'])
        if not abs(n-p) <= l <= n+p or int(total['abs_diferencia_N']) != abs(n-p):
            raise ValueError('Total entre días inconsistente')
        datos[nombre] = {'filas':filas,'total':total}
    for f in datos['cache']:
        n,c = int(f['paquetes_intervalo']), int(f['llamadas_actualizar'])
        if not math.isclose(float(f['fraccion_llamadas']),c/n,rel_tol=1e-12):
            raise ValueError('Fracción de caché inconsistente')
    for f in datos['top']:
        if int(f['contribucion']) != abs(int(f['N_a'])-int(f['N_b'])):
            raise ValueError('Contribución de destino inconsistente')
        for lado in ['a','b']:
            if f[f'protocolo_{lado}']:
                if not math.isclose(float(f[f'fraccion_firma_{lado}']),int(f[f'paquetes_firma_{lado}'])/int(f[f'N_{lado}']),rel_tol=1e-12):
                    raise ValueError('Fracción de firma inconsistente')
    return datos

if __name__ == '__main__':
    cargar()
    print('Resultados verificados: 5 semillas, 12 combinaciones, Q-2, errores, r, caché y ranking.')
