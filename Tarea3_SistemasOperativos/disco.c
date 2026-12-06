#include "disco.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BYTES_POR_KB 1024U
#define BYTES_POR_MB (1024U * 1024U)
#define MAXIMO_BLOQUES_MOSTRADOS 16U

// Multiplica dos tamanos evitando un desbordamiento.
static bool multiplicacion_segura(size_t valor,
                                  size_t factor,
                                  size_t *resultado) {
    if (valor > SIZE_MAX / factor) {
        return false;
    }

    *resultado = valor * factor;
    return true;
}

// Libera la memoria interna de un archivo.
static void liberar_archivo(Archivo *archivo) {
    if (archivo == NULL) {
        return;
    }

    free(archivo->bloques_datos);
    free(archivo->bloques_indice);
    free(archivo);
}

// Busca el primer espacio contiguo suficientemente grande.
static bool buscar_espacio_contiguo(const Simulacion *simulacion,
                                    size_t bloques_necesarios,
                                    size_t *inicio) {
    size_t consecutivos = 0;

    for (size_t i = 0; i < simulacion->total_bloques; i++) {
        if (simulacion->bloques[i].tipo == BLOQUE_LIBRE) {
            consecutivos++;

            if (consecutivos == bloques_necesarios) {
                *inicio = i + 1 - bloques_necesarios;
                return true;
            }
        } else {
            consecutivos = 0;
        }
    }

    return false;
}

// Registra un archivo dentro del arreglo de archivos activos.
static bool registrar_archivo(Simulacion *simulacion, Archivo *archivo) {
    if (simulacion->cantidad_archivos_activos >=
        simulacion->capacidad_archivos) {
        return false;
    }

    simulacion->archivos_activos[simulacion->cantidad_archivos_activos] =
        archivo;
    simulacion->cantidad_archivos_activos++;
    simulacion->siguiente_archivo_id++;
    return true;
}

// Muestra una lista de posiciones fisicas sin saturar la terminal.
static void mostrar_lista_bloques(const int *bloques, size_t cantidad) {
    size_t limite = cantidad < MAXIMO_BLOQUES_MOSTRADOS
                        ? cantidad
                        : MAXIMO_BLOQUES_MOSTRADOS;

    for (size_t i = 0; i < limite; i++) {
        printf("%d%s", bloques[i], i + 1 == limite ? "" : " -> ");
    }

    if (cantidad > limite) {
        printf(" -> ... (%zu bloques en total)", cantidad);
    }

    putchar('\n');
}

// Convierte el texto del mecanismo al valor correspondiente.
bool convertir_mecanismo(const char *texto, MecanismoAsignacion *mecanismo) {
    if (strcmp(texto, "contigua") == 0) {
        *mecanismo = ASIGNACION_CONTIGUA;
        return true;
    }

    if (strcmp(texto, "enlazada") == 0) {
        *mecanismo = ASIGNACION_ENLAZADA;
        return true;
    }

    if (strcmp(texto, "indexada") == 0) {
        *mecanismo = ASIGNACION_INDEXADA;
        return true;
    }

    return false;
}

// Entrega el nombre legible del mecanismo.
const char *nombre_mecanismo(MecanismoAsignacion mecanismo) {
    switch (mecanismo) {
        case ASIGNACION_CONTIGUA:
            return "contigua";
        case ASIGNACION_ENLAZADA:
            return "enlazada";
        case ASIGNACION_INDEXADA:
            return "indexada";
        default:
            return "desconocida";
    }
}

