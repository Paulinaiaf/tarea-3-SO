# Tarea 3 - Simulador de asignacion de archivos

El programa simula un disco logico y los mecanismos de asignacion contigua,
enlazada e indexada. No crea archivos reales: mantiene en memoria el estado de
los bloques, los archivos activos y las estadisticas de la ejecucion.

## Compilacion

```bash
make clean
make
```

- `make clean`: elimina el ejecutable y los archivos objeto de una compilacion
  anterior. Se usa para comprobar el proyecto desde cero.
- `make`: ejecuta la regla principal del `Makefile` y compila el programa.

La compilacion utiliza:

```bash
gcc -Wall -Wextra -std=c17 main.c disco.c -o simulador -lpthread
```

## Ejecucion

```bash
./simulador <disco_MB> <bloque_KB> <mecanismo> <archivo_min_KB> <archivo_max_KB> [valor_inicial]
```

Los mecanismos validos son `contigua`, `enlazada` e `indexada`.

Ejemplo recomendado para demostrar todos los eventos:

```bash
./simulador 4 4 contigua 64 128 1234
```

Significado del comando:

| Parte | Significado |
| --- | --- |
| `./simulador` | Ejecuta el programa compilado de la carpeta actual. |
| `4` | Crea un disco logico de 4 MB. |
| `4` | Divide el disco en bloques de 4 KB. |
| `contigua` | Selecciona el mecanismo de asignacion contigua. |
| `64` | Tamano minimo de cada archivo: 64 KB. |
| `128` | Tamano maximo de cada archivo: 128 KB. |
| `1234` | Valor inicial que permite repetir la misma secuencia aleatoria. |

El prefijo `./` significa que el ejecutable se encuentra en la carpeta actual.
Los parametros deben escribirse en el mismo orden mostrado.

Para terminar manualmente se puede presionar `Ctrl+C`. El programa muestra las
estadisticas y libera los recursos antes de finalizar.

## Funcionamiento

- Cada 2 segundos se crea un archivo con tamano aleatorio dentro del rango.
- Desde el segundo 30, cada 5 segundos se elimina un archivo aleatorio.
- Desde el segundo 30, cada 5 segundos se accede a una posicion logica
  aleatoria y se informa el bloque fisico y el costo del acceso.
- La simulacion termina cuando no existe espacio, cuando la fragmentacion
  externa impide una asignacion contigua o cuando se presiona `Ctrl+C`.
- Al terminar se informan utilizacion, archivos creados y eliminados,
  fragmentacion y promedio del costo de acceso.

## Mecanismos

### Contigua

Utiliza First Fit para buscar bloques consecutivos. El acceso necesita una
operacion porque el bloque fisico se obtiene desde el inicio y el desplazamiento
logico. Puede fallar aunque existan bloques libres si estan fragmentados.

### Enlazada

Los bloques pueden estar separados. Cada bloque reserva 4 bytes para apuntar al
siguiente. El costo del acceso depende de cuantos enlaces deben recorrerse.

### Indexada

Utiliza uno o mas bloques indice. Cada referencia ocupa 4 bytes. Un acceso
considera la consulta al bloque indice y luego al bloque de datos.

## Pruebas

```bash
make test
```

`make test` ejecuta cinco comprobaciones automaticas: eventos periodicos,
asignacion enlazada, asignacion indexada, termino por falta de espacio y
validacion de parametros. Las pruebas respetan segundos reales y tardan
aproximadamente 40 segundos. El resultado esperado es:

```text
Pruebas superadas: 5 | fallidas: 0
```

## Comandos utiles en la terminal

| Comando | Funcion |
| --- | --- |
| `pwd` | Muestra la carpeta en la que se encuentra la terminal. |
| `ls` | Muestra los archivos de la carpeta actual. |
| `cd ruta` | Cambia a la carpeta indicada. |
| `make clean` | Elimina resultados de compilaciones anteriores. |
| `make` | Compila `main.c` y `disco.c` y crea `simulador`. |
| `make test` | Ejecuta las cinco pruebas automaticas. |
| `Ctrl+C` | Solicita el cierre ordenado de la simulacion en ejecucion. |

## Archivos

- `main.c`: validacion, reloj y coordinacion de eventos.
- `disco.h`: estructuras y declaraciones compartidas.
- `disco.c`: asignacion, eliminacion, acceso, fragmentacion y estadisticas.
- `Makefile`: compilacion y ejecucion de pruebas.
- `tests/run_tests.sh`: pruebas automaticas.

## Decision de diseno

Se utiliza un ciclo de eventos en un solo hilo. Esta decision evita condiciones
de carrera porque todos los cambios al disco ocurren ordenadamente. El reloj
revisa cada segundo que eventos corresponden: creacion cada 2 segundos y, desde
el segundo 30, eliminacion y acceso cada 5 segundos.
