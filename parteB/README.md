# Guía de Exposición: Detección de Interbloqueos con Grafos

## 1. Introducción y Objetivos del Proyecto

Este proyecto es una simulación en lenguaje C que implementa un algoritmo de **detección de interbloqueos (deadlocks)**. El sistema analiza una secuencia de solicitudes y liberaciones de recursos por parte de varios procesos para determinar si el estado final del sistema contiene un bloqueo circular.

El objetivo es modelar las dependencias entre procesos y recursos mediante un **Grafo de Asignación de Recursos** y luego analizar este grafo para encontrar ciclos, que son la evidencia de un interbloqueo.

**Conceptos Clave Implementados:**
*   **Condiciones de Coffman:** El sistema simula un entorno donde pueden darse las cuatro condiciones necesarias para un interbloqueo (exclusión mutua, retención y espera, no expropiación y espera circular).
*   **Grafo de Asignación de Recursos:** Se construye un grafo dirigido que representa el estado del sistema: qué procesos poseen qué recursos y qué procesos esperan qué recursos.
*   **Detección de Ciclos:** Se utiliza el algoritmo de búsqueda en profundidad **(Depth-First Search - DFS)** para detectar ciclos en el grafo, lo que confirma la existencia de un deadlock.

---

## 2. Arquitectura y Estructuras de Datos

El simulador modela el estado del sistema utilizando varias estructuras de datos clave para rastrear procesos, recursos y sus interacciones.

### a) Mapeo de Nombres y Estado del Sistema

Para trabajar eficientemente con índices numéricos en lugar de cadenas de texto, el programa primero mapea los nombres de los procesos y recursos a enteros.

```c
// Mapeo de nombres a índices
static char procesos_map[MAX_PROCESOS][MAX_NOMBRE];
static char recursos_map[MAX_RECURSOS][MAX_NOMBRE];

// Estado del sistema
static int recurso_dueno[MAX_RECURSOS];        // Quién posee el recurso Rj
static int espera[MAX_PROCESOS][MAX_RECURSOS]; // Si el proceso Pi espera por Rj
```

*   `procesos_map` y `recursos_map`: Almacenan los nombres ("P1", "R2", etc.) leídos de los archivos de entrada. Su índice corresponde al ID numérico interno.
*   `recurso_dueno`: Un array donde el índice es el recurso y el valor es el ID del proceso que lo posee. Si es `-1`, el recurso está libre.
*   `espera`: Una matriz de adyacencia que indica si un proceso (`P`) está esperando un recurso (`R`). `espera[i][j] == 1` significa que `Pi` espera por `Rj`.

### b) Grafo de Asignación de Recursos (`graph`)

Esta es la estructura central para la detección. Es una matriz de adyacencia que representa un grafo dirigido donde los nodos son tanto los procesos como los recursos.

```c
static int graph[MAX_PROCESOS + MAX_RECURSOS][MAX_PROCESOS + MAX_RECURSOS];
```

*   **Nodos:** El grafo tiene `total_procesos + total_recursos` nodos. Los primeros nodos son los procesos y los siguientes son los recursos.
*   **Aristas (Conexiones):**
    1.  **Arista de Asignación (Recurso → Proceso):** Si el proceso `Pi` posee el recurso `Rj`, se crea una arista desde `Rj` hacia `Pi`. Esto significa que el recurso ya está asignado.
        `graph[indice_Rj][indice_Pi] = 1;`
    2.  **Arista de Solicitud (Proceso → Recurso):** Si el proceso `Pi` está esperando por el recurso `Rj`, se crea una arista desde `Pi` hacia `Rj`.
        `graph[indice_Pi][indice_Rj] = 1;`

Un **ciclo** en este grafo es una cadena de dependencias que nunca se puede resolver, lo que define un interbloqueo.

---

## 3. Flujo del Programa y Algoritmos

El programa ejecuta una secuencia lógica: leer la configuración, simular las operaciones y finalmente, analizar el estado resultante.

### a) Carga y Procesamiento de Instrucciones (`procesar_instrucciones`)