// Inicializa la configuracion, los bloques y el registro de archivos.
bool inicializar_simulacion(Simulacion *simulacion,
                            size_t disco_mb,
                            size_t bloque_kb,
                            MecanismoAsignacion mecanismo,
                            size_t archivo_min_kb,
                            size_t archivo_max_kb,
                            unsigned int valor_inicial) {
    memset(simulacion, 0, sizeof(*simulacion));

    if (!multiplicacion_segura(disco_mb, BYTES_POR_MB,
                               &simulacion->tamano_disco_bytes) ||
        !multiplicacion_segura(bloque_kb, BYTES_POR_KB,
                               &simulacion->tamano_bloque_bytes) ||
        !multiplicacion_segura(archivo_min_kb, BYTES_POR_KB,
                               &simulacion->tamano_min_archivo_bytes) ||
        !multiplicacion_segura(archivo_max_kb, BYTES_POR_KB,
                               &simulacion->tamano_max_archivo_bytes)) {
        fprintf(stderr, "Error: uno de los tamanos es demasiado grande.\n");
        return false;
    }

    if (simulacion->tamano_bloque_bytes >
        simulacion->tamano_disco_bytes) {
        fprintf(stderr, "Error: el bloque no puede ser mayor que el disco.\n");
        return false;
    }

    if (archivo_min_kb > archivo_max_kb) {
        fprintf(stderr,
                "Error: el tamano minimo de archivo no puede superar al maximo.\n");
        return false;
    }

    if (mecanismo == ASIGNACION_ENLAZADA &&
        simulacion->tamano_bloque_bytes <= TAMANO_PUNTERO_BYTES) {
        fprintf(stderr,
                "Error: el bloque debe dejar espacio para datos y un puntero.\n");
        return false;
    }

    if (mecanismo == ASIGNACION_INDEXADA &&
        simulacion->tamano_bloque_bytes < TAMANO_PUNTERO_BYTES) {
        fprintf(stderr,
                "Error: el bloque indice no puede almacenar referencias.\n");
        return false;
    }

    simulacion->total_bloques = simulacion->tamano_disco_bytes /
                                simulacion->tamano_bloque_bytes;
    simulacion->bytes_sin_utilizar = simulacion->tamano_disco_bytes %
                                     simulacion->tamano_bloque_bytes;
    simulacion->mecanismo = mecanismo;
    simulacion->valor_inicial = valor_inicial;

    if (simulacion->total_bloques == 0 ||
        simulacion->total_bloques > (size_t)INT_MAX) {
        fprintf(stderr, "Error: cantidad de bloques no soportada.\n");
        return false;
    }

    simulacion->bloques = calloc(simulacion->total_bloques,
                                 sizeof(Bloque));
    if (simulacion->bloques == NULL) {
        fprintf(stderr, "Error: no fue posible reservar el disco logico.\n");
        return false;
    }

    for (size_t i = 0; i < simulacion->total_bloques; i++) {
        simulacion->bloques[i].archivo_id = -1;
        simulacion->bloques[i].tipo = BLOQUE_LIBRE;
        simulacion->bloques[i].siguiente = -1;
    }

    simulacion->capacidad_archivos = simulacion->total_bloques;
    simulacion->archivos_activos = calloc(simulacion->capacidad_archivos,
                                          sizeof(Archivo *));
    if (simulacion->archivos_activos == NULL) {
        fprintf(stderr,
                "Error: no fue posible crear el registro de archivos.\n");
        free(simulacion->bloques);
        simulacion->bloques = NULL;
        return false;
    }

    simulacion->siguiente_archivo_id = 1;
    return true;
}

// Libera toda la memoria utilizada por la simulacion.
void destruir_simulacion(Simulacion *simulacion) {
    for (size_t i = 0; i < simulacion->cantidad_archivos_activos; i++) {
        liberar_archivo(simulacion->archivos_activos[i]);
    }

    free(simulacion->archivos_activos);
    free(simulacion->bloques);
    simulacion->archivos_activos = NULL;
    simulacion->bloques = NULL;
    simulacion->cantidad_archivos_activos = 0;
    simulacion->total_bloques = 0;
}

// Calcula los bloques necesarios redondeando hacia arriba.
size_t calcular_bloques_necesarios(size_t tamano_archivo,
                                   size_t capacidad_bloque) {
    if (capacidad_bloque == 0) {
        return 0;
    }

    return tamano_archivo / capacidad_bloque +
           (tamano_archivo % capacidad_bloque != 0);
}

// Entrega un mensaje para el resultado de una creacion.
const char *nombre_resultado_creacion(ResultadoCreacion resultado) {
    switch (resultado) {
        case CREACION_EXITOSA:
            return "creacion exitosa";
        case ERROR_SIN_ESPACIO:
            return "no existen suficientes bloques libres";
        case ERROR_FRAGMENTACION_EXTERNA:
            return "la fragmentacion externa impide la asignacion";
        case ERROR_MEMORIA:
            return "no fue posible reservar memoria";
        case ERROR_MECANISMO:
            return "el mecanismo seleccionado no corresponde";
        default:
            return "resultado desconocido";
    }
}

