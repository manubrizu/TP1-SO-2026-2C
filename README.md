# ChompChamps - TP1 Sistemas Operativos 2026 2C

Implementación del Trabajo Práctico N.º 1 de Sistemas Operativos. 

## Decisiones de diseño

El sistema se divide en tres ejecutables:

- `master`: crea e inicializa los recursos compartidos, lanza los procesos, recibe solicitudes de movimiento, actualiza el estado del juego, atiende señales y realiza la finalización ordenada.
- `player`: consulta el estado compartido de forma sincronizada, calcula automáticamente un movimiento y lo envía al master mediante un pipe.
- `view`: espera cambios en el estado compartido y muestra el tablero y las estadísticas utilizando ncurses.

### Comunicación

Cada jugador se comunica con el master mediante un **pipe anónimo**. El extremo de escritura queda asociado a `STDOUT_FILENO` en el proceso jugador y el master conserva el extremo de lectura.

El master utiliza `pselect()` para esperar simultáneamente solicitudes pendientes y mantener una baja latencia en la atención de señales.

La detección de EOF en el pipe de un jugador se interpreta como que ese jugador quedó bloqueado.

### Memoria compartida

Se utilizan dos objetos de memoria compartida POSIX:

```text
/game_state
/game_sync
```

`/game_state` contiene el tablero y el estado general del juego.

`/game_sync` contiene los semáforos y variables necesarias para sincronizar master, jugadores y vista.

### Sincronización

Los jugadores funcionan como lectores del estado y el master como escritor.

Se implementó una variante del problema de **lectores y escritores sin inanición del escritor** mediante:

- `writer_gate`
- `state_mutex`
- `readers_mutex`
- contador `readers`

El semáforo `writer_gate` evita que nuevos lectores ingresen indefinidamente mientras el master espera para modificar el estado.

Cada jugador posee además un semáforo `player_turn[i]`, que impide que envíe una nueva solicitud antes de que el master haya procesado la anterior.

La vista utiliza `view_changed` y `view_done` para sincronizar cada actualización con el master.

### Jugador automático

Cada jugador evalúa las ocho direcciones posibles.

Para elegir un movimiento se utiliza una búsqueda BFS sobre las celdas alcanzables. Se prioriza el movimiento que conduce a la región con mayor cantidad de celdas disponibles y, en caso de empate, la celda con mayor recompensa.

### Señales

El master captura:

- `SIGTERM`: finalización ordenada.
- `SIGUSR1`: alternancia entre pausa y ejecución.

Se utilizan `sigaction()` y máscaras de señales junto con `pselect()` para evitar condiciones de carrera.

## Compilación y entorno

El desarrollo, compilación y ejecución se realizaron utilizando la imagen provista por la cátedra:

```bash
docker pull agodio/itba-so-multiarch:3.1
```

Para instalar la librería de ncurses:

```bash
apt-get install libncurses-dev
```

Para compilar:

```bash
make
```

Se generan:

```text
./master
./player
./view
```

Para limpiar los binarios:

```bash
make clean
```

La compilación utiliza `-Wall -Wextra`.

## Ejecución de la implementación base

Formato general:

```bash
./master [-w width] [-h height] [-d delay] [-s seed] [-v view] [-t timeout] -p player1 player2 ...
```

Ejemplo sin vista:

```bash
./master -s 300 -p ./player ./player
```

Ejemplo con vista:

```bash
./master -s 300 -v ./view -p ./player ./player
```

Ejemplo con tres jugadores:

```bash
./master -w 20 -h 20 -s 300 -t 10 -v ./view -p ./player ./player ./player
```

### Parámetros

- `-w width`: ancho del tablero. Default y mínimo: `10`.
- `-h height`: alto del tablero. Default y mínimo: `10`.
- `-d delay`: demora de la vista en milisegundos. Default: `200`.
- `-t timeout`: tiempo máximo sin movimientos válidos. Default: `10` segundos.
- `-s seed`: semilla del tablero. Default: `time(NULL)`.
- `-v view`: ruta al ejecutable de la vista.
- `-p player1 player2 ...`: rutas de los jugadores. Mínimo: 1. Máximo: 9.

