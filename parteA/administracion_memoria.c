#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <ctype.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>

#define MEMORIA_DEFAULT 1024
#define SEGMENTO_DEFAULT 16
#define ID_LIBRE -1
#define MAX_MULTIPLOS_SEGMENTO 10

typedef struct NodoMemoria {
    struct NodoMemoria *anterior;
    int id_proceso;
    int posicion_inicio;
    int desplazamiento;
    struct NodoMemoria *siguiente;
} NodoMemoria;

typedef struct Proceso {
    int id;
    pid_t pid_sistema;
    int memoria_requerida;
    int posicion_asignada;
    struct Proceso *siguiente;
} Proceso;

typedef struct ProcesoTerminado {
    int id;
    pid_t pid_sistema;
    time_t marca_de_tiempo;
    struct ProcesoTerminado *siguiente;
} ProcesoTerminado;

static int tam_memoria_total = MEMORIA_DEFAULT;
static int tam_segmento_minimo = SEGMENTO_DEFAULT;
static int *memoria_fisica = NULL;

static NodoMemoria *lista_segmentos = NULL;
static Proceso *tabla_procesos = NULL;
static ProcesoTerminado *lista_terminados = NULL;
static int proximo_id = 1;
static int total_nodos_creados = 0;
static int max_multiplo_por_proceso = MAX_MULTIPLOS_SEGMENTO;

static void configurar_parametros(void);

static void limpiar_buffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {
        /* descartar */
    }
}

static int leer_parametro(const char *mensaje, int defecto, int minimo) {
    int valor;
    printf("%s", mensaje);
    if (scanf("%d", &valor) != 1) {
        limpiar_buffer();
        return defecto;
    }
    limpiar_buffer();
    if (valor < minimo) {
        printf("[WARN] Valor menor al mínimo (%d). Se ajusta a %d.\n", minimo, minimo);
        valor = minimo;
    }
    return valor;
}

static void configurar_parametros(void) {
    int memoria_ingresada;
    int segmento_ingresado;

    printf("\n--- Configuración inicial ---\n");
    memoria_ingresada = leer_parametro(
        "Ingrese tamaño total de memoria en bytes [defecto 1024]: ",
        MEMORIA_DEFAULT,
        SEGMENTO_DEFAULT);
    segmento_ingresado = leer_parametro(
        "Ingrese tamaño mínimo de segmento en bytes [defecto 16]: ",
        SEGMENTO_DEFAULT,
        1);

    if (segmento_ingresado <= 0) {
        segmento_ingresado = SEGMENTO_DEFAULT;
    }

    if (memoria_ingresada < segmento_ingresado) {
        printf("[WARN] La memoria total debe ser >= tamaño de segmento. Se ajusta a %d.\n", segmento_ingresado);
        memoria_ingresada = segmento_ingresado;
    }

    if (memoria_ingresada % segmento_ingresado != 0) {
        memoria_ingresada = (memoria_ingresada / segmento_ingresado) * segmento_ingresado;
        if (memoria_ingresada == 0) {
            memoria_ingresada = segmento_ingresado;
        }
        printf("[INFO] Memoria total ajustada a %d para que sea múltiplo del segmento.\n", memoria_ingresada);
    }

    tam_memoria_total = memoria_ingresada;
    tam_segmento_minimo = segmento_ingresado;
    printf("Memoria configurada: %d bytes | Segmento mínimo: %d bytes\n", tam_memoria_total, tam_segmento_minimo);
    printf("---------------------------------------\n");
}

static pid_t lanzar_proceso_hijo(int id) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return -1;
    }
    if (pid == 0) {
        for (;;) {
            pause(); // Queda en espera hasta que reciba una señal del padre
        }
        _exit(EXIT_SUCCESS); // No se alcanza, pero mantiene la semántica
    }
    return pid;
}

static void registrar_proceso(int id, pid_t pid_sistema, int mem, int pos) {
    Proceso *nuevo = (Proceso *)malloc(sizeof(Proceso));
    if (!nuevo) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    nuevo->id = id;
    nuevo->pid_sistema = pid_sistema;
    nuevo->memoria_requerida = mem;
    nuevo->posicion_asignada = pos;
    nuevo->siguiente = NULL;

    if (!tabla_procesos || tabla_procesos->id > id) {
        nuevo->siguiente = tabla_procesos;
        tabla_procesos = nuevo;
    } else {
        Proceso *actual = tabla_procesos;
        while (actual->siguiente && actual->siguiente->id < id) {
            actual = actual->siguiente;
        }
        nuevo->siguiente = actual->siguiente;
        actual->siguiente = nuevo;
    }
}