// Crea un archivo mediante asignacion contigua.
ResultadoCreacion crear_archivo_contiguo(Simulacion *simulacion,
                                         size_t tamano_archivo,
                                         Archivo **archivo_creado) {
    *archivo_creado = NULL;

    if (simulacion->mecanismo != ASIGNACION_CONTIGUA) {
        return ERROR_MECANISMO;
    }

    size_t necesarios = calcular_bloques_necesarios(
        tamano_archivo, simulacion->tamano_bloque_bytes);

    if (contar_bloques_libres(simulacion) < necesarios) {
        return ERROR_SIN_ESPACIO;
    }

    size_t inicio = 0;
    if (!buscar_espacio_contiguo(simulacion, necesarios, &inicio)) {
        return ERROR_FRAGMENTACION_EXTERNA;
    }

    Archivo *archivo = calloc(1, sizeof(Archivo));
    if (archivo == NULL) {
        return ERROR_MEMORIA;
    }

    archivo->bloques_datos = malloc(necesarios * sizeof(int));
    if (archivo->bloques_datos == NULL) {
        liberar_archivo(archivo);
        return ERROR_MEMORIA;
    }

    archivo->id = simulacion->siguiente_archivo_id;
    archivo->tamano_bytes = tamano_archivo;
    archivo->cantidad_bloques_datos = necesarios;

    for (size_t i = 0; i < necesarios; i++) {
        size_t posicion = inicio + i;
        archivo->bloques_datos[i] = (int)posicion;
        simulacion->bloques[posicion].archivo_id = archivo->id;
        simulacion->bloques[posicion].tipo = BLOQUE_DATOS;
        simulacion->bloques[posicion].siguiente = -1;
    }

    if (!registrar_archivo(simulacion, archivo)) {
        for (size_t i = 0; i < necesarios; i++) {
            size_t posicion = inicio + i;
            simulacion->bloques[posicion].archivo_id = -1;
            simulacion->bloques[posicion].tipo = BLOQUE_LIBRE;
        }
        liberar_archivo(archivo);
        return ERROR_SIN_ESPACIO;
    }

    *archivo_creado = archivo;
    return CREACION_EXITOSA;
}

// Crea un archivo mediante asignacion enlazada.
ResultadoCreacion crear_archivo_enlazado(Simulacion *simulacion,
                                         size_t tamano_archivo,
                                         Archivo **archivo_creado) {
    *archivo_creado = NULL;

    if (simulacion->mecanismo != ASIGNACION_ENLAZADA) {
        return ERROR_MECANISMO;
    }

    size_t capacidad_util = simulacion->tamano_bloque_bytes -
                            TAMANO_PUNTERO_BYTES;
    size_t necesarios = calcular_bloques_necesarios(tamano_archivo,
                                                     capacidad_util);

    if (contar_bloques_libres(simulacion) < necesarios) {
        return ERROR_SIN_ESPACIO;
    }

    Archivo *archivo = calloc(1, sizeof(Archivo));
    if (archivo == NULL) {
        return ERROR_MEMORIA;
    }

    archivo->bloques_datos = malloc(necesarios * sizeof(int));
    if (archivo->bloques_datos == NULL) {
        liberar_archivo(archivo);
        return ERROR_MEMORIA;
    }

    archivo->id = simulacion->siguiente_archivo_id;
    archivo->tamano_bytes = tamano_archivo;
    archivo->cantidad_bloques_datos = necesarios;

    size_t asignados = 0;
    int anterior = -1;

    for (size_t i = 0;
         i < simulacion->total_bloques && asignados < necesarios;
         i++) {
        if (simulacion->bloques[i].tipo != BLOQUE_LIBRE) {
            continue;
        }

        archivo->bloques_datos[asignados] = (int)i;
        simulacion->bloques[i].archivo_id = archivo->id;
        simulacion->bloques[i].tipo = BLOQUE_DATOS;
        simulacion->bloques[i].siguiente = -1;

        if (anterior != -1) {
            simulacion->bloques[anterior].siguiente = (int)i;
        }

        anterior = (int)i;
        asignados++;
    }

    if (!registrar_archivo(simulacion, archivo)) {
        for (size_t i = 0; i < necesarios; i++) {
            int posicion = archivo->bloques_datos[i];
            simulacion->bloques[posicion].archivo_id = -1;
            simulacion->bloques[posicion].tipo = BLOQUE_LIBRE;
            simulacion->bloques[posicion].siguiente = -1;
        }
        liberar_archivo(archivo);
        return ERROR_SIN_ESPACIO;
    }

    *archivo_creado = archivo;
    return CREACION_EXITOSA;
}