## Bonus implementado

El bonus reemplaza la selección fija mediante Round Robin por un módulo de scheduling configurable.

Se implementaron cuatro políticas:

- `rr`: Round Robin.
- `wrr`: Weighted Round Robin.
- `lottery`: Lottery Scheduling.
- `stride`: Stride Scheduling.

El scheduler se selecciona mediante:

```text
-a <scheduler>
```

Los pesos o tickets de los jugadores se configuran mediante:

```text
-k ticket1,ticket2,...
```

Si no se especifican tickets, cada jugador recibe `100`.

La cantidad de tickets indicada con `-k` debe coincidir con la cantidad de jugadores.

### Round Robin

Selecciona de forma determinística al siguiente jugador listo, continuando a partir del último atendido.

```bash
./master -a rr -s 300 -p ./player ./player ./player
```

### Weighted Round Robin

Se implementó **Weighted Round Robin** para distribuir los turnos proporcionalmente a los pesos sin generar grandes ráfagas consecutivas.

Ejemplo:

```bash
./master -a wrr -k 100,50,25 -s 300 -p ./player ./player ./player
```

### Lottery Scheduling

Cada jugador listo participa de un sorteo con una cantidad de tickets proporcional a su peso.

La semilla utilizada por Lottery es independiente de la semilla utilizada para generar el tablero, de modo que `-s` continúa determinando únicamente el estado inicial del juego.

```bash
./master -a lottery -k 100,50,25 -s 300 -p ./player ./player ./player
```

### Stride Scheduling

Cada jugador recibe un `stride` inversamente proporcional a sus tickets. Se selecciona el jugador listo con menor `pass` y luego se incrementa su valor.

```bash
./master -a stride -k 100,50,25 -s 300 -p ./player ./player ./player
```

## Rutas para el torneo

Las rutas relativas de los binarios desarrollados son:

```text
Vista:   ./view
Jugador: ./player
```

## Limitaciones

- La vista utiliza ncurses y requiere una terminal con soporte adecuado de colores.
- Tableros muy grandes implican un mayor consumo de memoria y un mayor costo computacional para el BFS de los jugadores.
- El jugador mantiene acceso de lectura al estado mientras calcula el movimiento, por lo que un cálculo costoso puede aumentar el tiempo durante el cual el master espera para escribir.
- Las políticas proporcionales del bonus actúan únicamente sobre jugadores que tienen una solicitud pendiente y cuyo pipe está listo.
- Lottery es probabilístico, por lo que partidas cortas pueden no mostrar exactamente la proporción teórica indicada por los tickets.

## Problemas encontrados y soluciones

### Sincronización lectores-escritor

El acceso concurrente al estado podía producir condiciones de carrera y también existía el riesgo de inanición del master.

Se resolvió utilizando `writer_gate`, `state_mutex`, `readers_mutex` y un contador de lectores. El `writer_gate` funciona como turnstile para impedir que nuevos lectores se adelanten indefinidamente a un escritor que ya está esperando.

### Atención justa de jugadores

Recorrer siempre los jugadores desde el índice `0` podía introducir un sesgo sistemático.

La implementación base conserva el último jugador atendido y Round Robin continúa desde el siguiente. En el bonus esta lógica se encapsuló dentro del módulo `scheduler`.

### Manejo simultáneo de pipes y señales

El master debe esperar movimientos sin perder capacidad de respuesta ante `SIGTERM` y `SIGUSR1`.

Se resolvió utilizando `pselect()` junto con máscaras de señales.

### EOF de un jugador

Cuando un jugador finaliza, el master recibe EOF en el pipe correspondiente.

El jugador se marca como bloqueado y deja de participar de futuras selecciones.

### Memoria compartida residual

La creación de las memorias utiliza `O_CREAT | O_EXCL`. Una terminación abrupta externa puede dejar objetos previos en `/dev/shm`.

