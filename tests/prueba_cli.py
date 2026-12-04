"""Prueba el recorrido pcap → binario → intervalos con datos de prueba."""

import csv
import io
from ipaddress import IPv4Address
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory


def trama_ipv4(destino):
    ethernet = bytes(12) + b"\x08\x00"
    ip = struct.pack("!BBHHHBBH4s4s", 0x45, 0, 28, 0, 0, 64, 17, 0,
                     IPv4Address("192.0.2.1").packed, IPv4Address(destino).packed)
    udp = struct.pack("!HHHH", 12345, 53, 8, 0)
    return ethernet + ip + udp


def crear_pcap():
    paquete_a = trama_ipv4("198.51.100.1")
    paquete_b = trama_ipv4("198.51.100.2")
    paquete_c = trama_ipv4("203.0.113.1")
    trama_ipv6 = bytes(12) + b"\x86\xdd\x60" + bytes(39)
    paquetes = [(0, paquete_a)] * 6 + [
        (1, paquete_b), (10_000_000, paquete_a),
    ] + [(10_000_001, paquete_a)] * 4 + [
        (12_000_000, paquete_c), (13_000_000, paquete_c), (15_000_000, trama_ipv6),
        (20_000_000, paquete_c), (45_000_000, paquete_a),
    ]
    pcap = bytearray(struct.pack("<IHHIIII", 0xA1B2C3D4, 2, 4, 0, 0, 65535, 1))
    for tiempo, trama in paquetes:
        segundos, microsegundos = divmod(100_000_000 + tiempo, 1_000_000)
        pcap.extend(struct.pack("<IIII", segundos, microsegundos, len(trama), len(trama)))
        pcap.extend(trama)
    return pcap


def crear_intervalos(paquetes):
    datos = bytearray()
    origen = int(IPv4Address("192.0.2.1"))
    for desplazamiento, destino, puerto_origen in paquetes:
        datos.extend(struct.pack(
            "<QIIHHHBB", 100_000_000 + desplazamiento, origen,
            int(IPv4Address(destino)), puerto_origen, 53, 60, 17, 0,
        ))
    return datos


def comparar(programa, ruta, modo, capacidad, limite=0):
    salida = subprocess.run(
        [programa, "consecutivos", str(ruta), "--T", "10", "--k", "128", "--semilla", "42",
         "--modo", modo, "--B", str(capacidad), "--max-comparaciones", str(limite)],
        check=True, capture_output=True, text=True,
    )
    return list(csv.DictReader(io.StringIO(salida.stdout))), salida.stderr