// Crea un archivo mediante asignacion indexada.
ResultadoCreacion crear_archivo_indexado(Simulacion *simulacion,
                                         size_t tamano_archivo,
                                         Archivo **archivo_creado) {
    *archivo_creado = NULL;

    if (simulacion->mecanismo != ASIGNACION_INDEXADA) {
        return ERROR_MECANISMO;
    }

    size_t bloques_datos = calcular_bloques_necesarios(
        tamano_archivo, simulacion->tamano_bloque_bytes);
    size_t referencias_por_indice = simulacion->tamano_bloque_bytes /
                                     TAMANO_PUNTERO_BYTES;
    size_t bloques_indice = calcular_bloques_necesarios(
        bloques_datos, referencias_por_indice);
    size_t total_necesarios = bloques_datos + bloques_indice;

    if (contar_bloques_libres(simulacion) < total_necesarios) {
        return ERROR_SIN_ESPACIO;
    }

    Archivo *archivo = calloc(1, sizeof(Archivo));
    if (archivo == NULL) {
        return ERROR_MEMORIA;
    }

    archivo->bloques_datos = malloc(bloques_datos * sizeof(int));
    archivo->bloques_indice = malloc(bloques_indice * sizeof(int));
    if (archivo->bloques_datos == NULL || archivo->bloques_indice == NULL) {
        liberar_archivo(archivo);
        return ERROR_MEMORIA;
    }

    archivo->id = simulacion->siguiente_archivo_id;
    archivo->tamano_bytes = tamano_archivo;
    archivo->cantidad_bloques_datos = bloques_datos;
    archivo->cantidad_bloques_indice = bloques_indice;

    size_t indices_asignados = 0;
    for (size_t i = 0;
         i < simulacion->total_bloques && indices_asignados < bloques_indice;
         i++) {
        if (simulacion->bloques[i].tipo != BLOQUE_LIBRE) {
            continue;
        }

        archivo->bloques_indice[indices_asignados] = (int)i;
        simulacion->bloques[i].archivo_id = archivo->id;
        simulacion->bloques[i].tipo = BLOQUE_INDICE;
        simulacion->bloques[i].siguiente = -1;
        indices_asignados++;
    }

    size_t datos_asignados = 0;
    for (size_t i = 0;
         i < simulacion->total_bloques && datos_asignados < bloques_datos;
         i++) {
        if (simulacion->bloques[i].tipo != BLOQUE_LIBRE) {
            continue;
        }

        archivo->bloques_datos[datos_asignados] = (int)i;
        simulacion->bloques[i].archivo_id = archivo->id;
        simulacion->bloques[i].tipo = BLOQUE_DATOS;
        simulacion->bloques[i].siguiente = -1;
        datos_asignados++;
    }

    if (!registrar_archivo(simulacion, archivo)) {
        for (size_t i = 0; i < bloques_datos; i++) {
            int posicion = archivo->bloques_datos[i];
            simulacion->bloques[posicion].archivo_id = -1;
            simulacion->bloques[posicion].tipo = BLOQUE_LIBRE;
        }
        for (size_t i = 0; i < bloques_indice; i++) {
            int posicion = archivo->bloques_indice[i];
            simulacion->bloques[posicion].archivo_id = -1;
            simulacion->bloques[posicion].tipo = BLOQUE_LIBRE;
        }
        liberar_archivo(archivo);
        return ERROR_SIN_ESPACIO;
    }

    *archivo_creado = archivo;
    return CREACION_EXITOSA;
}

