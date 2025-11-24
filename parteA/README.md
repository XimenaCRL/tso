# Guía de Exposición: Simulador de Gestión de Memoria

## 1. Introducción y Objetivos del Proyecto

Este proyecto es una simulación en lenguaje C de las técnicas de gestión de memoria contigua utilizadas por un sistema operativo. El objetivo principal es implementar y visualizar cómo se asigna y libera la memoria para los procesos, utilizando una **lista doblemente enlazada** para administrar los bloques de memoria, tal como se describe en el libro "Sistemas Operativos Modernos" de Andrew S. Tanenbaum.

**Conceptos Clave Implementados:**
*   **Asignación Contigua de Memoria:** Los procesos ocupan un único bloque continuo de memoria.
*   **Gestión con Listas Enlazadas:** Se usa una lista para llevar un registro de los segmentos de memoria libres y ocupados.
*   **Creación y Terminación de Procesos:** Se simula el ciclo de vida de los procesos, desde su creación (`fork`) hasta su finalización (`kill`).
*   **Fragmentación y Prevención:** Se implementa una estrategia para combatir la fragmentación externa mediante la combinación de bloques libres adyacentes.

---

## 2. Arquitectura y Estructuras de Datos

El simulador se basa en tres componentes principales que modelan el hardware y la información del sistema operativo.

### a) Vector de Memoria (`memoria_fisica`)

Es un array de enteros que simula la memoria RAM física.

```c
static int *memoria_fisica = NULL;
```

*   Cada celda del array representa un byte.
*   Su tamaño es configurable al inicio (por defecto, 1024 bytes).
*   Almacena el `ID` del proceso que ocupa ese byte, o `-1` (ID_LIBRE) si está libre. Esto permite una visualización clara de qué proceso ocupa qué parte de la memoria.

### b) Lista de Segmentos (`lista_segmentos`)

Es una **lista doblemente enlazada** que administra todos los bloques de memoria (tanto libres como ocupados). Es el cerebro de la gestión de memoria.

```c
typedef struct NodoMemoria {
    struct NodoMemoria *anterior; // Puntero al bloque anterior
    int id_proceso;             // ID del proceso (-1 si está libre)
    int posicion_inicio;        // Posición inicial en el vector de memoria
    int desplazamiento;         // Tamaño del bloque en bytes
    struct NodoMemoria *siguiente; // Puntero al bloque siguiente
} NodoMemoria;
```

*   Al inicio, la lista contiene un único nodo que representa toda la memoria como un gran bloque libre.
*   Esta estructura permite recorrer, dividir y fusionar bloques de memoria de manera eficiente.

### c) Tabla de Procesos (`tabla_procesos`)

Es una lista enlazada simple que funciona como la "Tabla de Procesos" del sistema operativo. Mantiene un registro de todos los procesos **activos**.

```c
typedef struct Proceso {
    int id;                 // ID único del proceso
    pid_t pid_sistema;      // PID real devuelto por fork()
    int memoria_requerida;  // Memoria que solicitó
    int posicion_asignada;  // Dónde se le asignó memoria
    struct Proceso *siguiente;
} Proceso;
```

*   La lista se mantiene ordenada por `id` para facilitar la búsqueda y visualización.

---

## 3. Flujo del Programa y Funcionalidades

El programa sigue un ciclo de vida claro: configuración, inicialización, menú interactivo y liberación de recursos.

### a) Inicialización (`inicializar_sistema`)

1.  **Configuración:** El programa primero pregunta al usuario por el tamaño total de la memoria y el tamaño del segmento mínimo. Realiza ajustes para asegurar que la memoria sea múltiplo del tamaño del segmento.
2.  **Memoria Física:** Se reserva la memoria para `memoria_fisica` y se inicializa cada byte con `-1` (libre).
3.  **Lista de Segmentos:** Se crea el **primer nodo** de `lista_segmentos`. Este nodo inicial abarca toda la memoria (`posicion_inicio = 0`, `desplazamiento = tam_memoria_total`) y se marca como libre (`id_proceso = -1`).
4.  **Tablas:** Las listas `tabla_procesos` y `lista_terminados` se inicializan como vacías (NULL).

### b) Crear Proceso (`crear_proceso`)

Esta función implementa el algoritmo de asignación **First-Fit (Primer Ajuste)**.

