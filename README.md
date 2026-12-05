# Tarea 3 - Simulador de asignacion de archivos en disco

Sistemas Operativos, UDP. Profesor: Yerko Ortiz.
Autores: Francisco San Martin y Felipe Silva.

Video de demostracion: (https://drive.google.com/file/d/14KAw_SXB8Eioo9tJf-VNK7x6xthsCBiw/view?usp=sharing)

## Que hace

Simula un disco dividido en bloques y muestra como se guardan los archivos con tres mecanismos de asignacion: contigua, enlazada e indexada. El programa crea archivos de tamano aleatorio, elimina algunos y accede a posiciones al azar, y va mostrando el estado del disco, la fragmentacion y el costo de cada acceso.

## Compilar y ejecutar

Se necesita g++ y make en Linux (Ubuntu).

```
make
./simulador
```

Tambien se pueden pasar los datos por argumentos:

```
./simulador <disco_MB> <bloque_KB> <mecanismo> <min_KB> <max_KB>
./simulador 2 1 indexada 10 100
```

Otros comandos:

```
make test     (ejecuta las pruebas del disco)
make clean    (borra los archivos compilados)
```

Se compila con `g++ -Wall -Wextra -std=c++17` y `-lpthread` al enlazar, sin warnings.

## Datos de entrada

| Dato | Descripcion | Valores validos |
|---|---|---|
| disco | tamano del disco en MB | 1 a 1048576 |
| bloque | tamano del bloque en KB | 1 a 1024 |
| mecanismo | contigua, enlazada o indexada (tambien 1, 2 o 3) | - |
| min | tamano minimo de archivo en KB | 1 o mas |
| max | tamano maximo de archivo en KB | entre min y el tamano del disco |

El disco debe tener al menos 4 bloques y como maximo 4.000.000. Si el tamano del disco no es multiplo del bloque, se descarta el resto y se avisa. Si algun dato es invalido, se explica el motivo y se vuelve a preguntar (o se termina con error si vino por argumentos).

## Como funciona la simulacion

- Cada 2 segundos se crea un archivo con tamano al azar entre min y max.
- Desde los 30 segundos, cada 5 segundos se elimina un archivo al azar y despues se accede a un byte al azar de otro archivo. Si coincide con una creacion, primero se crea.
- Termina cuando no se puede crear un archivo, o con Ctrl+C.
- En cada evento se muestra el archivo, sus bloques, el estado del disco, un mapa de bloques y la fragmentacion.
- Al final se muestran las estadisticas: utilizacion, bloques de datos e indice, bytes de punteros, fragmentacion interna y externa (final, maxima y promedio), archivos creados, eliminados y presentes, y accesos simulados con su promedio.

## Mecanismos

**Contigua.** Cada archivo ocupa bloques seguidos. Se busca el primer hueco libre que alcance (first-fit). Si hay bloques libres suficientes pero repartidos en huecos mas chicos, la asignacion falla por fragmentacion externa y la simulacion termina. Acceder a un byte cuesta 1.

**Enlazada.** Cada bloque guarda un puntero de 4 bytes al siguiente, por lo que el espacio util por bloque es el tamano del bloque menos 4. Los bloques pueden quedar dispersos. Para llegar al bloque logico k hay que recorrer la cadena, asi que el acceso cuesta k + 1.

**Indexada.** Cada archivo tiene bloques de indice con punteros a sus bloques de datos. Un bloque de indice guarda (bloque / 4) - 1 punteros a datos y un puntero al siguiente indice, para soportar archivos grandes (con bloques de 1 KB son 255 punteros a datos). El acceso cuesta la cantidad de bloques de indice que hay que leer mas 1 lectura del bloque de datos.

## Decisiones de diseno

- Punteros de 4 bytes, tanto en la enlazada como en los indices.
- Los archivos de las asignaciones enlazada e indexada toman los primeros bloques libres del disco, en orden. En la indexada, los de indice van primero.
- Fragmentacion externa = 100 * (1 - hueco libre mas grande / bloques libres). En enlazada e indexada se calcula y se muestra, pero no impide asignar.
- Fragmentacion interna: bytes sin usar en el ultimo bloque de cada archivo.
- La asignacion es todo o nada: si un archivo no cabe, el disco queda sin cambios.
- Los tiempos usan un reloj monotonico y se espera con `nanosleep`, sin busy-wait.

## Manejo de errores

- Todos los datos de entrada se validan antes de usarlos.
- Si se termina la entrada antes de completar los datos, se avisa y se termina.
- Despues de cada evento se verifica la integridad del disco (contador de bloques libres, dueno de cada bloque, contiguidad y punteros de cada archivo). Si algo no cuadra, se avisa y se termina.
- Con Ctrl+C (o SIGTERM) el programa termina ordenadamente y muestra las estadisticas.
- Las excepciones inesperadas se capturan.

| Codigo de salida | Significado |
|---|---|
| 0 | termino normal |
| 1 | error en los datos de entrada |
| 2 | error de integridad del disco |
| 3 | excepcion inesperada |
| 130 | interrumpido con Ctrl+C |

## Variables de entorno (solo para pruebas)

- `SIM_VELOCIDAD=N`: acelera el tiempo de la simulacion N veces.
- `SIM_SEMILLA=N`: fija la semilla para repetir una ejecucion.

Si el valor no es valido, se ignora y se avisa.

## Archivos

- `tipos.h`: tipos y constantes.
- `disco.h` y `disco.cpp`: el disco, los archivos y las tres asignaciones.
- `entrada.h` y `entrada.cpp`: lectura y validacion de los datos.
- `main.cpp`: ciclo de eventos y estadisticas.
- `pruebas_disco.cpp`: pruebas del disco.
- `Makefile`: compilacion.

## Trabajo en equipo

Francisco: tipos, disco, pruebas y Makefile. Felipe: lectura y validacion de datos, ciclo de eventos y estadisticas.
