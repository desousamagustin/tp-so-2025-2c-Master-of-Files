#ifndef GLOBALS_H
#define GLOBALS_H

#include <utils/util.h>
#include <utils/conexion.h>
#include "semaphore.h"
#include <string.h> 
#include <stdlib.h> 
#include <stdio.h>  
#include <stdint.h>

// CONSTANTES
#define LONGITUD_MAX_LINEA 256

// ESTRUCTURAS
typedef struct {
    uint32_t pid;
    uint32_t pc;
    char* file;
}t_solicitud_query;

typedef struct {
    uint32_t pid;
    uint32_t nro_instruccion;
    op_code codigo_instruccion;
    char* parametro[3];
    char* str_inst;
}t_instruccion;

typedef struct {
    uint32_t pid;
    uint32_t pc;
} t_query_en_ejecucion;

typedef struct {
    uint32_t nro;
    uint32_t frame;
    uint32_t bit_presente;
    uint32_t bit_uso;
    uint32_t bit_modificado;
    long timestamp_ultimo_uso;
    char* file_tag;
} t_pagina;

typedef struct {
    uint32_t pid;
    uint32_t libre;
    uint32_t numero;
    t_pagina* pagina;
}t_frame;

typedef struct {
    char* file_tag;
    t_list* paginas;
} t_tabla_paginas;

typedef struct {
    char* file;
    char* tag;
} t_file_tag;

// VARIABLES GLOBALES
extern int socket_storage;
extern int socket_master;
extern t_log* logger_worker;
extern t_config* config_worker;
extern t_list* instrucciones_queries;
extern t_list* tablas_paginas;
extern t_frame* frames;
extern int cantidad_frames;
extern void* memoria_interna;
extern bool desalojo_query_prioridad;
extern bool desalojo_query_error;
extern bool exit_query;
extern t_solicitud_query* query_en_ejecucion;
extern int puntero_clock;
extern uint32_t tam_pagina;
extern char* contenido_de_pagina;
extern uint32_t hay_error_flush;

// SEMÁFOROS
extern sem_t sem_ejecutar_query;
extern sem_t sem_seguir_ejecucion;
extern sem_t sem_contenido_pagina;
extern sem_t sem_handshake_storage;
extern sem_t sem_handshake_master;
extern sem_t sem_tam_pagina;
extern pthread_mutex_t mutex_instrucciones;
extern pthread_mutex_t mutex_tablas_paginas;
extern pthread_mutex_t mutex_desalojo_query_prioridad;
extern pthread_mutex_t mutex_desalojo_query_error;
extern pthread_mutex_t mutex_query_en_ejecucion;
extern pthread_mutex_t mutex_exit_query;
extern pthread_mutex_t mutex_contenido_de_pagina;
extern pthread_mutex_t mutex_error_flush;

#endif