static void registrar_proceso_terminado(int id, pid_t pid_sistema) {
    ProcesoTerminado *nuevo = (ProcesoTerminado *)malloc(sizeof(ProcesoTerminado));
    if (!nuevo) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    nuevo->id = id;
    nuevo->pid_sistema = pid_sistema;
    nuevo->marca_de_tiempo = time(NULL);
    nuevo->siguiente = lista_terminados;
    lista_terminados = nuevo;
}

static int eliminar_proceso_de_tabla(int id, pid_t *pid_out) {
    Proceso *actual = tabla_procesos;
    Proceso *anterior = NULL;
    while (actual && actual->id != id) {
        anterior = actual;
        actual = actual->siguiente;
    }
    if (!actual) {
        return 0;
    }
    if (pid_out) {
        *pid_out = actual->pid_sistema;
    }
    if (!anterior) {
        tabla_procesos = actual->siguiente;
        } else {
            anterior->siguiente = actual->siguiente;
        }
        free(actual);
    return 1;
}

static void inicializar_sistema(void) {
    int i;
    srand((unsigned)time(NULL));
    proximo_id = 1;
    total_nodos_creados = 0;

    if (memoria_fisica != NULL) {
        free(memoria_fisica);
    }
    memoria_fisica = (int *)malloc(sizeof(int) * tam_memoria_total);
    if (!memoria_fisica) {
        perror("malloc memoria_fisica");
        exit(EXIT_FAILURE);
    }
    for (i = 0; i < tam_memoria_total; ++i) {
        memoria_fisica[i] = ID_LIBRE;
    }

    lista_segmentos = (NodoMemoria *)malloc(sizeof(NodoMemoria));
    if (!lista_segmentos) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    lista_segmentos->anterior = NULL;
    lista_segmentos->siguiente = NULL;
    lista_segmentos->id_proceso = ID_LIBRE;
    lista_segmentos->posicion_inicio = 0;
    lista_segmentos->desplazamiento = tam_memoria_total;
    total_nodos_creados = 1;

    tabla_procesos = NULL;
    lista_terminados = NULL;

    const char *usuario = getlogin();
    printf("\n--- Sistema de Memoria Inicializado ---\n");
    printf("Usuario actual: %s | PID: %d\n", usuario ? usuario : "desconocido", getpid());
    printf("Memoria total: %d bytes | Segmento mínimo: %d bytes\n", tam_memoria_total, tam_segmento_minimo);
    printf("Estado inicial de la lista: 1 nodo libre que cubre toda la memoria.\n");
    printf("---------------------------------------\n");
}

static NodoMemoria *combinar_nodos_libres(NodoMemoria *nodo) {
    if (!nodo || nodo->id_proceso != ID_LIBRE) {
        return nodo;
    }

    if (nodo->siguiente && nodo->siguiente->id_proceso == ID_LIBRE) {
        NodoMemoria *sig = nodo->siguiente;
        nodo->desplazamiento += sig->desplazamiento;
        nodo->siguiente = sig->siguiente;
        if (sig->siguiente) {
            sig->siguiente->anterior = nodo;
        }
        free(sig);
    }

    if (nodo->anterior && nodo->anterior->id_proceso == ID_LIBRE) {
        NodoMemoria *ant = nodo->anterior;
        ant->desplazamiento += nodo->desplazamiento;
        ant->siguiente = nodo->siguiente;
        if (nodo->siguiente) {
            nodo->siguiente->anterior = ant;
        }
        free(nodo);
        nodo = ant;
    }

    if (!nodo->anterior) {
        lista_segmentos = nodo;
    }
    return nodo;
}

static void llenar_vector(int inicio, int tam, int valor) {
    int i;
    if (!memoria_fisica) {
        return;
    }
    for (i = 0; i < tam && (inicio + i) < tam_memoria_total; ++i) {
        memoria_fisica[inicio + i] = valor;
    }
}

