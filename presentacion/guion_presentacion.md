# Guion de exposición — 10 minutos

**Integrantes:** Ignacio Díaz y Benjamín Puerta.

Ignacio presenta las diapositivas 1 a 7 y Benjamín las diapositivas 8 a 13. Son trece diapositivas, incluida la portada. Cada participante dispone de cinco minutos.

| Diapositiva | Responsable | Duración | Acumulado |
|---|---|---:|---:|
| 1 | Ignacio | 0:20 | 0:20 |
| 2 | Ignacio | 0:35 | 0:55 |
| 3 | Ignacio | 1:00 | 1:55 |
| 4 | Ignacio | 0:55 | 2:50 |
| 5 | Ignacio | 0:40 | 3:30 |
| 6 | Ignacio | 0:40 | 4:10 |
| 7 | Ignacio | 0:50 | 5:00 |
| 8 | Benjamín | 0:55 | 5:55 |
| 9 | Benjamín | 0:55 | 6:50 |
| 10 | Benjamín | 1:00 | 7:50 |
| 11 | Benjamín | 1:00 | 8:50 |
| 12 | Benjamín | 0:50 | 9:40 |
| 13 | Benjamín | 0:20 | 10:00 |

## Guion por diapositiva

### 1. Portada — Ignacio

Hola, somos Ignacio Díaz y Benjamín Puerta. Estudiamos cuánto cambia el tráfico de red entre dos intervalos. Contar todos los paquetes puede ocultar una redistribución entre destinos. Por eso comparamos las cuentas por IP y estimamos su distancia mediante un sketch de Cauchy. Primero explicaremos el método y su implementación, y después los resultados con tres capturas MAWI.

### 2. Problema — Ignacio

Cada componente del vector cuenta los paquetes dirigidos a una IP. La distancia L1 suma las diferencias absolutas de esas cuentas. En el ejemplo, ambos intervalos tienen diez paquetes, pero llegan a destinos distintos. La diferencia de totales es cero, mientras que L vale veinte: diez que desaparecen de una IP y diez que aparecen en otra. Para comparar escalas usamos también r, que divide L por la suma de los paquetes de ambos intervalos.

### 3. Método — Ignacio

El sketch transforma el vector de cuentas en k acumuladores. Cada IP recibe pesos Cauchy determinados por su clave, la fila y una semilla. Podemos calcularlos cuando se necesitan, sin guardar la matriz completa. Con la misma semilla en las dos ventanas, restar los sketches equivale a proyectar la diferencia de cuentas. Por la 1-estabilidad, cada componente tiene una distribución Cauchy cuya escala es L. La mediana del valor absoluto de una Cauchy estándar es uno, así que usamos esa mediana para estimar L. Evitamos el promedio por las colas pesadas. Aumentar k reduce la variación aproximadamente como uno sobre raíz de k.

### 4. Caché — Ignacio

Actualizar las k filas por cada paquete es costoso. El caché agrupa paquetes repetidos de una IP en una de B celdas. Si llega la misma IP, solo incrementamos su cuenta. Si llega otra IP a esa celda, primero descargamos la cuenta anterior al sketch y después reemplazamos la celda. Al cerrar una ventana vaciamos las cuentas pendientes. La igualdad de la derecha expresa que el sketch más lo pendiente representa todos los paquetes registrados. Al vaciar queda solo el sketch completo. La memoria es O de B más k y el registro cuesta tiempo constante, aparte de las actualizaciones que provoca una descarga.

### 5. Validación — Ignacio

Comprobamos los pesos de referencia, su determinismo y la mediana de más de un millón de pesos absolutos, que resultó cercana a uno. El caso de una sola IP también produce una estimación razonable de su cuenta. Para verificar el caché comparamos el mismo procesamiento con B igual a cuatro mil noventa y seis y con actualización directa. La diferencia relativa real fue del orden de diez elevado a menos doce, atribuible al orden de las sumas en punto flotante. Las pruebas también cubren los límites de las ventanas, las entradas inválidas y el último intervalo abierto.

