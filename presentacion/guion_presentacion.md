# Guion de presentación

**Tarea 2 MGVD: sketch de Cauchy**  
Ignacio Díaz y Benjamín Puerta

## Reparto y tiempos

Ignacio presenta la portada y las seis primeras diapositivas de contenido: 1 a 7. Benjamín presenta las seis restantes: 8 a 13. Cada diapositiva tiene un solo expositor. El tiempo de ensayo es de cinco minutos por persona.

| Diapositiva | Expositor | Tiempo | Acumulado |
|---|---|---:|---:|
| 1. Portada | Ignacio | 0:20 | 0:20 |
| 2. Problema | Ignacio | 0:35 | 0:55 |
| 3. Método | Ignacio | 1:00 | 1:55 |
| 4. Caché | Ignacio | 0:55 | 2:50 |
| 5. Validación | Ignacio | 0:40 | 3:30 |
| 6. Experimentos | Ignacio | 0:40 | 4:10 |
| 7. Cambios consecutivos | Ignacio | 0:50 | 5:00 |
| 8. Precisión | Benjamín | 0:55 | 5:55 |
| 9. Memoria y tiempo | Benjamín | 0:55 | 6:50 |
| 10. Comparación entre días | Benjamín | 1:00 | 7:50 |
| 11. Limitaciones | Benjamín | 1:00 | 8:50 |
| 12. Destinos principales | Benjamín | 0:50 | 9:40 |
| 13. Conclusiones | Benjamín | 0:20 | 10:00 |

## Ignacio: diapositivas 1 a 7

### 1. ¿Cuánto cambió el tráfico de red? (20 segundos)

Hola, somos Ignacio Díaz y Benjamín Puerta. En esta tarea estimamos cuánto cambia el tráfico de red entre intervalos, considerando los paquetes que recibe cada IP de destino. Para hacerlo usamos un sketch de Cauchy, que permite resumir esas cuentas con poca memoria.

### 2. El volumen total puede ocultar cambios por IP (35 segundos)

En el ejemplo, un intervalo tiene diez paquetes dirigidos a una IP y el siguiente tiene diez dirigidos a otra. El total sigue siendo diez y su diferencia es cero.

En cambio, la distancia L1 suma las diferencias absolutas por IP: diez que dejan de llegar al primer destino y diez que aparecen en el segundo. El resultado es veinte. Esta medida permite detectar una redistribución que el total por sí solo oculta.

### 3. La 1-estabilidad convierte L1 en una mediana (1 minuto)

El sketch mantiene k acumuladores. Cada paquete contribuye a ellos con pesos Cauchy que dependen de su IP, la fila y una semilla. Los calculamos cuando se necesitan, por lo que no guardamos una matriz con todas las IP posibles.

Con los mismos pesos en las dos ventanas, restar sus sketches equivale a proyectar la diferencia de sus cuentas.

Por la 1-estabilidad, cada componente de esa diferencia se distribuye como una Cauchy estándar multiplicada por L. La Cauchy estándar tiene mediana absoluta uno, por lo que la mediana de nuestras diferencias absolutas estima L.

Usamos la mediana porque los valores extremos hacen inadecuado el promedio. Al aumentar k, la desviación relativa disminuye aproximadamente como uno sobre la raíz de k.

### 4. El caché acumula cuentas sin perder paquetes (55 segundos)

Actualizar los k acumuladores por cada paquete puede ser costoso. El caché agrupa las repeticiones antes de enviarlas al sketch.

Cada IP se asigna a una de B celdas. Si llega de nuevo la misma IP, incrementamos su cuenta. Si llega otra IP a esa celda, descargamos primero la cuenta anterior al sketch y después reemplazamos la celda. Al cerrar una ventana vaciamos todas las cuentas pendientes.

La igualdad de la derecha expresa que lo acumulado en el sketch, más lo pendiente en el caché, representa todos los paquetes. Al vaciar, no queda nada pendiente.

La memoria depende de B y k. El manejo de una celda es constante, aunque una descarga también ejecuta la actualización de las k filas.

### 5. Pesos, sketch y caché cumplen las comprobaciones (40 segundos)

Validamos los pesos y su determinismo. La mediana de más de un millón de pesos absolutos resultó cercana a uno. Para una IP con cuenta cuatrocientos, el sketch estimó cerca de cuatrocientos nueve.