static void crear_proceso(void) {
    int max_multiplo = tam_memoria_total / tam_segmento_minimo;
    int memoria_requerida;
    NodoMemoria *actual = lista_segmentos;
    int hay_libres = 0;
    int resto;
    pid_t pid;

    if (max_multiplo < 1) {
        printf("[ERROR] Configuración inválida. Revise el tamaño de memoria o segmento.\n");
        return;
    }

    if (max_multiplo > max_multiplo_por_proceso) {
        max_multiplo = max_multiplo_por_proceso;
    }

    memoria_requerida = (rand() % max_multiplo + 1) * tam_segmento_minimo;

    printf("\n[CREAR] Solicitando %d bytes para el proceso %d.\n", memoria_requerida, proximo_id);

    while (actual) {
        if (actual->id_proceso == ID_LIBRE) {
            hay_libres = 1;
            break;
        }
        actual = actual->siguiente;
    }
    if (!hay_libres) {
        printf("[ERROR] Memoria llena. No existen nodos libres disponibles.\n");
        return;
    }

    actual = lista_segmentos;
    while (actual && (actual->id_proceso != ID_LIBRE || actual->desplazamiento < memoria_requerida)) {
        actual = actual->siguiente;
    }
    if (!actual) {
        printf("[ERROR] No hay un segmento libre con tamaño suficiente. Asignación rechazada.\n");
        return;
    }

    resto = actual->desplazamiento - memoria_requerida;
    if (resto >= tam_segmento_minimo) {
        NodoMemoria *nuevo = (NodoMemoria *)malloc(sizeof(NodoMemoria));
        if (!nuevo) {
            perror("malloc");
            exit(EXIT_FAILURE);
        }
        nuevo->id_proceso = ID_LIBRE;
        nuevo->posicion_inicio = actual->posicion_inicio + memoria_requerida;
        nuevo->desplazamiento = resto;
        nuevo->siguiente = actual->siguiente;
        nuevo->anterior = actual;
        if (nuevo->siguiente) {
            nuevo->siguiente->anterior = nuevo;
        }
        actual->siguiente = nuevo;
        actual->desplazamiento = memoria_requerida;
        total_nodos_creados++;
        printf("[INFO] Segmento libre dividido. Resta un bloque libre de %d bytes.\n", resto);
    } else if (resto > 0) {
        printf("[INFO] Se aprovecha el segmento completo dejando %d bytes internos sin usar.\n", resto);
    }

    pid = lanzar_proceso_hijo(proximo_id);
    if (pid < 0) {
        printf("[ERROR] No se pudo crear el proceso del sistema. Operación cancelada.\n");
        return;
    }

    actual->id_proceso = proximo_id;
    llenar_vector(actual->posicion_inicio, actual->desplazamiento, proximo_id);
    registrar_proceso(proximo_id, pid, memoria_requerida, actual->posicion_inicio);
    printf("[OK] Proceso %d creado en la posición %d (PID real %d).\n", proximo_id, actual->posicion_inicio, pid);
    proximo_id++;
}

static void cerrar_proceso(void) {
    int objetivo;
    NodoMemoria *actual;
    pid_t pid_terminado = -1;

    printf("\n[CERRAR] ID del proceso a cerrar: ");
    if (scanf("%d", &objetivo) != 1) {
        printf("[ERROR] Entrada inválida.\n");
        limpiar_buffer();
        return;
    }

    actual = lista_segmentos;
    while (actual && actual->id_proceso != objetivo) {
        actual = actual->siguiente;
    }
    if (!actual) {
        printf("[ERROR] El proceso %d no tiene memoria asignada.\n", objetivo);
        return;
    }

    llenar_vector(actual->posicion_inicio, actual->desplazamiento, ID_LIBRE);
    actual->id_proceso = ID_LIBRE;
    combinar_nodos_libres(actual);

    if (eliminar_proceso_de_tabla(objetivo, &pid_terminado)) {
        if (pid_terminado > 0) {
            if (kill(pid_terminado, SIGTERM) == -1) {
                if (errno != ESRCH) {
                    perror("kill");
                }
            } else {
                waitpid(pid_terminado, NULL, 0);
            }
        }
        registrar_proceso_terminado(objetivo, pid_terminado);
        printf("[OK] Proceso %d cerrado y liberado (PID %d terminado).\n", objetivo, pid_terminado);
    } else {
        printf("[WARN] Proceso %d no estaba en la tabla.\n", objetivo);
    }
}

static void ver_tabla_de_proceso(void) {
    Proceso *p;
    printf("\n--- TABLA DE PROCESOS ACTIVOS ---\n");
    printf("| ID | PID  | Memoria | Posición |\n");
    printf("|----|------|---------|----------|\n");
    if (!tabla_procesos) {
        printf("| No hay procesos activos |\n");
    }
    for (p = tabla_procesos; p; p = p->siguiente) {
        printf("| %-2d | %-4d | %-7d | %-8d |\n", p->id, p->pid_sistema, p->memoria_requerida, p->posicion_asignada);
    }
}