// Crea un archivo con el mecanismo seleccionado.
ResultadoCreacion crear_archivo(Simulacion *simulacion,
                                size_t tamano_archivo,
                                Archivo **archivo_creado) {
    ResultadoCreacion resultado;

    switch (simulacion->mecanismo) {
        case ASIGNACION_CONTIGUA:
            resultado = crear_archivo_contiguo(simulacion,
                                                tamano_archivo,
                                                archivo_creado);
            break;
        case ASIGNACION_ENLAZADA:
            resultado = crear_archivo_enlazado(simulacion,
                                                tamano_archivo,
                                                archivo_creado);
            break;
        case ASIGNACION_INDEXADA:
            resultado = crear_archivo_indexado(simulacion,
                                                tamano_archivo,
                                                archivo_creado);
            break;
        default:
            *archivo_creado = NULL;
            return ERROR_MECANISMO;
    }

    if (resultado == CREACION_EXITOSA) {
        simulacion->total_archivos_creados++;
    }

    return resultado;
}

// Elimina un archivo activo y libera todos sus bloques.
bool eliminar_archivo(Simulacion *simulacion,
                      size_t indice_archivo,
                      int *id_eliminado) {
    if (indice_archivo >= simulacion->cantidad_archivos_activos) {
        return false;
    }

    Archivo *archivo = simulacion->archivos_activos[indice_archivo];

    if (id_eliminado != NULL) {
        *id_eliminado = archivo->id;
    }

    for (size_t i = 0; i < archivo->cantidad_bloques_datos; i++) {
        int posicion = archivo->bloques_datos[i];
        simulacion->bloques[posicion].archivo_id = -1;
        simulacion->bloques[posicion].tipo = BLOQUE_LIBRE;
        simulacion->bloques[posicion].siguiente = -1;
    }

    for (size_t i = 0; i < archivo->cantidad_bloques_indice; i++) {
        int posicion = archivo->bloques_indice[i];
        simulacion->bloques[posicion].archivo_id = -1;
        simulacion->bloques[posicion].tipo = BLOQUE_LIBRE;
        simulacion->bloques[posicion].siguiente = -1;
    }

    liberar_archivo(archivo);

    for (size_t i = indice_archivo;
         i + 1 < simulacion->cantidad_archivos_activos;
         i++) {
        simulacion->archivos_activos[i] =
            simulacion->archivos_activos[i + 1];
    }

    simulacion->cantidad_archivos_activos--;
    simulacion->archivos_activos[simulacion->cantidad_archivos_activos] =
        NULL;
    simulacion->total_archivos_eliminados++;
    return true;
}

// Localiza una posicion logica y calcula su costo de acceso.
bool acceder_archivo(const Simulacion *simulacion,
                     size_t indice_archivo,
                     size_t posicion_logica,
                     ResultadoAcceso *resultado) {
    if (indice_archivo >= simulacion->cantidad_archivos_activos ||
        resultado == NULL) {
        return false;
    }

    const Archivo *archivo = simulacion->archivos_activos[indice_archivo];
    if (posicion_logica >= archivo->tamano_bytes) {
        return false;
    }

    size_t capacidad_datos = simulacion->tamano_bloque_bytes;
    if (simulacion->mecanismo == ASIGNACION_ENLAZADA) {
        capacidad_datos -= TAMANO_PUNTERO_BYTES;
    }

    size_t bloque_logico = posicion_logica / capacidad_datos;
    resultado->archivo_id = archivo->id;
    resultado->posicion_logica = posicion_logica;
    resultado->bloque_logico = bloque_logico;
    resultado->desplazamiento = posicion_logica % capacidad_datos;
    resultado->bloque_indice = -1;

    if (simulacion->mecanismo == ASIGNACION_CONTIGUA) {
        resultado->bloque_fisico = archivo->bloques_datos[bloque_logico];
        resultado->cantidad_accesos = 1;
        return true;
    }

    if (simulacion->mecanismo == ASIGNACION_ENLAZADA) {
        int actual = archivo->bloques_datos[0];
        size_t accesos = 1;

        for (size_t i = 0; i < bloque_logico; i++) {
            if (actual == -1) {
                return false;
            }
            actual = simulacion->bloques[actual].siguiente;
            accesos++;
        }

        if (actual == -1) {
            return false;
        }

        resultado->bloque_fisico = actual;
        resultado->cantidad_accesos = accesos;
        return true;
    }

    if (simulacion->mecanismo == ASIGNACION_INDEXADA) {
        size_t referencias_por_indice = simulacion->tamano_bloque_bytes /
                                         TAMANO_PUNTERO_BYTES;
        size_t numero_indice = bloque_logico / referencias_por_indice;

        if (numero_indice >= archivo->cantidad_bloques_indice) {
            return false;
        }

        resultado->bloque_indice = archivo->bloques_indice[numero_indice];
        resultado->bloque_fisico = archivo->bloques_datos[bloque_logico];
        resultado->cantidad_accesos = 2;
        return true;
    }

    return false;
}

