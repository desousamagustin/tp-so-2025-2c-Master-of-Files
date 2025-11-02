#ifndef GLOBALS_H
#define GLOBALS_H

#include <commons/log.h>
#include <commons/config.h>
#include <pthread.h>
#include "../../utils/src/utils/util.h"


typedef struct {
    char* PUERTO_ESCUCHA;
    char* FRESH_START;              // "TRUE"/"FALSE"
    char* PUNTO_MONTAJE;           
    int   RETARDO_OPERACION;
    int   RETARDO_ACCESO_BLOQUE;
    char* LOG_LEVEL;
} t_storage_config;

typedef struct {
    int block_size;                 // leído de superblock.config
    int fs_size;                    // leído de superblock.config
} t_storage_runtime;

extern t_log* logger_storage;
extern t_storage_config* storage_config;
extern t_storage_runtime storage_runtime;
extern int workers_online;
extern volatile sig_atomic_t stop_server;
extern pthread_mutex_t mx_workers;


extern int fd_server;

#endif