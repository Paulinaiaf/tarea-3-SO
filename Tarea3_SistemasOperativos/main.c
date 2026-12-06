#define _POSIX_C_SOURCE 200809L

#include "disco.h"

#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define INTERVALO_CREACION_SEGUNDOS 2U
#define INICIO_EVENTOS_SEGUNDOS 30U
#define INTERVALO_EVENTOS_SEGUNDOS 5U

static volatile sig_atomic_t detener_simulacion = 0;

// Atiende Ctrl+C sin liberar memoria dentro de la senal.
static void manejar_senial(int senal) {
    (void)senal;
    detener_simulacion = 1;
}

// Muestra la forma correcta de ejecutar el programa.
static void mostrar_uso(const char *programa) {
    fprintf(stderr,
            "Uso: %s <disco_MB> <bloque_KB> <mecanismo> "
            "<archivo_min_KB> <archivo_max_KB> [valor_inicial]\n",
            programa);
    fprintf(stderr, "Mecanismos: contigua, enlazada o indexada.\n");
    fprintf(stderr, "Ejemplo: %s 4 4 contigua 64 128 1234\n", programa);
}

// Convierte un texto a un entero positivo de tipo size_t.
static bool convertir_entero_positivo(const char *texto,
                                      size_t *resultado) {
    char *fin = NULL;
    errno = 0;
    unsigned long long valor = strtoull(texto, &fin, 10);

    if (errno != 0 || fin == texto || *fin != '\0' || valor == 0 ||
        valor > SIZE_MAX) {
        return false;
    }

    *resultado = (size_t)valor;
    return true;
}

// Convierte el valor inicial opcional a unsigned int.
static bool convertir_valor_inicial(const char *texto,
                                    unsigned int *resultado) {
    char *fin = NULL;
    errno = 0;
    unsigned long valor = strtoul(texto, &fin, 10);

    if (errno != 0 || fin == texto || *fin != '\0' || valor > UINT_MAX) {
        return false;
    }

    *resultado = (unsigned int)valor;
    return true;
}

// Espera un segundo real entre cada revision de eventos.
static void esperar_un_segundo(void) {
    struct timespec tiempo;
    tiempo.tv_sec = 1;
    tiempo.tv_nsec = 0;

    while (!detener_simulacion &&
           nanosleep(&tiempo, &tiempo) == -1 &&
           errno == EINTR) {
    }
}

// Genera un valor aleatorio size_t dentro de un rango inclusivo.
static size_t aleatorio_en_rango(size_t minimo, size_t maximo) {
    if (minimo >= maximo) {
        return minimo;
    }

    double fraccion = (double)rand() / ((double)RAND_MAX + 1.0);
    double amplitud = (double)(maximo - minimo) + 1.0;
    return minimo + (size_t)(fraccion * amplitud);
}

// Muestra los detalles particulares del mecanismo seleccionado.
static void mostrar_detalle_creacion(const Simulacion *simulacion,
                                     const Archivo *archivo) {
    mostrar_archivo(archivo);

    if (simulacion->mecanismo == ASIGNACION_ENLAZADA) {
        mostrar_cadena_enlazada(simulacion, archivo);
    } else if (simulacion->mecanismo == ASIGNACION_INDEXADA) {
        mostrar_asignacion_indexada(simulacion, archivo);
    }
}

// Ejecuta un evento de creacion de archivo.
static ResultadoCreacion ejecutar_creacion(Simulacion *simulacion,
                                           unsigned long segundo) {
    size_t tamano = aleatorio_en_rango(
        simulacion->tamano_min_archivo_bytes,
        simulacion->tamano_max_archivo_bytes);
    Archivo *archivo = NULL;
    ResultadoCreacion resultado = crear_archivo(simulacion,
                                                 tamano,
                                                 &archivo);

    printf("\n[%lu s][CREACION] Tamano seleccionado: %zu bytes\n",
           segundo, tamano);

    if (resultado != CREACION_EXITOSA) {
        printf("No se pudo crear el archivo: %s.\n",
               nombre_resultado_creacion(resultado));
        return resultado;
    }

    mostrar_detalle_creacion(simulacion, archivo);
    printf("Archivos activos          : %zu\n",
           simulacion->cantidad_archivos_activos);
    printf("Bloques libres            : %zu\n",
           contar_bloques_libres(simulacion));
    printf("Fragmentacion externa     : %zu bloques\n",
           actualizar_fragmentacion_maxima(simulacion));
    return CREACION_EXITOSA;
}

// Ejecuta la eliminacion aleatoria de un archivo activo.
static void ejecutar_eliminacion(Simulacion *simulacion,
                                 unsigned long segundo) {
    printf("\n[%lu s][ELIMINACION]\n", segundo);

    if (simulacion->cantidad_archivos_activos == 0) {
        printf("No existen archivos activos para eliminar.\n");
        return;
    }

    size_t indice = aleatorio_en_rango(
        0, simulacion->cantidad_archivos_activos - 1);
    int id_eliminado = -1;

    if (!eliminar_archivo(simulacion, indice, &id_eliminado)) {
        printf("No fue posible eliminar el archivo seleccionado.\n");
        return;
    }

    printf("Archivo eliminado         : %d\n", id_eliminado);
    printf("Archivos activos          : %zu\n",
           simulacion->cantidad_archivos_activos);
    printf("Bloques libres            : %zu\n",
           contar_bloques_libres(simulacion));
    printf("Fragmentacion externa     : %zu bloques\n",
           actualizar_fragmentacion_maxima(simulacion));
    mostrar_mapa_disco(simulacion, 32);
}