// Cuenta la cantidad actual de bloques libres.
size_t contar_bloques_libres(const Simulacion *simulacion) {
    size_t libres = 0;

    for (size_t i = 0; i < simulacion->total_bloques; i++) {
        if (simulacion->bloques[i].tipo == BLOQUE_LIBRE) {
            libres++;
        }
    }

    return libres;
}

// Calcula el mayor grupo de bloques libres consecutivos.
size_t calcular_mayor_espacio_libre(const Simulacion *simulacion) {
    size_t actual = 0;
    size_t mayor = 0;

    for (size_t i = 0; i < simulacion->total_bloques; i++) {
        if (simulacion->bloques[i].tipo == BLOQUE_LIBRE) {
            actual++;
            if (actual > mayor) {
                mayor = actual;
            }
        } else {
            actual = 0;
        }
    }

    return mayor;
}

// Calcula la fragmentacion externa actual.
size_t calcular_fragmentacion_externa(const Simulacion *simulacion) {
    size_t libres = contar_bloques_libres(simulacion);
    size_t mayor = calcular_mayor_espacio_libre(simulacion);
    return libres - mayor;
}

// Actualiza y devuelve la fragmentacion externa actual.
size_t actualizar_fragmentacion_maxima(Simulacion *simulacion) {
    size_t actual = calcular_fragmentacion_externa(simulacion);

    if (actual > simulacion->fragmentacion_maxima) {
        simulacion->fragmentacion_maxima = actual;
    }

    return actual;
}

// Calcula la suma de los tamanos logicos de los archivos activos.
size_t calcular_bytes_logicos_activos(const Simulacion *simulacion) {
    size_t total = 0;

    for (size_t i = 0; i < simulacion->cantidad_archivos_activos; i++) {
        total += simulacion->archivos_activos[i]->tamano_bytes;
    }

    return total;
}

// Muestra la configuracion inicial.
void mostrar_configuracion(const Simulacion *simulacion) {
    printf("\n=== CONFIGURACION DE LA SIMULACION ===\n");
    printf("Mecanismo                 : %s\n",
           nombre_mecanismo(simulacion->mecanismo));
    printf("Tamano del disco          : %zu bytes\n",
           simulacion->tamano_disco_bytes);
    printf("Tamano de cada bloque     : %zu bytes\n",
           simulacion->tamano_bloque_bytes);
    printf("Cantidad total de bloques : %zu\n",
           simulacion->total_bloques);
    printf("Bloques libres            : %zu\n",
           contar_bloques_libres(simulacion));
    printf("Rango de archivos         : %zu a %zu bytes\n",
           simulacion->tamano_min_archivo_bytes,
           simulacion->tamano_max_archivo_bytes);
    printf("Valor inicial aleatorio   : %u\n",
           simulacion->valor_inicial);

    if (simulacion->bytes_sin_utilizar > 0) {
        printf("Bytes fuera de bloques    : %zu\n",
               simulacion->bytes_sin_utilizar);
    }
}

// Muestra una parte del mapa fisico del disco.
void mostrar_mapa_disco(const Simulacion *simulacion, size_t maximo) {
    size_t cantidad = simulacion->total_bloques < maximo
                          ? simulacion->total_bloques
                          : maximo;

    printf("\nMapa del disco (L=libre, D=datos, I=indice):\n");

    for (size_t i = 0; i < cantidad; i++) {
        if (simulacion->bloques[i].tipo == BLOQUE_LIBRE) {
            printf("[%zu:L] ", i);
        } else if (simulacion->bloques[i].tipo == BLOQUE_DATOS) {
            printf("[%zu:D%d] ", i, simulacion->bloques[i].archivo_id);
        } else {
            printf("[%zu:I%d] ", i, simulacion->bloques[i].archivo_id);
        }

        if ((i + 1) % 8 == 0) {
            putchar('\n');
        }
    }

    if (cantidad % 8 != 0) {
        putchar('\n');
    }

    if (cantidad < simulacion->total_bloques) {
        printf("... se muestran %zu de %zu bloques.\n",
               cantidad, simulacion->total_bloques);
    }
}