### 6. Experimentos — Ignacio

Procesamos capturas de unos quince minutos de los días veinticinco, veintiséis y treinta de enero de dos mil dieciocho. Cada una contiene entre noventa y tres y ciento cuatro millones de paquetes IPv4. Para el día veintiséis combinamos cuatro tamaños de ventana, tres valores de k y cinco semillas. El caché base tiene cuatro mil noventa y seis celdas. En las comparaciones consecutivas excluimos el último intervalo porque queda abierto. El primero tampoco tiene anterior, por lo que hay Q menos dos comparaciones.

### 7. Cambios consecutivos — Ignacio

Los cuatro gráficos comparan el valor exacto y el estimado con k igual a quinientos doce y semilla cuarenta y dos. El eje horizontal identifica los intervalos y el vertical muestra r. Las ventanas de diez segundos permiten observar variaciones breves y producen más comparaciones. Al ampliar T agrupamos más tráfico y obtenemos menos puntos. El sketch sigue en general el comportamiento de la referencia, aunque conserva error aleatorio. La forma de las curvas también cambia porque cada T compara agregaciones diferentes. Esta figura muestra una semilla y el análisis de precisión siguiente incluye las cinco. Ahora Benjamín presenta la precisión y el rendimiento.

### 8. Precisión — Benjamín

Al aumentar k disminuye el error medio en los cuatro tamaños de ventana. Con T igual a sesenta segundos, baja de diecinueve coma diecisiete por ciento a cinco coma treinta y siete por ciento al pasar de treinta y dos a quinientos doce filas. La tabla distingue el error absoluto relativo medio, su percentil noventa y cinco y la desviación del error relativo con signo. Esa última se compara con la aproximación teórica: observamos cero coma cero seis cinco frente a cero coma cero seis nueve. Según T, el error cambia sin una tendencia monótona. Por eso no concluimos que aumentar la ventana siempre mejora la precisión.

### 9. Memoria y tiempo — Benjamín

Medimos el caché en el mismo intervalo de sesenta segundos y con el mismo k. Sin caché hay una llamada de actualización por paquete. Con B igual a cuatro mil noventa y seis conservamos alrededor del veinte por ciento de esas llamadas y el throughput medido mejora diez coma ochenta y ocho veces. Un caché mayor reduce algo más las llamadas, pero necesita más memoria. El modelo base ocupa setenta y dos kibibytes para los dos sketches y el caché, frente a unos setenta y cinco mebibytes estimados para las tablas hash exactas. Estas cifras describen las estructuras consideradas, no toda la memoria del proceso.

### 10. Comparación entre días — Benjamín

La diferencia en el total de paquetes es mucho menor que la distancia por IP. Entre los días veinticinco y veintiséis, el total cambia cerca de uno coma cinco millones, pero L alcanza doscientos cinco coma sesenta y ocho millones. Entre veintiséis y treinta, L es ciento noventa y cinco coma cero cuatro millones: un cinco coma dieciocho por ciento menor que en el primer par. Por tanto, el contraste elegido no muestra una distancia absoluta mayor. Las ventanas alineadas dan r cercano a uno entre días, frente a cero coma treinta y ocho ocho en las consecutivas del día veintiséis. Esa diferencia exige considerar la anonimización.

### 11. Limitaciones — Benjamín

Las dos ventanas deben usar los mismos pesos. Cambiar la semilla rompe la identidad que permite restar sus sketches. El control con cuentas idénticas tiene distancia exacta cero y da cero con igual semilla. Con semillas distintas produce una mediana de setecientos ochenta y dos coma cincuenta y nueve. Que alguna estimación con semillas distintas quede cerca del exacto puede ocurrir por azar.

Además, MAWI cambia el mapeo anonimizado de IP entre capturas diarias. Una misma clave publicada no garantiza el mismo destino real en días distintos. Esto limita la interpretación del r casi máximo y de las IP que aparecen o desaparecen. Dentro de la captura del día veintiséis el mapeo sí es consistente y podemos comparar sus ventanas con esa correspondencia.

