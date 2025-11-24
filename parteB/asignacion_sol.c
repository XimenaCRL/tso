#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_PROCESOS 32
#define MAX_RECURSOS 32
#define MAX_LINEA 128
#define MAX_NOMBRE 32

static char procesos_map[MAX_PROCESOS][MAX_NOMBRE];
static char recursos_map[MAX_RECURSOS][MAX_NOMBRE];
static int total_procesos = 0;
static int total_recursos = 0;

static int recurso_dueno[MAX_RECURSOS];                // Índice de proceso o -1
static int espera[MAX_PROCESOS][MAX_RECURSOS];         // 1 si Pi espera por Rj
static int cola_espera[MAX_RECURSOS][MAX_PROCESOS];    // Orden de espera
static int cola_len[MAX_RECURSOS];

static int graph[ MAX_PROCESOS + MAX_RECURSOS ][ MAX_PROCESOS + MAX_RECURSOS ];
static char nombres_nodos[ MAX_PROCESOS + MAX_RECURSOS ][ MAX_NOMBRE ];

static void fatal(const char *mensaje) {
    perror(mensaje);
    exit(EXIT_FAILURE);
}

static void limpiar_caracteres(char *linea) {
    size_t len = strlen(linea);
    while (len > 0 && (linea[len - 1] == '\n' || linea[len - 1] == '\r')) {
        linea[--len] = '\0';
    }
}

static int cargar_lista(const char *ruta, char mapa[][MAX_NOMBRE], int max_elementos) {
    FILE *f = fopen(ruta, "r");
    if (!f) {
        fatal("Error al abrir archivo de lista");
    }
    char linea[MAX_LINEA];
    int count = 0;
    while (fgets(linea, sizeof(linea), f)) {
        limpiar_caracteres(linea);
        if (linea[0] == '\0') {
            continue;
        }
        if (count >= max_elementos) {
            fprintf(stderr, "[ERROR] Se superó el número máximo permitido (%d) en %s\n", max_elementos, ruta);
            fclose(f);
            exit(EXIT_FAILURE);
        }
        strncpy(mapa[count], linea, MAX_NOMBRE - 1);
        mapa[count][MAX_NOMBRE - 1] = '\0';
        count++;
    }
    fclose(f);
    return count;
}

static int buscar_nombre(const char *nombre, char mapa[][MAX_NOMBRE], int total) {
    int i;
    for (i = 0; i < total; ++i) {
        if (strcmp(nombre, mapa[i]) == 0) {
            return i;
        }
    }
    return -1;
}

static void agregar_a_cola(int recurso_idx, int proceso_idx) {
    int pos = cola_len[recurso_idx]++;
    cola_espera[recurso_idx][pos] = proceso_idx;
}

static int extraer_de_cola(int recurso_idx) {
    int i;
    for (i = 0; i < cola_len[recurso_idx]; ++i) {
        int proc = cola_espera[recurso_idx][i];
        if (proc != -1) {
            cola_espera[recurso_idx][i] = -1;
            return proc;
        }
    }
    return -1;
}

static void asignar_recurso(int recurso_idx, int proceso_idx) {
    recurso_dueno[recurso_idx] = proceso_idx;
}

static void procesar_instrucciones(const char *ruta) {
    FILE *f = fopen(ruta, "r");
    if (!f) {
        fatal("Error al abrir archivo de instrucciones");
    }
    char proc[MAX_NOMBRE], accion[4], recurso[MAX_NOMBRE];

    while (fscanf(f, "%31s %3s %31s", proc, accion, recurso) == 3) {
        int p_idx = buscar_nombre(proc, procesos_map, total_procesos);
        int r_idx = buscar_nombre(recurso, recursos_map, total_recursos);
        if (p_idx == -1 || r_idx == -1) {
            fprintf(stderr, "[WARN] Instrucción ignorada por nombres inválidos: %s %s %s\n", proc, accion, recurso);
            continue;
        }

        if (toupper((unsigned char)accion[0]) == 'S') {
            if (recurso_dueno[r_idx] == -1) {
                asignar_recurso(r_idx, p_idx);
            } else {
                espera[p_idx][r_idx] = 1;
                agregar_a_cola(r_idx, p_idx);
            }
        } else if (toupper((unsigned char)accion[0]) == 'L') {
            if (recurso_dueno[r_idx] != p_idx) {
                fprintf(stderr, "[WARN] Proceso %s intenta liberar recurso %s sin poseerlo.\n", proc, recurso);
                continue;
            }
            int siguiente = extraer_de_cola(r_idx);
            if (siguiente != -1) {
                espera[siguiente][r_idx] = 0;
                asignar_recurso(r_idx, siguiente);
            } else {
                recurso_dueno[r_idx] = -1;
            }
        } else {
            fprintf(stderr, "[WARN] Acción desconocida '%s' ignorada.\n", accion);
        }
    }
    fclose(f);
}