**Algoritmo:**
1.  **Solicitud de Memoria:** Se genera un tamaño de memoria aleatorio para el nuevo proceso. Este tamaño es siempre un múltiplo del `tam_segmento_minimo`.
2.  **Búsqueda del Bloque:** Se recorre la `lista_segmentos` desde el principio, buscando el **primer nodo** que esté libre (`id_proceso == -1`) y cuyo tamaño (`desplazamiento`) sea suficiente para la memoria requerida.
3.  **Asignación y División:**
    *   Si no se encuentra un bloque, se muestra un error de "memoria insuficiente".
    *   Si se encuentra un bloque, se comprueba si sobra espacio.
        *   **Si el espacio sobrante es mayor o igual al tamaño mínimo de segmento**, el bloque se divide:
            1.  Se crea un `NodoMemoria` nuevo para el espacio sobrante.
            2.  Este nuevo nodo se inserta en la lista justo después del nodo actual.
            3.  El tamaño del nodo actual se reduce a la memoria requerida.
        *   **Si el espacio sobrante es muy pequeño**, se asigna el bloque completo al proceso para evitar crear fragmentos inútiles.
4.  **Actualización del Sistema:**
    *   Se crea un proceso hijo real usando `fork()` para simular un proceso en ejecución.
    *   El `id_proceso` del nodo se actualiza con el ID del nuevo proceso.
    *   Se "pinta" la sección correspondiente en el vector `memoria_fisica` con el ID del proceso.
    *   Se añade el nuevo proceso a la `tabla_procesos`.

### c) Cerrar Proceso (`cerrar_proceso`)

Esta función libera la memoria y realiza la **combinación de nodos** para combatir la fragmentación.

**Algoritmo:**
1.  **Búsqueda:** Se solicita al usuario el ID del proceso a terminar. Se busca el `NodoMemoria` correspondiente a ese ID en la `lista_segmentos`.
2.  **Liberación de Memoria:**
    *   Se actualiza el vector `memoria_fisica`, volviendo a poner `-1` en la zona que ocupaba el proceso.
    *   El `id_proceso` del nodo se cambia a `-1`, marcándolo como libre.
3.  **Combinación de Nodos Libres (`combinar_nodos_libres`):**
    *   **Combinación con el siguiente:** Se comprueba si el nodo `siguiente` también está libre. Si es así, el nodo actual "absorbe" al siguiente: su `desplazamiento` aumenta y su puntero `siguiente` se actualiza para apuntar al nodo que venía después del absorbido. El nodo absorbido se libera con `free()`.
    *   **Combinación con el anterior:** De forma similar, se comprueba si el nodo `anterior` está libre. Si es así, el nodo anterior absorbe al nodo actual.
    *   Esta es la estrategia clave de Tanenbaum para evitar que la memoria se llene de pequeños agujeros (fragmentación externa).
4.  **Finalización del Proceso:**
    *   Se termina el proceso hijo real enviándole una señal con `kill()`.
    *   Se elimina el proceso de la `tabla_procesos` y se añade a la `lista_terminados` como registro histórico.

### d) Funciones de Visualización

*   **`ver_tabla_de_proceso`:** Recorre la lista `tabla_procesos` y muestra una tabla ordenada con los detalles de cada proceso activo.
*   **`ver_lista_enlazada`:** Recorre `lista_segmentos` y muestra el estado de cada bloque de memoria (ID, posición, tamaño y si está LIBRE u OCUPADO). También presenta estadísticas sobre los nodos.
*   **`ver_memoria_asignada`:** Imprime el contenido del vector `memoria_fisica` en un formato legible, mostrando qué ID de proceso ocupa cada rango de memoria. Es una "fotografía" de bajo nivel de la RAM.
*   **`ver_procesos_terminados`:** Muestra un historial de los procesos que han sido cerrados, junto con la hora de su finalización.

---

## 4. Conclusiones y Puntos Clave

*   **Simulación Fiel:** El programa implementa con éxito los mecanismos de asignación y liberación de memoria, incluyendo la división y combinación de bloques.
*   **Algoritmo First-Fit:** La elección de "primer ajuste" es simple y efectiva, aunque no siempre la más óptima en cuanto a fragmentación.
*   **Anti-Fragmentación:** La función `combinar_nodos_libres` es fundamental. Sin ella, la memoria se fragmentaría rápidamente hasta volverse inutilizable, incluso con espacio libre total suficiente.
*   **Uso de Procesos Reales:** La integración con `fork()` y `kill()` le da un toque de realismo, ya que no solo se simulan datos, sino también la existencia de procesos reales gestionados por el simulador.
*   **Visualización:** Las diferentes opciones para "ver" el estado del sistema son cruciales para entender qué está pasando internamente y para depurar el comportamiento del simulador.

Este proyecto demuestra de manera práctica y visual los desafíos a los que se enfrenta un sistema operativo al gestionar uno de sus recursos más críticos: la memoria.