### 12. Destinos principales — Benjamín

Los cinco destinos de la tabla explican el veinte coma cero tres por ciento de la distancia entre las claves publicadas del veintiséis y el treinta. La última columna indica qué fracción de los paquetes de esa IP coincide con su firma modal de protocolo y puertos. Por ejemplo, la firma TCP de la primera fila solo representa uno coma cuarenta y tres por ciento de sus paquetes. En cambio, dos destinos tienen casi todo su tráfico en ICMP. Esto impide atribuir toda una cuenta a una firma poco representativa. Los protocolos y puertos tampoco bastan para identificar una aplicación o afirmar que hubo un ataque.

### 13. Cierre — Benjamín

El aumento de k mejora la precisión y el caché reduce el trabajo con memoria fija. La interpretación entre días requiere considerar la anonimización. El repositorio contiene el código y los resultados reproducibles. Gracias.

## Frases para las partes que suelen generar preguntas

**Ignacio, método y caché:** «Cada IP recibe siempre los mismos pesos en ambas ventanas. Al restar, la parte común se cancela. La 1-estabilidad relaciona cada fila con la distancia L1 y la mediana recupera su escala. El caché solo agrupa repeticiones: lo que todavía no suma el sketch permanece pendiente en las celdas. Al vaciar, no queda ninguna cuenta fuera».

**Benjamín, precisión:** «Para T=60 y k 512 observamos SD0,0649 frente a 0,0694 teórica. El error medio fue 5,37%. No son la misma métrica. Las ventanas comparten tráfico y pesos, así que tampoco esperamos una coincidencia exacta con la aproximación asintótica».

**Diapo 10:** «En las claves publicadas, L(25–26) fue 205,68 millones y L(26–30) fue 195,04 millones. El segundo es 5,18% menor. No podemos afirmar que el día 30 aumentó el cambio solo porque se eligió como contraste».

**Diapo 11, Benjamín, semillas:** «Con semillas distintas se pierde la identidad Ca−Cb=C(a−b). En el control de vectores idénticos, el valor exacto es cero, pero la mediana con semillas 42/7 fue 782,59. Si en un experimento se acerca al exacto, puede ser por azar».

**Diapo 11, Benjamín, anonimización:** «Hay otra limitación independiente: MAWI cambia el mapeo anonimizado de IP entre capturas diarias. El casi máximo r entre días puede reflejar ese cambio de etiquetas. Cumplimos la comparación sobre las trazas publicadas, pero no afirmamos que todos esos destinos reales desaparecieron o surgieron. Dentro del día 26 el mapeo sí es consistente».

**Diapo 12:** «La firma TCP443 de la primera IP representa solo 1,43% de sus paquetes. En cambio, la firma ICMP de otro destino alcanza 99,97%. Mostramos esa fracción para no atribuir todo el tráfico de una IP a una sola firma. Protocolo y puertos tampoco prueban por sí solos una aplicación o un ataque».

## Preguntas para practicar

- **¿Puede r estimado superar 1?** Sí. El r exacto está entre 0 y 1, pero la estimación aleatoria puede excederlo. Se conserva sin recortar para medir su error.
- **¿Por qué hay Q−2 comparaciones?** El primero no tiene anterior y el último queda abierto. Solo comparamos los cerrados.
- **¿El total incluye el último intervalo?** Sí. Se vacía su caché y se suma su sketch al resto. La referencia exacta incluye los mismos paquetes.
- **¿Por qué no usar una tabla de todas las IP y actualizar al final?** Crecería con las IP distintas. Esa tabla solo se usa para la referencia exacta.
- **¿Qué mide la memoria de 72 KiB?** Dos sketches de 512 doubles y 4096 celdas de 16 bytes. Excluye temporales, buffers y metadatos; el hash también es una estimación y no RSS.
- **¿Se volvieron a correr las tres trazas en la revisión?** No. Las corridas reales son las guardadas del 22 de noviembre. Se recompiló y probó el código y se recalcularon sus estadísticas; no se presentan nuevas mediciones de tráfico.