La finalización normal elimina `/game_state` y `/game_sync` mediante `shm_unlink()`.

### Scheduling proporcional

Para Lottery, WRR y Stride fue necesario considerar únicamente a los jugadores que efectivamente se encuentran listos. De lo contrario, un jugador sin solicitud pendiente podría consumir una selección sin poder avanzar.

La función del scheduler recibe el conjunto de descriptores listos producido por `pselect()` y elige únicamente entre esos jugadores.

### Problema de pipes

Los pipes de lectura del master quedaban abiertos en los procesos hijos. Se resolvió utilizando como argumento un arreglo con los files descriptors permitiendo a los procesos hijos cerrar dichos files descriptors.

### Problema Valgrind

A la hora de ejecutar el analisis de Valgrind se pueden observar memory leaks en el proceso 'view', sin embargo en el leak summary se observan 0 bytes como definitely lost, indirectly lost o possibly lost. Esto se debe al uso de la librería 'ncurses' y no por un mal uso de memoria dinámica dentro del 'view.c'.

## Análisis y herramientas

### PVS-Studio

Se utilizó PVS-Studio para análisis estático.

También se consultó la documentación oficial de instalación para Linux:

```text
https://pvs-studio.com/en/docs/manual/0039/
```

Ejemplo del flujo utilizado:

```bash
pvs-studio-analyzer trace -- make
pvs-studio-analyzer analyze
plog-converter -a '64:1,2,3;GA:1,2,3;OP:1,2,3' -t tasklist -o report.tasks PVS-Studio.log
```

### Valgrind

Se utilizó Valgrind para verificar pérdidas de memoria y descriptores abiertos.

Sitio oficial:

```text
https://valgrind.org/
```

Ejemplo de ejecución utilizada:

```bash
valgrind --log-file=reporte_%p.txt --trace-children=yes --leak-check=full --show-leak-kinds=all --track-origins=yes ./master -p ./player ./player ./player ./player ./player -v ./view
```

### clang-format

Para definir el formato automático del código se tomó como referencia el siguiente repositorio:

```text
https://github.com/alejoaquili/c-unit-testing-example
```

En particular se utilizaron como referencia su archivo `.clang-format` y el target `format` de su `Makefile`, adaptándolos a la estructura de este proyecto.

El formato puede aplicarse con:

```bash
make format
```

## Citas de fragmentos de código y uso de IA

### Código y referencias externas

No se incorporaron bibliotecas externas para implementar la lógica del juego ni los mecanismos de IPC.

Se utilizaron como referencias técnicas:

- La especificación y el binario de ChompChamps provistos por la cátedra.
- Manuales POSIX y páginas `man` de las funciones utilizadas.
- Documentación oficial de PVS-Studio.
- Documentación y repositorio oficial de Valgrind.
- Repositorio `alejoaquili/c-unit-testing-example` como referencia para la configuración de `clang-format`.

La configuración de formato fue adaptada al proyecto y a su estructura `src/` e `include/`.

### Uso de inteligencia artificial

Durante el desarrollo se utilizaron **ChatGPT** y **Gemini** como herramientas de apoyo.

Se utilizaron principalmente para:

- discutir alternativas de diseño
- revisar fragmentos de código
- analizar errores de compilación y ejecución
- comprender mecanismos POSIX y conceptos de sincronización
- proponer casos de prueba
- revisar estilo y legibilidad
- documentar el funcionamiento del proyecto.

Las respuestas generadas por estas herramientas fueron revisadas, probadas y adaptadas antes de incorporarse al proyecto. Las decisiones finales de diseño, implementación e integración fueron realizadas por el equipo.

## Autores
66927 Brizuela, Manuel mabrizuela@itba.edu.ar <br />
66836 Costanza, Felipe Andrés fcostanza@itba.edu.ar <br />
66842 Fernandez Binetti, Martina María mfernandezbinetti@itba.edu.ar <br />