static void ver_lista_enlazada(void) {
    NodoMemoria *n;
    int nodos_actuales = 0;
    printf("\n--- LISTA DE SEGMENTOS ---\n");
    printf("| ID | Posición | Tamaño | Estado |\n");
    printf("|----|----------|--------|--------|\n");
    for (n = lista_segmentos; n; n = n->siguiente) {
        printf("| %-2d | %-8d | %-6d | %-6s |\n",
               n->id_proceso,
               n->posicion_inicio,
               n->desplazamiento,
               (n->id_proceso == ID_LIBRE) ? "LIBRE" : "OCUP");
        nodos_actuales++;
    }
    printf("---------------------------------\n");
    printf("Total nodos creados (inicio): 1\n");
    printf("Total nodos creados en uso: %d\n", total_nodos_creados);
    printf("Total nodos actuales: %d\n", nodos_actuales);
}

static void ver_memoria_asignada(void) {
    int bloque;
    int bloques_totales;
    if (!memoria_fisica) {
        printf("\nVector de memoria no inicializado.\n");
        return;
    }
    printf("\n--- VECTOR DE MEMORIA ---\n");
    bloques_totales = tam_memoria_total / tam_segmento_minimo;
    for (bloque = 0; bloque < bloques_totales; ++bloque) {
        int inicio = bloque * tam_segmento_minimo;
        int fin = inicio + tam_segmento_minimo - 1;
        if (fin >= tam_memoria_total) {
            fin = tam_memoria_total - 1;
        }
        printf("%4d ", memoria_fisica[inicio]);
        if ((bloque + 1) % 8 == 0 || bloque + 1 == bloques_totales) {
            printf("| rango [%4d - %4d]\n", inicio, fin);
        }
    }
    printf("---------------------------------\n");
}

static void ver_procesos_terminados(void) {
    ProcesoTerminado *t;
    printf("\n--- PROCESOS TERMINADOS ---\n");
    if (!lista_terminados) {
        printf("Aún no se registran procesos finalizados.\n");
        return;
    }
    for (t = lista_terminados; t; t = t->siguiente) {
        printf("Proceso %d (PID %d) terminó en %s", t->id, t->pid_sistema, ctime(&t->marca_de_tiempo));
    }
}

static void terminar_hijos_restantes(void) {
    Proceso *p;
    for (p = tabla_procesos; p; p = p->siguiente) {
        if (p->pid_sistema > 0) {
            if (kill(p->pid_sistema, SIGTERM) == -1) {
                if (errno != ESRCH) {
                    perror("kill");
                }
            } else {
                waitpid(p->pid_sistema, NULL, 0);
            }
        }
    }
}

static void liberar_recursos(void) {
    terminar_hijos_restantes();
    while (lista_segmentos) {
        NodoMemoria *tmp = lista_segmentos;
        lista_segmentos = lista_segmentos->siguiente;
        free(tmp);
    }
    while (tabla_procesos) {
        Proceso *tmp = tabla_procesos;
        tabla_procesos = tabla_procesos->siguiente;
        free(tmp);
    }
    while (lista_terminados) {
        ProcesoTerminado *tmp = lista_terminados;
        lista_terminados = lista_terminados->siguiente;
        free(tmp);
    }
    if (memoria_fisica) {
        free(memoria_fisica);
        memoria_fisica = NULL;
    }
}

int main(void) {
    configurar_parametros();
    inicializar_sistema();

    char opcion;
    do {
        printf("\n======= MENU =======\n");
        printf("a) Crear proceso\n");
        printf("b) Cerrar proceso\n");
        printf("c) Ver tabla de procesos\n");
        printf("d) Ver lista enlazada\n");
        printf("e) Ver memoria asignada\n");
        printf("f) Procesos terminados\n");
        printf("0) Salir\n");
        printf("Opción: ");

        if (scanf(" %c", &opcion) != 1) {
            printf("[ERROR] Entrada inválida.\n");
            limpiar_buffer();
            continue;
        }

        switch (tolower((unsigned char)opcion)) {
            case 'a':
                crear_proceso();
                break;
            case 'b':
                cerrar_proceso();
                break;
            case 'c':
                ver_tabla_de_proceso();
                break;
            case 'd':
                ver_lista_enlazada();
                break;
            case 'e':
                ver_memoria_asignada();
                break;
            case 'f':
                ver_procesos_terminados();
                break;
            case '0':
                printf("Liberando memoria y finalizando...\n");
                break;
            default:
                printf("[ERROR] Opción no válida.\n");
        }
    } while (opcion != '0');

    liberar_recursos();
    return 0;
}