Después comparamos el caché de cuatro mil noventa y seis celdas con la actualización directa. En la prueba real, la diferencia relativa fue del orden de diez elevado a menos doce: prácticamente coinciden, con pequeñas diferencias por el redondeo de las sumas.

También probamos colisiones, límites de ventanas, intervalos vacíos y archivos inválidos.

### 6. Tres capturas MAWI y cinco semillas (40 segundos)

Usamos tres capturas MAWI de enero de 2018. Cada una dura unos quince minutos y contiene entre noventa y tres y ciento cuatro millones de paquetes IPv4.

Para estudiar los cambios consecutivos del día veintiséis probamos ventanas de diez, treinta, sesenta y ciento veinte segundos, tres valores de k y cinco semillas. El caché base tiene cuatro mil noventa y seis celdas.

Solo comparamos intervalos cerrados. El primero no tiene anterior y el último queda abierto, por lo que obtenemos Q menos dos comparaciones: ochenta y ocho, veintiocho, trece y seis según el tamaño de ventana.

### 7. Cambios consecutivos dentro del día 26 (50 segundos)

Estos cuatro gráficos muestran el resultado con k igual a quinientos doce y semilla cuarenta y dos. El eje horizontal identifica el intervalo y el vertical muestra r: la distancia L dividida por la suma de paquetes de las dos ventanas.

Las líneas comparan la referencia exacta con el sketch. En general siguen un comportamiento parecido, aunque la estimación puede quedar por encima o por debajo.

Las ventanas de diez segundos muestran variaciones breves. Al aumentar T, agrupamos más tráfico y quedan menos comparaciones. Cada gráfico describe una escala temporal distinta.

Ahora Benjamín explicará la precisión y el rendimiento del método.

## Benjamín: diapositivas 8 a 13

### 8. El error disminuye al aumentar k (55 segundos)

Aquí reunimos los resultados de las cinco semillas. El gráfico muestra que aumentar k reduce el error medio para los cuatro tamaños de ventana.

Por ejemplo, con ventanas de sesenta segundos, el error medio baja de diecinueve coma diecisiete por ciento a cinco coma treinta y siete por ciento cuando pasamos de treinta y dos a quinientas doce filas.

La tabla distingue el error medio, el P95 que cubre al menos el noventa y cinco por ciento de los errores observados, y la desviación estándar de la razón entre estimación y valor exacto.

Para k igual a quinientos doce, esa desviación es cero coma cero seis cinco, cercana al cero coma cero seis nueve teórico. Cambiar T no mejora el error de forma monótona.

### 9. El caché reduce las evaluaciones Cauchy (55 segundos)

Medimos el mismo intervalo de sesenta segundos con k igual a quinientos doce. Sin caché hacemos una actualización por paquete: cerca de seis coma nueve millones.

Con cuatro mil noventa y seis celdas realizamos alrededor del veinte por ciento de esas llamadas. El rendimiento medido pasa de unos veinticinco mil a doscientos setenta mil paquetes por segundo, una mejora de diez coma ochenta y ocho veces.

Un caché mayor reduce algo más las llamadas, pero aumenta la memoria. En la configuración base, los dos sketches y el caché ocupan setenta y dos kibibytes, frente a unos setenta y cinco mebibytes estimados para las tablas hash exactas.

Estas cifras corresponden a las estructuras consideradas, sin incluir toda la memoria del proceso.

### 10. L detecta diferencias que el total de paquetes oculta (1 minuto)

Entre las capturas completas del veinticinco y veintiséis, el total cambia aproximadamente uno coma cinco millones de paquetes, mientras que la distancia por IP alcanza doscientos cinco coma sesenta y ocho millones.

Entre los días veintiséis y treinta, L es de ciento noventa y cinco coma cero cuatro millones. Es un cinco coma dieciocho por ciento menor que en el primer par. Por tanto, el contraste elegido no presenta una distancia absoluta mayor.

La tabla inferior compara ventanas alineadas de sesenta segundos. Entre días, el r exacto medio queda casi en uno. En las ventanas consecutivas del día veintiséis es cercano a cero coma treinta y nueve.