def main(conversor, programa):
    with TemporaryDirectory() as carpeta:
        pcap = crear_pcap()
        conversion = subprocess.run([conversor, "--ipv6", "skip"], input=pcap,
                                    check=True, capture_output=True)
        hay_error = subprocess.run([conversor, "--quiet"], input=pcap[:-1], capture_output=True)
        assert hay_error.returncode != 0, "Debe rechazarse un pcap truncado"

        datos = conversion.stdout
        assert len(datos) == 16 * 24, "IPv6 debe quedar fuera del binario"
        assert struct.unpack_from("<QIIHHHBB", datos) == (
            100_000_000, int(IPv4Address("192.0.2.1")), int(IPv4Address("198.51.100.1")),
            12345, 53, 42, 17, 0,
        )
        ruta = Path(carpeta) / "muestra.bin"
        ruta.write_bytes(datos)
        inspeccion = subprocess.check_output([programa, "inspeccionar", "-"], input=datos)
        assert inspeccion.decode().splitlines()[1] == "16,100000000,145000000,45000000,198.51.100.1"

        filas, registro = comparar(programa, ruta, "ambos", 4096)
        esperado = [(2, 7, 8, 7), (3, 0, 7, 7), (4, 0, 0, 0)]
        campos = ("q", "N_actual", "N_anterior", "L_exacto")
        assert [tuple(int(fila[campo]) for campo in campos) for fila in filas] == esperado
        assert float(filas[0]["r_exacto"]) == 7 / 15
        assert float(filas[1]["r_exacto"]) == 1
        assert filas[2]["r_exacto"] == filas[2]["r_estimado"] == ""
        assert "paquetes_cerrados=15 actualizaciones_cerradas=4" in registro

        exactas, _ = comparar(programa, ruta, "exacto", 4096)
        assert [tuple(int(fila[campo]) for campo in campos) for fila in exactas] == esperado
        assert all(fila["L_estimado"] == "" for fila in exactas)

        sin_cache, registro_directo = comparar(programa, ruta, "sketch", 0, limite=1)
        assert len(sin_cache) == 1 and "lectura_limitada=1" in registro_directo
        assert sin_cache[0]["L_exacto"] == ""
        a, b = float(filas[0]["L_estimado"]), float(sin_cache[0]["L_estimado"])
        diferencia_relativa = abs(a - b) / b
        assert diferencia_relativa < 1e-12
        print(f"Muestra de prueba T=10 s, B=4096 frente a B=0: diferencia relativa {diferencia_relativa:.3g}")

        for entrada, esperado in ((datos[:-1], b"truncado"),
                                  (datos[24:] + datos[:24], b"fuera de orden")):
            fallo = subprocess.run([programa, "inspeccionar", "-"], input=entrada, capture_output=True)
            assert fallo.returncode != 0 and esperado in fallo.stderr

        ruta_a = Path(carpeta) / "dia_a.bin"
        ruta_b = Path(carpeta) / "dia_b.bin"
        ruta_a.write_bytes(crear_intervalos([
            (0, "198.51.100.1", 1000), (0, "198.51.100.1", 1000),
            (0, "198.51.100.1", 1000), (0, "198.51.100.2", 2000),
            (0, "198.51.100.2", 2000), (10_000_001, "198.51.100.1", 1000),
            (10_000_001, "203.0.113.1", 3000), (10_000_001, "203.0.113.1", 3000),
            (20_000_001, "203.0.113.1", 3000),
        ]))
        ruta_b.write_bytes(crear_intervalos([
            (0, "198.51.100.1", 1000), (0, "198.51.100.2", 2000),
            (10_000_001, "198.51.100.1", 1000), (10_000_001, "198.51.100.1", 1000),
            (10_000_001, "203.0.113.1", 3000), (20_000_001, "198.51.100.2", 2000),
            (20_000_001, "198.51.100.2", 2000),
        ]))
        cruce = subprocess.run(
            [programa, "comparar", str(ruta_a), str(ruta_b), "--T", "10", "--k", "128", "--B", "1"],
            check=True, capture_output=True, text=True,
        )
        filas_cruce = list(csv.DictReader(io.StringIO(cruce.stdout)))
        assert [(int(fila["q"]), int(fila["N_a"]), int(fila["N_b"]), int(fila["L_exacto"]))
                for fila in filas_cruce] == [(1, 5, 2, 3), (2, 3, 3, 2)]
        assert "L_exacto=4" in cruce.stderr and "abs_diferencia_N=2" in cruce.stderr
        semillas_distintas = subprocess.run(
            [programa, "comparar", str(ruta_a), str(ruta_b), "--T", "10", "--k", "128",
             "--semilla-a", "42", "--semilla-b", "7", "--B", "1"],
            check=True, capture_output=True, text=True,
        )
        fila_semillas_distintas = next(csv.DictReader(io.StringIO(semillas_distintas.stdout)))
        assert fila_semillas_distintas["semillas_iguales"] == "0"

        ranking = subprocess.run(
            [programa, "top-destinos", str(ruta_a), str(ruta_b), "--top", "2"],
            check=True, capture_output=True, text=True,
        )
        filas_top = list(csv.DictReader(io.StringIO(ranking.stdout)))
        assert filas_top[0]["destino"] == "203.0.113.1"
        assert (int(filas_top[0]["N_a"]), int(filas_top[0]["N_b"]),
                int(filas_top[0]["contribucion"])) == (3, 1, 2)
        assert (int(filas_top[0]["protocolo_a"]), int(filas_top[0]["puerto_destino_a"])) == (17, 53)
        assert filas_top[1]["destino"] == "198.51.100.1"
        assert "L_exacto=4" in ranking.stderr

        ruta_larga = Path(carpeta) / "duracion_241s.bin"
        ruta_larga.write_bytes(crear_intervalos([
            (segundo * 1_000_000, f"198.51.100.{1 + segundo % 3}", 1000 + segundo % 3)
            for segundo in range(242)
        ]))
        barrido = subprocess.run(
            [programa, "barrido", str(ruta_larga), "--semilla", "42", "--B", "16"],
            check=True, capture_output=True, text=True,
        )
        filas_barrido = list(csv.DictReader(io.StringIO(barrido.stdout)))
        esperadas = {10: 23, 30: 7, 60: 3, 120: 1}
        assert {periodo: sum(int(fila["T"]) == periodo for fila in filas_barrido)
                for periodo in esperadas} == esperadas

        # El paquete final está en una ventana abierta: sus llamadas no deben
        # aparecer en la fracción diagnóstica de las ventanas cerradas.
        directo_barrido = subprocess.run(
            [programa, "barrido", str(ruta_larga), "--semilla", "42", "--B", "0"],
            check=True, capture_output=True, text=True,
        )
        for linea in directo_barrido.stderr.splitlines()[1:]:
            campos_log = dict(campo.split("=", 1) for campo in linea.split())
            assert campos_log["actualizaciones"] == campos_log["paquetes_cerrados"]


if __name__ == "__main__":
    main(*sys.argv[1:])