// Muestra el archivo y sus bloques de datos.
void mostrar_archivo(const Archivo *archivo) {
    printf("Archivo %d creado: %zu bytes, %zu bloques de datos.\n",
           archivo->id,
           archivo->tamano_bytes,
           archivo->cantidad_bloques_datos);
    printf("Ubicaciones de datos      : ");
    mostrar_lista_bloques(archivo->bloques_datos,
                          archivo->cantidad_bloques_datos);
}

// Muestra la cadena de punteros de un archivo enlazado.
void mostrar_cadena_enlazada(const Simulacion *simulacion,
                             const Archivo *archivo) {
    printf("Cadena de punteros        : ");

    int actual = archivo->bloques_datos[0];
    size_t mostrados = 0;

    while (actual != -1 && mostrados < MAXIMO_BLOQUES_MOSTRADOS) {
        printf("%d -> ", actual);
        actual = simulacion->bloques[actual].siguiente;
        mostrados++;
    }

    if (actual == -1) {
        printf("FIN\n");
    } else {
        printf("...\n");
    }
}

// Muestra los indices y referencias de un archivo indexado.
void mostrar_asignacion_indexada(const Simulacion *simulacion,
                                 const Archivo *archivo) {
    size_t referencias_por_indice = simulacion->tamano_bloque_bytes /
                                     TAMANO_PUNTERO_BYTES;

    printf("Bloques de indice        : ");
    mostrar_lista_bloques(archivo->bloques_indice,
                          archivo->cantidad_bloques_indice);

    for (size_t indice = 0;
         indice < archivo->cantidad_bloques_indice;
         indice++) {
        size_t inicio = indice * referencias_por_indice;
        size_t fin = inicio + referencias_por_indice;

        if (fin > archivo->cantidad_bloques_datos) {
            fin = archivo->cantidad_bloques_datos;
        }

        printf("Indice %d referencia     : ",
               archivo->bloques_indice[indice]);
        mostrar_lista_bloques(&archivo->bloques_datos[inicio], fin - inicio);
    }
}

// Muestra las estadisticas finales de la simulacion.
void mostrar_estadisticas_finales(const Simulacion *simulacion,
                                  const char *motivo_termino) {
    size_t libres = contar_bloques_libres(simulacion);
    size_t ocupados = simulacion->total_bloques - libres;
    size_t fragmentacion = calcular_fragmentacion_externa(simulacion);
    size_t bytes_logicos = calcular_bytes_logicos_activos(simulacion);
    double utilizacion = simulacion->total_bloques == 0
                             ? 0.0
                             : 100.0 * (double)ocupados /
                                   (double)simulacion->total_bloques;
    double promedio = simulacion->total_accesos_logicos == 0
                          ? 0.0
                          : (double)simulacion->suma_costos_acceso /
                                (double)simulacion->total_accesos_logicos;

    printf("\n=== ESTADISTICAS FINALES ===\n");
    printf("Motivo de termino         : %s\n", motivo_termino);
    printf("Mecanismo                 : %s\n",
           nombre_mecanismo(simulacion->mecanismo));
    printf("Archivos creados          : %zu\n",
           simulacion->total_archivos_creados);
    printf("Archivos eliminados       : %zu\n",
           simulacion->total_archivos_eliminados);
    printf("Archivos activos          : %zu\n",
           simulacion->cantidad_archivos_activos);
    printf("Bloques ocupados          : %zu\n", ocupados);
    printf("Bloques libres            : %zu\n", libres);
    printf("Utilizacion fisica        : %.2f%%\n", utilizacion);
    printf("Bytes logicos activos     : %zu\n", bytes_logicos);
    printf("Fragmentacion actual      : %zu bloques\n", fragmentacion);
    printf("Fragmentacion maxima      : %zu bloques\n",
           simulacion->fragmentacion_maxima);
    printf("Accesos logicos realizados: %zu\n",
           simulacion->total_accesos_logicos);
    printf("Promedio costo de acceso  : %.2f accesos\n", promedio);
}