Estos resultados describen las IP publicadas. Su interpretación depende de la anonimización, que vemos a continuación.

### 11. Anonimización y semillas limitan la comparación (1 minuto)

Hay dos limitaciones. Primero, MAWI cambia el mapeo anonimizado de IP entre capturas diarias. Una etiqueta publicada no garantiza el mismo destino real en días distintos. Por eso el r cercano a uno no prueba una sustitución de destinos reales. Dentro del día veintiséis el mapeo sí es consistente.

Segundo, los sketches que restamos deben usar la misma semilla y el mismo k. Si cambiamos los pesos, perdemos la identidad que justifica la estimación.

El control con cuentas idénticas tiene distancia exacta cero. Con igual semilla obtenemos cero, pero con semillas distintas la mediana es cercana a setecientos ochenta y tres. Acercarse al exacto por casualidad no recupera la garantía.

### 12. Los destinos principales explican el 20,03% de L (50 segundos)

Para el contraste entre veintiséis y treinta, los cinco destinos de esta tabla explican el veinte coma cero tres por ciento de la distancia entre las claves publicadas.

La última columna indica qué fracción del tráfico de cada IP coincide con su firma más frecuente de protocolo y puertos. En la primera fila, la firma TCP solo representa uno coma cuarenta y tres por ciento de los paquetes. En cambio, los dos destinos ICMP tienen más del noventa y nueve por ciento de sus paquetes con esa firma.

Por eso la firma modal puede describir una fracción pequeña del tráfico. Protocolo y puertos tampoco bastan para identificar una aplicación o un ataque. Aquí sigue vigente la limitación de anonimización entre días.

### 13. Precisión con k y memoria fija con el caché (20 segundos)

En conclusión, aumentar k mejora la precisión y el caché reduce las actualizaciones con memoria fija para la configuración elegida. Las comparaciones entre días requieren considerar la anonimización. El código, los resultados y las instrucciones de reproducción están en el repositorio. Muchas gracias.

## Preguntas para preparar la defensa

Esta sección queda fuera de los diez minutos de exposición.

**¿Qué significan T, k y B?** T es la duración de la ventana. k es el número de acumuladores o filas del sketch. B es la cantidad de celdas del caché.

**¿Por qué L puede ser mayor que el total de un intervalo?** L suma las diferencias por destino. Un traslado de diez paquetes entre IP aporta diez en el destino que pierde tráfico y diez en el que lo recibe. Su cota es la suma de paquetes de los dos intervalos.

**¿Por qué la mediana?** La Cauchy tiene colas pesadas y no tiene media finita. La mediana de su valor absoluto es uno. La 1-estabilidad hace que la mediana de las diferencias proyectadas estime la escala L.

**¿Por qué r estimado supera uno en la diapositiva 10?** El r exacto está entre cero y uno. El estimado puede superar ese límite por error aleatorio. No lo recortamos, para conservar y medir ese error.

**¿Qué son P95 y SD?** P95 es el percentil 95 de los errores absolutos relativos. SD es la desviación estándar muestral de la razón L estimado/L exacto. Esta última se compara con pi dividido por dos veces la raíz de k. P95 y SD describen aspectos distintos.

**¿El caché introduce error adicional?** Conserva las cuentas mediante su invariante. Al vaciar, representa los mismos paquetes que la actualización directa. La diferencia numérica pequeña proviene del orden de las sumas en punto flotante.

**¿Registrar siempre cuesta O(1)?** El manejo de la celda sí. Si provoca una descarga, también debe ejecutar Actualizar, que recorre las k filas. Vaciar recorre B celdas y ejecuta las actualizaciones de las que tienen cuentas pendientes.

**¿Por qué mantener una referencia exacta si queremos ahorrar memoria?** Las tablas hash exactas permiten evaluar el error del sketch durante el experimento. El estimador puede funcionar sin conservar esas tablas.

**¿El último intervalo cuenta en la comparación entre días?** Sí. En los totales se vacía su caché y se incluyen sus paquetes. Se excluye de las comparaciones consecutivas porque permanece abierto.

**¿Qué podemos concluir sobre las IP entre días?** Podemos describir las diferencias de las claves publicadas. El cambio de anonimización impide asegurar que correspondan a desapariciones o apariciones de los mismos destinos reales.
