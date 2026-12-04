# Sketch de Cauchy

Estimación del cambio de tráfico por IPv4 de destino en las capturas MAWI del 25, 26 y 30 de enero de 2018.

Ignacio Díaz y Benjamín Puerta · Universidad de Concepción

## Dependencias

- Compilador C++17, Bash, curl y gzip. Make es opcional.
- Python 3.10 o posterior y Matplotlib 3.10.8.

Entorno de las mediciones: g++ 14.2.0, Python 3.13.3 y Windows/MSYS2.

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt
```

En Windows, ejecute los comandos desde Git Bash, use `python` y active `.venv/Scripts/activate`. Se puede elegir otro intérprete con `PYTHON_CMD` y otro compilador con `CXX`.

## Datos

El conversor descarta IPv6 y produce registros little-endian de 24 bytes.

Ubique los tres binarios en `datos/`, con los nombres de la tabla. Si dispone de las capturas comprimidas, déjelas en esa misma carpeta; el script las convierte antes de ejecutar los experimentos. Los archivos que falten se descargan desde MAWI.

| Captura | Archivo comprimido | Binario |
|---|---|---|
| 25 de enero | [201801251400.pcap.gz](https://mawi.nezu.wide.ad.jp/mawi/samplepoint-F/2018/201801251400.pcap.gz) | `datos/201801251400.bin` |
| 26 de enero | [201801261400.pcap.gz](https://mawi.nezu.wide.ad.jp/mawi/samplepoint-F/2018/201801261400.pcap.gz) | `datos/201801261400.bin` |
| 30 de enero | [201801301400.pcap.gz](https://mawi.nezu.wide.ad.jp/mawi/samplepoint-F/2018/201801301400.pcap.gz) | `datos/201801301400.bin` |

```bash
bash scripts/preparar_trazas.sh
```

Los binarios existentes se reutilizan. Para convertir capturas guardadas en otra ruta:

```bash
PCAP_DIR="$HOME/Downloads" bash scripts/preparar_trazas.sh
```

Se necesitan aproximadamente 16 GB de disco para conservar los comprimidos y binarios de las tres capturas. Los archivos de tráfico no se incluyen en Git.

## Compilación y pruebas

```bash
bash scripts/construir.sh
bash scripts/test.sh
```

Los ejecutables quedan en `build/`. Las pruebas comprueban pesos, determinismo, suma de sketches, caché, referencia exacta, conversión PCAP y límites de los intervalos.

## Experimentos

```bash
./reproducir.sh
```

Ejecuta las pruebas, prepara las capturas y procesa T={10,30,60,120} s, k={32,128,512} y semillas {42,7,1234,2026,65537}, con B=4096. También compara los días 25–26 y 26–30, realiza el control con semillas distintas, obtiene el ranking de destinos y mide B={256,4096,65536,0}.

El barrido usa tres procesos en paralelo. Para reducir el uso de recursos:

```bash
MGVD_MAX_PARALLEL=2 ./reproducir.sh
```

La ejecución con las capturas ya convertidas tomó aproximadamente 1 h 50 min. La primera ejecución añade descarga y conversión. Se recomiendan 8 GB de RAM; el ranking alcanzó un pico cercano a 1,58 GB de memoria de proceso.

Las corridas se guardan en `resultados/`, las tablas en `resultados/tablas/` y la figura en `resultados/r_consecutivos.png`. Para recalcular las tablas y la figura desde los CSV:

```bash
./reproducir.sh --resumir
```

| Salida | Contenido |
|---|---|
| `tablas/trazas.csv` | Paquetes y duración de las tres capturas. |
| `tablas/verificacion.csv`, `tablas/validacion_cache.csv` | Validación de pesos, caso de una IP y equivalencia del caché. |
| `tablas/intervalos.csv` | Duración, cantidad de intervalos y comparaciones Q−2. |
| `tablas/precision_memoria.csv` | Error medio, P95, desviación estándar y memoria por T/k. |
| `r_consecutivos.png` | Cuatro paneles de r exacto y estimado con las cinco semillas. |
| `tablas/cache.csv` | Llamadas a Actualizar, fracción y throughput por B. |
| `tablas/ventanas_dias.csv`, `tablas/totales_dias.csv` | Distancias por ventana y entre capturas completas. |
| `tablas/comparaciones_r.csv` | Comparación entre días, semillas distintas e intervalos consecutivos. |
| `tablas/destinos.csv` | Cinco destinos de mayor contribución y sus firmas modales. |

Las rutas de esta tabla son relativas a `resultados/`. Los registros `.log` conservan los contadores y los parámetros de cada corrida. Las mediciones guardadas se obtuvieron el 22 de noviembre de 2026; el throughput puede variar al repetirlas en otro equipo.

## Programas y scripts

| Programa | Función |
|---|---|
| `build/pcap2bin` | Conversión de PCAP a registros binarios. |
| `build/mgvd inspeccionar` | Paquetes, duración y comprobación de una traza. |
| `build/mgvd consecutivos` | Distancia entre intervalos mediante sketch, referencia exacta o ambos. |
| `build/mgvd barrido` | Cuatro T y tres k en una pasada por semilla. |
| `build/mgvd comparar` | Ventanas alineadas y distancia entre capturas completas. |
| `build/mgvd top-destinos` | Ranking exacto y firma modal de protocolo y puertos. |
| `scripts/construir.sh`, `scripts/test.sh` | Compilación y pruebas. |
| `scripts/preparar_trazas.sh` | Descarga, conversión e inspección de capturas. |
| `scripts/barrido_consecutivos.sh` | Ejecución de las cinco semillas. |
| `scripts/validar_cache.py` | Comparación de B=4096 y B=0 en T=10 s. |
| `scripts/medir_cache.py` | Fracción de actualizaciones y throughput en un intervalo de 60 s. |
| `scripts/resumir_consecutivos.py` | Estadísticas por T/k y figura de cuatro paneles. |
| `scripts/resumir_resultados.py` | Tablas de validación, memoria, caché y comparación entre días. |
| `scripts/verificar_resultados.py` | Comprobación de errores, cantidades de ventanas, cotas y fracciones. |

```bash
./build/mgvd consecutivos datos/201801261400.bin --T 10 --k 128 --semilla 42 --B 4096 --modo ambos
./build/mgvd comparar datos/201801251400.bin datos/201801261400.bin --T 60 --k 512 --semilla-a 42 --semilla-b 42 --B 4096
./build/mgvd top-destinos datos/201801261400.bin datos/201801301400.bin --top 10
```

Los intervalos incluyen el extremo derecho. El último intervalo queda abierto en la comparación consecutiva y se incluye en los totales entre días tras vaciar su caché. Las capturas se alinean desde su propio primer paquete. MAWI solo garantiza la consistencia de las IP anonimizadas dentro de una misma captura diaria; véase la [FAQ, pregunta 9](https://mawi.wide.ad.jp/mawi/faq.html).