// Ejecuta el acceso a una posicion logica de un archivo aleatorio.
static void ejecutar_acceso(Simulacion *simulacion,
                            unsigned long segundo) {
    printf("\n[%lu s][ACCESO LOGICO]\n", segundo);

    if (simulacion->cantidad_archivos_activos == 0) {
        printf("No existen archivos activos para acceder.\n");
        return;
    }

    size_t indice = aleatorio_en_rango(
        0, simulacion->cantidad_archivos_activos - 1);
    Archivo *archivo = simulacion->archivos_activos[indice];
    size_t posicion = aleatorio_en_rango(0, archivo->tamano_bytes - 1);
    ResultadoAcceso resultado;

    if (!acceder_archivo(simulacion, indice, posicion, &resultado)) {
        printf("No fue posible localizar la posicion seleccionada.\n");
        return;
    }

    simulacion->total_accesos_logicos++;
    simulacion->suma_costos_acceso += resultado.cantidad_accesos;

    printf("Archivo                   : %d\n", resultado.archivo_id);
    printf("Posicion logica (byte)    : %zu\n", resultado.posicion_logica);
    printf("Bloque logico             : %zu\n", resultado.bloque_logico);

    if (resultado.bloque_indice != -1) {
        printf("Bloque indice consultado  : %d\n", resultado.bloque_indice);
    }

    printf("Bloque fisico localizado  : %d\n", resultado.bloque_fisico);
    printf("Desplazamiento en bloque  : %zu bytes\n",
           resultado.desplazamiento);
    printf("Cantidad de accesos       : %zu\n",
           resultado.cantidad_accesos);
}

// Ejecuta y coordina todos los eventos periodicos de la simulacion.
static int ejecutar_simulacion(Simulacion *simulacion) {
    const char *motivo = "termino solicitado por el usuario";
    int estado = EXIT_SUCCESS;

    printf("\n=== SIMULACION INICIADA ===\n");
    printf("Creacion cada %u segundos.\n", INTERVALO_CREACION_SEGUNDOS);
    printf("Eliminacion y acceso desde el segundo %u, cada %u segundos.\n",
           INICIO_EVENTOS_SEGUNDOS,
           INTERVALO_EVENTOS_SEGUNDOS);
    printf("Presione Ctrl+C para terminar ordenadamente.\n");

    for (unsigned long segundo = 1; !detener_simulacion; segundo++) {
        esperar_un_segundo();

        if (detener_simulacion) {
            break;
        }

        if (segundo % INTERVALO_CREACION_SEGUNDOS == 0) {
            ResultadoCreacion resultado = ejecutar_creacion(simulacion,
                                                             segundo);
            if (resultado != CREACION_EXITOSA) {
                motivo = nombre_resultado_creacion(resultado);
                if (resultado == ERROR_MEMORIA ||
                    resultado == ERROR_MECANISMO) {
                    estado = EXIT_FAILURE;
                }
                break;
            }
        }

        if (segundo >= INICIO_EVENTOS_SEGUNDOS &&
            (segundo - INICIO_EVENTOS_SEGUNDOS) %
                    INTERVALO_EVENTOS_SEGUNDOS == 0) {
            ejecutar_eliminacion(simulacion, segundo);
            ejecutar_acceso(simulacion, segundo);
        }

    }

    actualizar_fragmentacion_maxima(simulacion);
    mostrar_mapa_disco(simulacion, 32);
    mostrar_estadisticas_finales(simulacion, motivo);
    return estado;
}

// Valida los parametros, crea el disco y comienza la simulacion.
int main(int argc, char *argv[]) {
    if (argc != 6 && argc != 7) {
        mostrar_uso(argv[0]);
        return EXIT_FAILURE;
    }

    size_t disco_mb;
    size_t bloque_kb;
    size_t archivo_min_kb;
    size_t archivo_max_kb;
    unsigned int valor_inicial = 2026U;
    MecanismoAsignacion mecanismo;

    if (!convertir_entero_positivo(argv[1], &disco_mb) ||
        !convertir_entero_positivo(argv[2], &bloque_kb) ||
        !convertir_entero_positivo(argv[4], &archivo_min_kb) ||
        !convertir_entero_positivo(argv[5], &archivo_max_kb)) {
        fprintf(stderr, "Error: los tamanos deben ser enteros positivos.\n");
        mostrar_uso(argv[0]);
        return EXIT_FAILURE;
    }

    if (!convertir_mecanismo(argv[3], &mecanismo)) {
        fprintf(stderr, "Error: mecanismo '%s' no reconocido.\n", argv[3]);
        mostrar_uso(argv[0]);
        return EXIT_FAILURE;
    }

    if (argc == 7 &&
        !convertir_valor_inicial(argv[6], &valor_inicial)) {
        fprintf(stderr,
                "Error: el valor inicial debe ser un entero no negativo.\n");
        return EXIT_FAILURE;
    }

    Simulacion simulacion;
    if (!inicializar_simulacion(&simulacion,
                                disco_mb,
                                bloque_kb,
                                mecanismo,
                                archivo_min_kb,
                                archivo_max_kb,
                                valor_inicial)) {
        return EXIT_FAILURE;
    }

    srand(simulacion.valor_inicial);
    signal(SIGINT, manejar_senial);
    mostrar_configuracion(&simulacion);
    mostrar_mapa_disco(&simulacion, 32);

    int estado = ejecutar_simulacion(&simulacion);
    destruir_simulacion(&simulacion);
    printf("Recursos liberados correctamente.\n");
    return estado;
}