static void construir_grafo(int *total_nodos) {
    int nodos = total_procesos + total_recursos;
    int i;
    *total_nodos = nodos;
    for (i = 0; i < nodos; ++i) {
        int j;
        for (j = 0; j < nodos; ++j) {
            graph[i][j] = 0;
        }
    }

    for (i = 0; i < total_procesos; ++i) {
        strncpy(nombres_nodos[i], procesos_map[i], MAX_NOMBRE - 1);
        nombres_nodos[i][MAX_NOMBRE - 1] = '\0';
    }
    for (i = 0; i < total_recursos; ++i) {
        strncpy(nombres_nodos[total_procesos + i], recursos_map[i], MAX_NOMBRE - 1);
        nombres_nodos[total_procesos + i][MAX_NOMBRE - 1] = '\0';
    }

    {
        int r;
        for (r = 0; r < total_recursos; ++r) {
        int dueno = recurso_dueno[r];
        if (dueno != -1) {
            graph[total_procesos + r][dueno] = 1; // Recurso -> Proceso
        }
    }
    }

    {
        int p;
        for (p = 0; p < total_procesos; ++p) {
            int r2;
            for (r2 = 0; r2 < total_recursos; ++r2) {
                if (espera[p][r2]) {
                    graph[p][total_procesos + r2] = 1; // Proceso -> Recurso
                }
            }
        }
    }
}

static int reconstruir_ciclo(int inicio, int fin, int parent[], int ciclo[], int nodos) {
    int idx = 0;
    int actual = fin;
    int i, j, tmp;
    ciclo[idx++] = inicio;
    while (actual != inicio && actual != -1 && idx < nodos + 2) {
        ciclo[idx++] = actual;
        actual = parent[actual];
    }
    ciclo[idx++] = inicio;

    for (i = 0, j = idx - 1; i < j; ++i, --j) {
        tmp = ciclo[i];
        ciclo[i] = ciclo[j];
        ciclo[j] = tmp;
    }
    return idx;
}

static int dfs_buscar(int nodo, int nodos, int state[], int parent[], int ciclo[], int *len_ciclo) {
    state[nodo] = 1;
    int vecino;
    for (vecino = 0; vecino < nodos; ++vecino) {
        if (!graph[nodo][vecino]) {
            continue;
        }
        if (state[vecino] == 0) {
            parent[vecino] = nodo;
            if (dfs_buscar(vecino, nodos, state, parent, ciclo, len_ciclo)) {
                return 1;
            }
        } else if (state[vecino] == 1) {
            *len_ciclo = reconstruir_ciclo(vecino, nodo, parent, ciclo, nodos);
            return 1;
        }
    }
    state[nodo] = 2;
    return 0;
}

static int detectar_ciclo(int nodos, int ciclo[], int *len_ciclo) {
    int state[MAX_PROCESOS + MAX_RECURSOS] = {0};
    int parent[MAX_PROCESOS + MAX_RECURSOS];
    int i;
    for (i = 0; i < nodos; ++i) {
        parent[i] = -1;
    }

    for (i = 0; i < nodos; ++i) {
        if (state[i] == 0) {
            if (dfs_buscar(i, nodos, state, parent, ciclo, len_ciclo)) {
                return 1;
            }
        }
    }
    return 0;
}

static void imprimir_secuencia(const int nodos_idx[], int len) {
    int i;
    for (i = 0; i < len; ++i) {
        printf("%s", nombres_nodos[nodos_idx[i]]);
        if (i + 1 < len) {
            printf(" -> ");
        }
    }
    printf("\n");
}

int main(int argc, char *argv[]) {
    if (argc != 4) {
        fprintf(stderr, "Uso: %s procesos.txt recursos.txt instrucciones.txt\n", argv[0]);
        return EXIT_FAILURE;
    }

    total_procesos = cargar_lista(argv[1], procesos_map, MAX_PROCESOS);
    total_recursos = cargar_lista(argv[2], recursos_map, MAX_RECURSOS);

    if (total_procesos == 0 || total_recursos == 0) {
        fprintf(stderr, "[ERROR] Se requieren listas de procesos y recursos no vacías.\n");
        return EXIT_FAILURE;
    }

    {
        int r, k;
        for (r = 0; r < total_recursos; ++r) {
            recurso_dueno[r] = -1;
            cola_len[r] = 0;
            for (k = 0; k < MAX_PROCESOS; ++k) {
                cola_espera[r][k] = -1;
            }
        }
    }
    {
        int p, r;
        for (p = 0; p < total_procesos; ++p) {
            for (r = 0; r < total_recursos; ++r) {
                espera[p][r] = 0;
            }
        }
    }

    procesar_instrucciones(argv[3]);

    int nodos_totales = 0;
    construir_grafo(&nodos_totales);

    int ciclo[MAX_PROCESOS + MAX_RECURSOS];
    int len_ciclo = 0;
    if (detectar_ciclo(nodos_totales, ciclo, &len_ciclo)) {
        printf("Existe bloqueo, secuencia:\n");
        imprimir_secuencia(ciclo, len_ciclo);
    } else {
        printf("No Existe bloqueo, secuencia:\n");
        int desde = -1, hasta = -1;
        int i, j;
        for (i = 0; i < nodos_totales && desde == -1; ++i) {
            for (j = 0; j < nodos_totales; ++j) {
                if (graph[i][j]) {
                    desde = i;
                    hasta = j;
                    break;
                }
            }
        }
        if (desde == -1) {
            printf("(Sin dependencias actuales)\n");
        } else {
            int camino[2] = {desde, hasta};
            imprimir_secuencia(camino, 2);
        }
    }

    return EXIT_SUCCESS;
}