#ifndef DISCO_H
#define DISCO_H

#include <stdbool.h>
#include <stddef.h>

#define TAMANO_PUNTERO_BYTES 4U

typedef enum {
    ASIGNACION_CONTIGUA,
    ASIGNACION_ENLAZADA,
    ASIGNACION_INDEXADA
} MecanismoAsignacion;

typedef enum {
    BLOQUE_LIBRE,
    BLOQUE_DATOS,
    BLOQUE_INDICE
} TipoBloque;

typedef struct {
    int archivo_id;
    TipoBloque tipo;
    int siguiente;
} Bloque;

typedef struct {
    int id;
    size_t tamano_bytes;
    size_t cantidad_bloques_datos;
    int *bloques_datos;
    size_t cantidad_bloques_indice;
    int *bloques_indice;
} Archivo;

typedef enum {
    CREACION_EXITOSA,
    ERROR_SIN_ESPACIO,
    ERROR_FRAGMENTACION_EXTERNA,
    ERROR_MEMORIA,
    ERROR_MECANISMO
} ResultadoCreacion;

typedef struct {
    int archivo_id;
    size_t posicion_logica;
    size_t bloque_logico;
    int bloque_fisico;
    int bloque_indice;
    size_t desplazamiento;
    size_t cantidad_accesos;
} ResultadoAcceso;

typedef struct {
    size_t tamano_disco_bytes;
    size_t tamano_bloque_bytes;
    size_t total_bloques;
    size_t bytes_sin_utilizar;
    size_t tamano_min_archivo_bytes;
    size_t tamano_max_archivo_bytes;
    MecanismoAsignacion mecanismo;
    unsigned int valor_inicial;
    Bloque *bloques;
    Archivo **archivos_activos;
    size_t cantidad_archivos_activos;
    size_t capacidad_archivos;
    int siguiente_archivo_id;
    size_t total_archivos_creados;
    size_t total_archivos_eliminados;
    size_t total_accesos_logicos;
    size_t suma_costos_acceso;
    size_t fragmentacion_maxima;
} Simulacion;

// Convierte el texto del mecanismo al valor correspondiente.
bool convertir_mecanismo(const char *texto, MecanismoAsignacion *mecanismo);

// Entrega el nombre legible del mecanismo.
const char *nombre_mecanismo(MecanismoAsignacion mecanismo);

// Inicializa la configuracion, los bloques y el registro de archivos.
bool inicializar_simulacion(Simulacion *simulacion,
                            size_t disco_mb,
                            size_t bloque_kb,
                            MecanismoAsignacion mecanismo,
                            size_t archivo_min_kb,
                            size_t archivo_max_kb,
                            unsigned int valor_inicial);

// Libera toda la memoria utilizada por la simulacion.
void destruir_simulacion(Simulacion *simulacion);

// Calcula los bloques necesarios redondeando hacia arriba.
size_t calcular_bloques_necesarios(size_t tamano_archivo,
                                   size_t capacidad_bloque);

// Crea un archivo con el mecanismo seleccionado.
ResultadoCreacion crear_archivo(Simulacion *simulacion,
                                size_t tamano_archivo,
                                Archivo **archivo_creado);

// Crea un archivo mediante asignacion contigua.
ResultadoCreacion crear_archivo_contiguo(Simulacion *simulacion,
                                         size_t tamano_archivo,
                                         Archivo **archivo_creado);

// Crea un archivo mediante asignacion enlazada.
ResultadoCreacion crear_archivo_enlazado(Simulacion *simulacion,
                                         size_t tamano_archivo,
                                         Archivo **archivo_creado);

// Crea un archivo mediante asignacion indexada.
ResultadoCreacion crear_archivo_indexado(Simulacion *simulacion,
                                         size_t tamano_archivo,
                                         Archivo **archivo_creado);

// Entrega un mensaje para el resultado de una creacion.
const char *nombre_resultado_creacion(ResultadoCreacion resultado);

// Elimina un archivo activo y libera todos sus bloques.
bool eliminar_archivo(Simulacion *simulacion,
                      size_t indice_archivo,
                      int *id_eliminado);

// Localiza una posicion logica y calcula su costo de acceso.
bool acceder_archivo(const Simulacion *simulacion,
                     size_t indice_archivo,
                     size_t posicion_logica,
                     ResultadoAcceso *resultado);

// Cuenta la cantidad actual de bloques libres.
size_t contar_bloques_libres(const Simulacion *simulacion);

// Calcula el mayor grupo de bloques libres consecutivos.
size_t calcular_mayor_espacio_libre(const Simulacion *simulacion);

// Calcula la fragmentacion externa actual.
size_t calcular_fragmentacion_externa(const Simulacion *simulacion);

// Actualiza y devuelve la fragmentacion externa actual.
size_t actualizar_fragmentacion_maxima(Simulacion *simulacion);

// Calcula la suma de los tamanos logicos de los archivos activos.
size_t calcular_bytes_logicos_activos(const Simulacion *simulacion);

// Muestra la configuracion inicial.
void mostrar_configuracion(const Simulacion *simulacion);

// Muestra una parte del mapa fisico del disco.
void mostrar_mapa_disco(const Simulacion *simulacion, size_t maximo);

// Muestra el archivo y sus bloques de datos.
void mostrar_archivo(const Archivo *archivo);

// Muestra la cadena de punteros de un archivo enlazado.
void mostrar_cadena_enlazada(const Simulacion *simulacion,
                             const Archivo *archivo);

// Muestra los indices y referencias de un archivo indexado.
void mostrar_asignacion_indexada(const Simulacion *simulacion,
                                 const Archivo *archivo);

// Muestra las estadisticas finales de la simulacion.
void mostrar_estadisticas_finales(const Simulacion *simulacion,
                                  const char *motivo_termino);

#endif