1.  **Lectura de Archivos:** El programa lee `procesos.txt` y `recursos.txt` para inicializar los mapas de nombres.
2.  **Simulación de Eventos:** Se lee el archivo `instrucciones.txt` línea por línea.
    *   **Si la acción es 'S' (Solicitar):**
        *   Se busca el proceso (`Pi`) y el recurso (`Rj`).
        *   Si `Rj` está libre (`recurso_dueno[j] == -1`), se le asigna a `Pi`.
        *   Si `Rj` está ocupado, se registra que `Pi` ahora está esperando por `Rj` (se actualiza la matriz `espera`).
    *   **Si la acción es 'L' (Liberar):**
        *   Se verifica que el proceso que intenta liberar el recurso sea realmente su dueño.
        *   El recurso se marca como libre (`recurso_dueno[j] = -1`).
        *   *Mejora (Manejo de Cola):* El código también gestiona una cola de espera. Si otros procesos esperaban este recurso, se le asigna al primero que lo solicitó.

### b) Construcción del Grafo (`construir_grafo`)

Una vez procesadas todas las instrucciones, esta función "toma una foto" del estado final del sistema y la traduce al grafo.

1.  Recorre el array `recurso_dueno`. Por cada recurso `Rj` asignado al proceso `Pi`, crea una arista `Rj -> Pi`.
2.  Recorre la matriz `espera`. Por cada `espera[i][j] == 1`, crea una arista `Pi -> Rj`.

### c) Detección de Ciclos con DFS (`detectar_ciclo` y `dfs_buscar`)

Este es el núcleo del algoritmo de detección. Utiliza una Búsqueda en Profundidad (DFS) para recorrer el grafo y encontrar "aristas de retroceso" (back edges), que indican la presencia de un ciclo.

**Algoritmo DFS:**
1.  Se mantiene un array `state` para cada nodo, con tres posibles estados:
    *   `0`: No visitado.
    *   `1`: Visitando (actualmente en la pila de recursión).
    *   `2`: Visitado (ya se exploraron todos sus descendientes).
2.  La función `dfs_buscar` se llama para un nodo. Lo marca como `Visitando` (estado 1).
3.  Para cada vecino del nodo actual:
    *   Si el vecino **no ha sido visitado** (estado 0), se llama recursivamente a `dfs_buscar` para ese vecino.
    *   Si el vecino está **siendo visitado** (estado 1), ¡se ha encontrado un ciclo! Esto significa que hemos vuelto a un nodo que está en nuestra ruta de exploración actual.
4.  Si se encuentra un ciclo, la función `reconstruir_ciclo` utiliza un array `parent` (que rastrea de dónde venimos) para trazar la ruta hacia atrás y construir la secuencia del bloqueo (ej: `P1 -> R2 -> P2 -> R1 -> P1`).
5.  Si no se encuentra ningún ciclo, el programa informa que no hay bloqueo.

---

## 4. Conclusiones y Puntos Clave

*   **Modelado Preciso:** El uso de un grafo de asignación de recursos es la técnica estándar y más clara para visualizar y analizar las dependencias que causan interbloqueos.
*   **Algoritmo Eficiente:** La detección de ciclos mediante DFS es un algoritmo eficiente con una complejidad de `O(V + E)` (Vértices + Aristas), lo que lo hace adecuado para este problema.
*   **Simulación vs. Prevención:** Este programa implementa la **detección** de interbloqueos, no la prevención. Es decir, permite que el sistema llegue a un estado de bloqueo y luego lo reporta. Los sistemas reales pueden usar esta información para tomar medidas correctivas (ej. terminar un proceso).
*   **Claridad del Resultado:** La salida del programa no solo indica si hay un bloqueo, sino que muestra la **secuencia exacta** de procesos y recursos involucrados, lo cual es fundamental para entender la causa raíz del problema.

Este proyecto demuestra de forma práctica cómo los conceptos teóricos de grafos son una herramienta poderosa para resolver problemas complejos en el diseño de sistemas operativos.
